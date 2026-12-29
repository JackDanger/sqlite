#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
out=${1:?pass an absolute build directory}
case "$out" in /*) ;; *) exit 2;; esac
mkdir -p "$out"
rm -f "$out/llvm-release.ready"
archive="$root/danger/native/target/release/libsqlite_danger.a"
functional=no
if [ "${2-}" = --functional ]; then
  functional=yes
  "${DANGER:-danger}" build danger/native --release --backend rustc
else
  archive="$out/llvm-target/release/libsqlite_danger.a"
  rm -f "$archive"
  CARGO_TARGET_DIR="$out/llvm-target" "${DANGER:-danger}" build danger/native --release --backend llvm --lib -v
fi
test -s "$archive"
cd "$out"
"$root/configure" --disable-shared >configure.log
make -j4 sqlite3.c >build.log
for variant in upstream danger; do
  set --
  if [ "$variant" = danger ]; then
    set -- -DSQLITE_DANGER "$archive"
  fi
  cc -O2 -I. -c sqlite3.c ${1:-} -o "$variant.o"
  for src in "$root/test/speedtest1.c" "$root/bench/opens.c"; do
    cc -O2 -I. "$src" "$variant.o" "$@" -lm -lpthread -o "$variant-$(basename "$src" .c)"
  done
done
for executable in danger-opens danger-speedtest1; do
  nm "$executable" > "$executable.symbols"
  for symbol in extension_at register cancel reset; do
    grep -Eq " T _?danger_${symbol}$" "$executable.symbols" || exit 1
  done
done
if [ "${functional}" = yes ]; then exit 0; fi
shasum -a 256 upstream-opens danger-opens upstream-speedtest1 danger-speedtest1 > llvm-release.ready
