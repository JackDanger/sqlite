#!/bin/bash
# Diagnostic binaries are separate from the release benchmark manifest.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
out=${1:?provide an absolute diagnostic build directory}
[[ $out == /* ]]
mkdir -p "$out"
export SQLITE_DANGER_LTO=0
bash bench/registry-llvm.sh "$out"
cd "$out"
"$root/configure" --disable-shared > configure.log
make -j4 sqlite3.c > build.log
# clang does not mark pre-generated LLVM IR for TSan on its own.
sed 's/^attributes #0 = { /attributes #0 = { sanitize_thread /' registry.ll > checked.ll
flags=(-O1 -g -fsanitize=thread -DSQLITE_MAX_WORKER_THREADS=4 -DSQLITE_ENABLE_UNLOCK_NOTIFY -I.)
clang -O1 -fsanitize=thread -c checked.ll -o checked.o
nm -u checked.o > checked.imports
grep -q __tsan_read checked.imports
grep -q __tsan_write checked.imports
fail=0
for variant in danger upstream; do
  objects=()
  defines=()
  if [[ $variant == danger ]]; then
    objects=(checked.o)
    defines=(-DSQLITE_DANGER)
  fi
  clang "${flags[@]}" ${defines[@]+"${defines[@]}"} -c sqlite3.c -o "$variant-tsan.o"
  for workload in sort opens; do
    args=()
    if [[ $workload == opens ]]; then args=(mixed); fi
    exe=$variant-$workload-tsan
    clang "${flags[@]}" "$root/bench/$workload.c" "$variant-tsan.o" ${objects[@]+"${objects[@]}"} -o "$exe"
    if TSAN_OPTIONS=halt_on_error=1 "./$exe" ${args[@]+"${args[@]}"} > "$exe.log" 2>&1; then
      echo "$exe passed"
    else
      echo "$exe failed, see $out/$exe.log"
      head -12 "$exe.log"
      fail=1
    fi
  done
done
exit "$fail"
