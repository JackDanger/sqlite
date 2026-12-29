#!/bin/sh
set -eu

if [ -z "${UPSTREAM_BIN:-}" ] || [ -z "${DANGER_BIN:-}" ]; then
  echo "set UPSTREAM_BIN and DANGER_BIN to the two speedtest1 binaries" >&2
  exit 2
fi
for bin in "$UPSTREAM_BIN" "$DANGER_BIN"; do
  [ -x "$bin" ] || { echo "not executable: $bin" >&2; exit 2; }
done
size=${SIZE:-25}
rounds=${ROUNDS:-12}
testset=${TESTSET:-main}
case "$size:$rounds" in *[!0-9:]*|'':*|*:'' ) echo "SIZE and ROUNDS must be positive integers" >&2; exit 2;; esac
[ "$size" -gt 0 ] && [ "$rounds" -gt 0 ] || { echo "SIZE and ROUNDS must be positive integers" >&2; exit 2; }

python3 - "$UPSTREAM_BIN" "$DANGER_BIN" "$size" "$rounds" "$testset" <<'PY'
import os
import re
import statistics
import subprocess
import sys
import tempfile
import time

upstream, danger, size, rounds, testset = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
bins = {"upstream": upstream, "danger": danger}
samples = {name: [] for name in bins}
paired_faster = 0
with tempfile.TemporaryDirectory(prefix="sqlite-paired-") as tmp:
    print(f"workload speedtest1 --size {size} --testset {testset} --big-transactions; rounds={rounds}")
    print("round,build,wall_s,sql_total_s")
    for round_no in range(rounds):
        order = ["upstream", "danger"] if round_no % 2 == 0 else ["danger", "upstream"]
        pair = {}
        for name in order:
            db = os.path.join(tmp, f"{round_no}-{name}.db")
            start = time.perf_counter()
            result = subprocess.run(
                [bins[name], "--size", str(size), "--testset", testset, "--big-transactions", db],
                capture_output=True, text=True, check=True,
            )
            wall = time.perf_counter() - start
            match = re.search(r"TOTAL.*?([0-9]+\.[0-9]+)s", result.stdout)
            sql = float(match.group(1)) if match else float("nan")
            pair[name] = wall
            samples[name].append((wall, sql))
            print(f"{round_no},{name},{wall:.6f},{sql:.3f}")
        paired_faster += pair["danger"] < pair["upstream"]

for name in bins:
    wall = [sample[0] for sample in samples[name]]
    sql = [sample[1] for sample in samples[name]]
    print(f"{name}: median wall={statistics.median(wall):.6f}s; median SQL={statistics.median(sql):.3f}s")
print(f"danger faster in {paired_faster}/{rounds} paired rounds")
PY
