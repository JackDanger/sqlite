#!/usr/bin/env python3
"""Interleaved rotating benchmark runner with --verify hash checks and bootstrap 95% CIs."""
import argparse, json, os, random, re, statistics, subprocess, sys, tempfile, time


def run_one(binary, args):
    with tempfile.TemporaryDirectory(prefix="st1_") as td:
        db = os.path.join(td, "test.db")
        t0 = time.perf_counter()
        out = subprocess.check_output([binary, *args, "--verify", db], text=True)
        dt = time.perf_counter() - t0
    m_tot = re.search(r"TOTAL\.\.+\s+([0-9.]+)s", out)
    m_hash = re.search(r"Verification hash:\s*([0-9a-f]+)", out, re.I)
    elapsed = float(m_tot.group(1)) if m_tot else dt
    vhash = m_hash.group(1) if m_hash else "MISSING"
    return elapsed, vhash


def bootstrap_ci(base_vals, test_vals, n_boot=5000, seed=42):
    rng = random.Random(seed)
    n = len(base_vals)
    diffs = [(b - t) / b * 100.0 for b, t in zip(base_vals, test_vals)]
    med = statistics.median(diffs)
    boots = []
    for _ in range(n_boot):
        sample = [diffs[rng.randrange(n)] for _ in range(n)]
        boots.append(statistics.median(sample))
    boots.sort()
    return med, boots[int(0.025 * n_boot)], boots[int(0.975 * n_boot)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rounds", type=int, default=30)
    ap.add_argument("--size", type=int, default=25)
    ap.add_argument("--workloads", default="main,cte,wal")
    ap.add_argument("--json-out", default="")
    ap.add_argument("specs", nargs="+", help="name=path")
    args = ap.parse_args()

    cands = [tuple(s.split("=", 1)) for s in args.specs]
    sz = str(args.size)
    wl_map = {
        "main": ["--size", sz],
        "cte": ["--testset", "cte", "--size", sz],
        "wal": ["--journal", "wal", "--size", sz],
    }

    load_start = os.getloadavg()
    print(f"Load avg at start: {load_start[0]:.2f} {load_start[1]:.2f} {load_start[2]:.2f} | rounds={args.rounds} | size={args.size}")

    report = {"rounds": args.rounds, "size": args.size, "load_start": load_start, "workloads": {}}

    for wl in args.workloads.split(","):
        wl_args = wl_map[wl]
        hashes = {}
        for name, path in cands:
            _, h = run_one(path, wl_args)
            hashes[name] = h
        if len(set(hashes.values())) != 1:
            print(f"HASH MISMATCH on {wl}: {hashes}", file=sys.stderr)
            sys.exit(1)
        vhash = next(iter(hashes.values()))

        data = {name: [] for name, _ in cands}
        for r in range(args.rounds):
            order = cands[r % len(cands):] + cands[:r % len(cands)]
            for name, path in order:
                t, h = run_one(path, wl_args)
                if h != vhash:
                    print(f"HASH DRIFT on {name}/{wl}: {h} != {vhash}", file=sys.stderr)
                    sys.exit(1)
                data[name].append(t)

        print(f"\n=== {wl} (hash={vhash[:16]}...) ===")
        wl_rep = {"verify_hash": vhash, "candidates": {}, "comparisons": {}}
        for name, _ in cands:
            xs = sorted(data[name])
            med = statistics.median(xs)
            mean = statistics.mean(xs)
            sd = statistics.stdev(xs) if len(xs) > 1 else 0.0
            cv = (sd / mean * 100.0) if mean else 0.0
            q1 = xs[len(xs) // 4]
            q3 = xs[(3 * len(xs)) // 4]
            iqr = q3 - q1
            wl_rep["candidates"][name] = {
                "median": round(med, 4),
                "min": round(xs[0], 4),
                "iqr": round(iqr, 4),
                "cv_pct": round(cv, 2),
                "samples": [round(x, 4) for x in data[name]],
            }
            print(f"  {name:12s}: median={med:.4f}s  min={xs[0]:.4f}s  IQR={iqr:.4f}s  CV={cv:.2f}%")

        names = [n for n, _ in cands]
        for base in ("rust", "stock-c"):
            if base in names and "danger" in names:
                med, lo, hi = bootstrap_ci(data[base], data["danger"])
                sig = "WIN" if lo > 0 else ("LOSS" if hi < 0 else "TIE/NOISE")
                wl_rep["comparisons"][f"danger_vs_{base}"] = {
                    "median_pct": round(med, 2),
                    "ci95_lo": round(lo, 2),
                    "ci95_hi": round(hi, 2),
                    "verdict": sig,
                }
                print(f"  -> Danger vs {base:7s}: {med:+.2f}%  [95% CI: {lo:+.2f}%, {hi:+.2f}%]  ({sig})")
        report["workloads"][wl] = wl_rep

    if args.json_out:
        with open(args.json_out, "w") as f:
            json.dump(report, f, indent=2)


if __name__ == "__main__":
    main()
