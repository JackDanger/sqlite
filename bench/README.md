# SQLite port benchmarks

## Upstream baseline

The source checkout is the SQLite GitHub mirror at `eb562fa8a74a3ab103dba49b5c0f923dc00ee350` (SQLite's canonical development repository is Fossil). On Apple M1 Pro, macOS arm64, it was configured with `./configure --disable-shared` and built with the checkout's release `-O2` defaults using `make -j4 sqlite3 speedtest1`.

The initial local baseline used SQLite's own `test/speedtest1.c` workload, `--size 5 --testset main --big-transactions`, a fresh database each time. Three measured wall times were 0.10, 0.12 and 0.10 seconds. The workload's reported SQL totals were 0.099, 0.100 and 0.099 seconds. A larger `--size 25` run used the same test set and five fresh databases. Its SQL totals were 0.634, 0.588, 0.589, 0.579 and 0.563 seconds; outer wall times were 0.75, 0.59, 0.59, 0.58 and 0.56 seconds. The first run includes cold-start effects. This is still an upstream baseline, not a Danger comparison.

Rebuild and repeat with:

```sh
bench/sqlite-main-baseline.sh
```

Set `SIZE`, `ROUNDS` or `JOBS` to change the workload size, repetitions or build parallelism. `SKIP_BUILD=1` uses existing `sqlite3` and `speedtest1` binaries. The script removes its temporary databases after reporting results.

## Danger comparison status

There is no apples-to-apples runtime comparison yet. SQLite's complete engine is C. The current Danger toolchain does not import or compile this C implementation into Danger. A `.dg` model for lock or pager behavior checks concurrency properties, but it does not execute SQL, read SQLite database files or implement the SQLite runtime. Do not compare its model-checking time with `speedtest1` runtime. A Danger runtime result belongs here only after a compatible engine and the same SQL workload exist on both sides.
