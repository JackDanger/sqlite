#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
size=${SIZE:-5}
rounds=${ROUNDS:-5}
case "$size:$rounds" in *[!0-9:]*|'':*|*:'' ) echo "SIZE and ROUNDS must be positive integers" >&2; exit 2;; esac
[ "$size" -gt 0 ] && [ "$rounds" -gt 0 ] || { echo "SIZE and ROUNDS must be positive integers" >&2; exit 2; }
if [ "${SKIP_BUILD:-0}" != 1 ]; then
  ./configure --disable-shared
  make -j"${JOBS:-4}" sqlite3 speedtest1
fi
tmp=$(mktemp -d "${TMPDIR:-/tmp}/sqlite-main-bench.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
echo "upstream-source $(git rev-parse master)"
echo "version $(./sqlite3 --version)"
echo "machine $(uname -srm)"
if command -v sysctl >/dev/null 2>&1; then sysctl -n machdep.cpu.brand_string 2>/dev/null || true; fi
echo "workload speedtest1 --size $size --testset main --big-transactions"
echo "round seconds"
i=1
while [ "$i" -le "$rounds" ]; do
  /usr/bin/time -p ./speedtest1 --size "$size" --testset main --big-transactions "$tmp/run-$i.db" >"$tmp/run-$i.log" 2>&1
  total=$(sed -n 's/.*TOTAL.*\([0-9][0-9]*\.[0-9][0-9]*s\).*/\1/p' "$tmp/run-$i.log" | tail -1)
  real=$(sed -n 's/^real //p' "$tmp/run-$i.log" | tail -1)
  user=$(sed -n 's/^user //p' "$tmp/run-$i.log" | tail -1)
  echo "$i total=${total:-unknown} wall=${real:-unknown} user=${user:-unknown}"
  i=$((i + 1))
done
