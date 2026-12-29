#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
danger=${DANGER:-danger}
python=${PYTHON:-python3}
find danger -path danger/native -prune -o -type f -name '*.dg' -print | sort | while IFS= read -r model; do
    "$danger" check "$model" --brief >/dev/null
    report=$("$danger" test "$model" --brief)
    printf '%s' "$report" | "$python" -c '
import json, sys
r = json.load(sys.stdin)
a = r.get("audit", {})
if r.get("failed") != 0 or a.get("outcome") != "strong" or a.get("unnoticed") or a.get("undecided"):
    print(json.dumps(r, indent=2), file=sys.stderr)
    raise SystemExit(1)
print("{}: {} expectations, strong audit ({} mutations)".format(r["input"], r["passed"], a["breaks"]))
'
done
