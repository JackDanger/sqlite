"""Compare builds from build-native.sh in alternating order."""
from pathlib import Path
import statistics
import subprocess
import sys
import time

directory = Path(sys.argv[1]).resolve()
if not (directory / "llvm-release.ready").is_file():
    sys.exit("Missing Danger LLVM release build. Run bench/build-native.sh first.")
subprocess.run(["shasum", "-a", "256", "-c", "llvm-release.ready"], cwd=directory, check=True)
for workload, args in [('bitvec', []), ('random', []), ('heap', []), ('memdb', []), ('sort', []), ('sort', ['fallback']), ('notify', []), ('cache', []), ('backup', []), ('wal', []), ('shared', []), ('shared', ['attached']), ('status', []), ('opens', []), ('opens', ['mixed']), ('speedtest1', ['--testset', 'main', '--size', '25', '--big-transactions', ':memory:'])]:
    samples = {'upstream': [], 'danger': []}
    for i in range(8):
        for variant in list(samples)[::1 if i % 2 == 0 else -1]:
            start = time.perf_counter()
            subprocess.run([directory / f'{variant}-{workload}', *args],
                           check=True, stdout=subprocess.DEVNULL)
            samples[variant].append(time.perf_counter() - start)
    for variant, values in samples.items():
        print(workload, args, variant, 'median seconds', round(statistics.median(values), 4),
              [round(x, 4) for x in values], flush=True)
