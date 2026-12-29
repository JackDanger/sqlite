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

On the Apple M1 Pro, both revisions were configured with `./configure --disable-shared` and built
with `make -j4 sqlite3 speedtest1`. To control build-path effects, the upstream and branch binaries
were built sequentially in the same checkout directory. The workload was
`speedtest1 --size 25 --testset main --big-transactions`, with a fresh database per invocation.
For the `main` testset at size 25, twelve runs per binary were interleaved. Median SQL-reported
time was **0.606 s upstream** and **0.610 s on `danger`**. Median wall time was **0.626 s upstream**
and **0.617 s on `danger`**; `danger` was faster in 7 of 12 paired rounds. For the `cte` testset at
size 25, eight runs per binary measured median SQL time of **0.265 s upstream** and **0.268 s on
`danger`**, and median wall time of **0.273 s upstream** and **0.275 s on `danger`**. `danger` was
faster in 3 of those 8 rounds. Both builds report the same SQLite source ID, version and compile
options, and their executable disassemblies are identical.

There is no runtime winner here. SQLite production sources are identical on both revisions, and
the compiled machine code is identical. The small timing differences vary by run and are noise.
An earlier build from separate directories showed a larger apparent `danger` edge; the same-path
run eliminated it. Danger currently checks concurrency models; it does not provide a SQL engine
capable of running this workload. Model-checking time is not comparable to SQLite query runtime.

To repeat with already-built binaries, pass their `speedtest1` paths:

```sh
UPSTREAM_BIN=/path/to/upstream/speedtest1 DANGER_BIN=/path/to/danger/speedtest1 \
  bench/sqlite-paired.sh
```

The script prints each sample, median and paired direction count. `SIZE`, `ROUNDS` and `TESTSET`
(for example, `TESTSET=cte`) tune the workload and repetitions.

## Danger comparison status

There is no apples-to-apples comparison between a Danger-compiled SQLite engine and SQLite's C
engine yet. The complete SQLite engine remains C; the `.dg` models do not execute SQL or read SQLite
database files. A Danger runtime result belongs here after a compatible engine and the same SQL
workload exist on both sides.

## Release benchmark requirements

The paired native benchmark requires a fresh Danger release library from
`--backend llvm`. The installed macOS CLI currently cannot emit this library.
The build stops before timing if the artifact is unavailable. The runner
checks hashes of all four binaries before using them.

## Historical registry results with the rustc backend

The earlier builds used the same
amalgamation and cc -O2. Only the second enables SQLITE_DANGER and links the
Danger static library built with the rustc backend.

On the M1 Pro, eight alternating pairs gave these median elapsed seconds.

| In-memory workload | Original C path | Danger lookup |
|---|---:|---:|
| Four threads opening and closing 10,000 databases each | 0.3280 | 0.3344 |
| Same opens with a fifth thread doing 10,000 register/remove cycles | 0.3365 | 0.3327 |
| speedtest1 main size 25, big transactions | 0.3943 | 0.3953 |

Both first SQL runs took about 0.53 seconds and are included. All three
workloads have overlapping timing ranges. Empty opens now always take the
main mutex in Danger, a potential cost on the common path.

The opens benchmark checks that duplicate registration invokes one callback
and cancellation succeeds only once. In mixed mode a writer alternates
cancel and reset after each registration. Scheduling determines the actual
overlap with the four openers. No callback is required during this interval.
The default speedtest1 mix failed on the original path with a missing config
table using :memory:, so the comparison explicitly selects main.
