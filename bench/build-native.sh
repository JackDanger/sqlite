#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
out=${1:?pass an absolute build directory}
case "$out" in /*) ;; *) exit 2;; esac
"${DANGER:-danger}" build danger/native --release --backend rustc
mkdir -p "$out"
cd "$out"
"$root/configure" --disable-shared >configure.log
make -j4 sqlite3.c >build.log
for variant in upstream danger; do
  set --
  if [ "$variant" = danger ]; then
    set -- -DSQLITE_DANGER "$root/danger/native/target/release/libsqlite_danger.a"
  fi
  cc -O2 -I. -c sqlite3.c ${1:-} -o "$variant.o"
  for src in "$root/test/speedtest1.c" "$root/bench/opens.c"; do
    cc -O2 -I. "$src" "$variant.o" "$@" -lm -lpthread -o "$variant-$(basename "$src" .c)"
  done
done
