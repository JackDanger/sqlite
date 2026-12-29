# SQLite port benchmarks

## Upstream baseline

The source checkout is the SQLite GitHub mirror at `eb562fa8a74a3ab103dba49b5c0f923dc00ee350` (SQLite's canonical development repository is Fossil). On Apple M1 Pro, macOS arm64, it was configured with `./configure --disable-shared` and built with the checkout's release `-O2` defaults using `make -j4 sqlite3 speedtest1`.

The initial local baseline used SQLite's own `test/speedtest1.c` workload, `--size 5 --testset main --big-transactions`, a fresh database each time. Three measured wall times were 0.10, 0.12 and 0.10 seconds. The workload's reported SQL totals were 0.099, 0.100 and 0.099 seconds. A larger `--size 25` run used the same test set and five fresh databases. Its SQL totals were 0.634, 0.588, 0.589, 0.579 and 0.563 seconds; outer wall times were 0.75, 0.59, 0.59, 0.58 and 0.56 seconds. The first run includes cold-start effects. This is still an upstream baseline, not a Danger comparison.

Rebuild and repeat with:

```sh
bench/sqlite-main-baseline.sh
```

Set `SIZE`, `ROUNDS` or `JOBS` to change the workload size, repetitions or build parallelism. `SKIP_BUILD=1` uses existing `sqlite3` and `speedtest1` binaries. The script removes its temporary databases after reporting results.

## Upstream versus the `danger` branch

This checkout is SQLite's upstream GitHub mirror at `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.
The `danger` branch adds executable `.dg` concurrency models and their documentation. It changes no
SQLite production files (`src`, `ext`, `tool` or `test` are identical to the upstream commit).

For an initial paired run on the Apple M1 Pro, both revisions were configured with
`./configure --disable-shared` and built with `make -j4 sqlite3 speedtest1`. The workload was
`speedtest1 --size 25 --testset main --big-transactions`, with a fresh database per invocation.
Twelve runs per binary were interleaved. The median SQL-reported total was **0.617 s upstream** and
**0.573 s on `danger`**. Median wall time was **0.623 s upstream** and **0.578 s on `danger`**;
`danger` was faster in 9 of the 12 paired rounds. Both binaries report the same SQLite source ID,
version and compile options.

These results do not demonstrate a runtime improvement from the Danger work: both binaries execute
the same SQLite C implementation, and the branch changes no C engine sources. Treat the measured
4–7% gap as run-to-run variance or build-path effects until a repeated, controlled benchmark shows
otherwise. Danger currently checks concurrency models; it does not provide a SQL engine capable of
running this workload. The model-checking runtime is not comparable to SQLite query runtime.

To repeat with already-built binaries, pass their `speedtest1` paths:

```sh
UPSTREAM_BIN=/path/to/upstream/speedtest1 DANGER_BIN=/path/to/danger/speedtest1 \
  bench/sqlite-paired.sh
```

The script prints each sample, median and paired direction count. `SIZE` and `ROUNDS` tune the
workload and repetitions.

## Danger comparison status

There is no apples-to-apples comparison between a Danger-compiled SQLite engine and SQLite's C
engine yet. The complete SQLite engine remains C; the `.dg` models do not execute SQL or read SQLite
database files. A Danger runtime result belongs here after a compatible engine and the same SQL
workload exist on both sides.
