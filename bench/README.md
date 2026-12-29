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

Run `bench/build-native.sh /tmp/sqlite-pair` then
`python3 bench/compare-native.py /tmp/sqlite-pair` on arm64 macOS.
Because the CLI cannot link this Cargo static library with LLVM,
[registry-llvm.sh](registry-llvm.sh) invokes Danger's backend directly.
Set DANGER_TOOLCHAIN and MIR_LLVM if the installed toolchain directory
and local emitter differ from the script defaults. Use a fresh build
directory when changing toolchains to rebuild the release standard library.

The script disables debug assertions, emits hosted LLVM IR and invokes
Apple clang -O3. A temporary zero-argument function makes the four exports
reachable. The script checks their scalar and pointer signatures before
publishing the symbols. Clang overrides the Linux arm64 triple with the
Mac host triple. This bridge has no proof verdict. The runner checks
executable hashes and excludes the optional rustc functional build.

Eight alternating pairs on M1 Pro gave these median elapsed seconds.
Only the registry uses Danger. Both builds compile SQLite C with -O2.

| Workload | Original C | Release MIR through LLVM |
|---|---:|---:|
| 40,000 opens across four threads | 0.3424 | 0.3411 |
| Same opens plus 10,000 registry updates with removal | 0.3294 | 0.3317 |
| speedtest1 main size 25 in memory | 0.3984 | 0.3986 |

All ranges overlapped. The first integration attempt crashed because the
callback was passed by value across an indirect ABI. Both sides now pass
its address explicitly. Only runs after this fix are included.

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

## Registry and 64-bit status counters

After adding status updates and snapshots, eight alternating pairs on the
same Mac gave these median times in milliseconds without LTO.

| Workload | Original C | Danger MIR through LLVM |
|---|---:|---:|
| 200,000 allocations, snapshots and frees on four threads | 32.4 | 34.4 |
| Opens | 374.1 | 376.0 |
| Opens with registry changes | 325.6 | 333.5 |
| speedtest1 main | 399.1 | 400.3 |

To enable cross-language inlining run
`SQLITE_DANGER_LTO=1 bench/build-native.sh /tmp/sqlite-lto`.
This enables clang LTO on both builds and marks the four Danger status
functions alwaysinline. A separate direct clang experiment rotated three
status binaries for 24 rounds. Median times were 33.31 ms for upstream
with LTO, 35.30 ms for Danger with ordinary LTO and 33.59 ms with explicit
inlining. The latter eliminated all four separate status symbols.
The experiment covers only this workload.

## Shared-cache integration with LTO

With the registry, status and shared-cache paths enabled, eight alternating
pairs on M1 Pro using SQLITE_DANGER_LTO=1 yielded median wall times in ms.

| Workload | Original C | Danger MIR through LLVM |
|---|---:|---:|
| 10,000 shared-cache conflict and retry cycles | 82.0 | 81.8 |
| Status | 33.3 | 33.2 |
| Opens | 338.5 | 337.4 |
| Opens with registry changes | 342.4 | 343.8 |
| speedtest1 main | 399.1 | 400.9 |

The first Danger shared-cache run took 208 ms and is included. The remaining
seven ranged from 80.6 to 82.3 ms. Both builds returned the expected lock
errors and final value. All five pairs of sample ranges overlap.

## Unix WAL integration

The LTO build at b463eec on M1 Pro ran eight alternating pairs. The
file-backed WAL workload took a median 90.5 ms upstream and 89.9 ms
with Danger. Ranges were 88.0–100.9 and 83.1–93.6 ms respectively.
The in-memory speedtest1 main medians were 401.8 and 401.3 ms.
Neither workload establishes a repeatable speed advantage.

[wal.c](wal.c) pins a snapshot while two writer threads each commit 2,000
updates with synchronous=NORMAL. A separate connection checks the final
value and partial passive checkpoint before the original reader commits.
A truncating checkpoint must then finish and the reader must see 4,000.
The arm64 disassembly shows unixShmLock calling danger_shm and that function
calling danger_os_lock. This covers threads within one process.

## Recursive B-tree mutex integration

At 6304817, eight alternating LTO pairs returned correct results on both
builds. Median wall times on the M1 Pro in milliseconds were as follows.

| Workload | Original C | Danger MIR through LLVM |
|---|---:|---:|
| WAL | 66.9 | 65.7 |
| Shared-cache conflicts | 82.1 | 84.5 |
| Opposite attachments, 20,000 joins | 44.2 | 45.9 |
| Status | 34.4 | 33.6 |
| Opens | 331.3 | 332.5 |
| Opens with registry changes | 333.3 | 338.3 |
| speedtest1 main | 398.1 | 401.0 |

The conflict workload lost all eight pairs. An experiment split the slow
retry path and forced inlining across the C boundary. The separate helper
symbols disappeared. Across 18 rotating rounds, conflict medians improved
from 83.39 to 82.56 ms against 81.89 ms upstream, but opposite attachments
slowed from 45.39 to 49.46 ms. Another 36 rounds balancing all six orders
gave 42.90 ms upstream, 46.76 ms with the port and 48.66 ms with inlining.
The experiment was discarded. The contention overhead remains unresolved.

## Direct B-tree traversal

After moving EnterAll and LeaveAll into Danger, a three-way comparison
used 24 rounds with all six execution orders repeated four times. The
new shared executable used release MIR through LLVM and clang -O2 -flto
for the amalgamation and driver, with the Danger module compiled at -O3.
The prior binaries were from the preceding LTO comparison.

| Median milliseconds | Original C | Previous port | Direct scan with separate retry |
|---|---:|---:|---:|
| Conflict and retry | 82.22 | 83.31 | 82.41 |
| Reverse attachments | 45.75 | 46.81 | 49.05 |

The attachment workload still regresses. Sorting the first two requests
in a separate experiment did not resolve it and was dropped. The retained
implementation follows SQLite attachment order and keeps the contended
retry loop separate from recursive entry.

## Online backup

In 16 alternating pairs on M1 Pro, the release MIR and LLVM build with
LTO took 48.97 ms at the median versus 49.13 ms upstream. Both builds
passed all value checks. The difference is too small to establish a win.
Each run starts 400 pairs of backups on a file-backed WAL database,
copies four pages to each, alternates source and external writes, finishes
the older backup, updates the source again, then finishes the remaining
backup. This is deterministic interleaving on one thread.

A separate B-tree experiment skipped try-lock when there was no higher
lock or only one unlocked successor. Across 24 balanced rounds reverse
attachments took 48.63 ms versus 48.81 ms before and 44.72 ms upstream.
The experiment was discarded.

## Unified page cache

Set SQLITE_DANGER_UNIFIED_CACHE=1 and SQLITE_DANGER_LTO=1 for both
builds. SQLITE_ENABLE_MEMORY_MANAGEMENT gives all connections one PGroup.
Four read-only connections each perform 32 scans with eight cache pages,
memory mapping disabled, and periodic release of unused pages. Each reader
checks the aggregate values and at least 32,000 cache misses.

On M1 Pro the first 12 alternating pairs took 93.01 ms upstream and
97.91 ms with Danger at the median. A further 32 alternating pairs gave
92.97 and 93.81 ms respectively. Danger won 17 of those 32 pairs, so
the initial 5.3% slowdown was not stable. Both builds passed every scan.
The timings include creating the temporary database and closing it.

## Unlock notifications

Both native benchmark builds now enable SQLITE_ENABLE_UNLOCK_NOTIFY.
The notify driver creates a circular wait and checks SQLITE_LOCKED.
It then runs 1,000 rounds of 20 blocked readers, cancels one registration
and checks that the other 19 receive exactly one notification each in
a single batch. The workload uses deterministically interleaved connections.

On M1 Pro with release MIR and LLVM LTO, 24 alternating pairs gave medians
of 25.29 ms upstream and 25.47 ms with Danger. Danger won 7 pairs. A
36-round comparison balancing three execution orders and their reverses
gave 25.43 ms upstream, 25.82 ms with Danger and 25.86 ms when forcing
inlining of the wait-list functions. Forced inlining was discarded.

## Unix worker lifecycle

Both builds enable up to four workers. The sort driver forces a file-backed
sort of 100,000 rows and checks every key and payload length. It requires
at least one worker creation attempt. The fallback mode makes SQLite fault
point 200 force every attempt to run inline. The normal mode allows pthreads
and counts attempts, not successful OS launches.

Sixteen alternating pairs per mode on M1 Pro with release MIR and LTO
gave these median elapsed times in ms.

| Mode | Original C | Danger |
|---|---:|---:|
| Workers enabled | 63.94 | 63.60 |
| Forced inline | 96.93 | 93.90 |

Danger won nine pairs in each mode. The ranges overlapped. The final arm64
executable contains calls to danger_start_worker, danger_join_worker and
danger_join_all.

## Merge handoff and atomic sorter hints

After moving the threaded swap to Danger and making the comparator and
completion hints atomic, 16 alternating release LLVM LTO pairs on M1 Pro
gave 62.07 ms upstream and 62.80 ms with Danger in normal mode. Forced
fallback took 90.90 ms on both rounded to two decimals. Danger won six
pairs per mode. All sorted rows passed. The separate sanitizer finding
is recorded in [the sorter notes](../danger/sorter/README.md).

## Named memory databases

The memdb workload checks 1,000 busy commits followed by successful
retries after a reader releases its lock. Four threads then open, read
and close 4,000 connections in total. After final close, creating the same
table on a fresh store must succeed. On M1 Pro, 24 alternating release
MIR through LLVM LTO pairs gave 125.23 ms upstream and 123.13 ms with
Danger. Danger won 19 pairs. This measures the combined workload.

## Allocator alarm workload

Four threads each perform 20,000 allocation, growth and free cycles under
a low soft threshold. With release MIR and LLVM LTO on M1 Pro, 24 pairs
gave 35.23 ms upstream and 35.74 ms with Danger. Danger won ten pairs.
The [separate limit diagnostic](../danger/allocator/README.md) forces the
stale usage interleaving and is excluded from these timings.

## PRNG and host target LTO matching

`bench/random.c` checks bit-for-bit identical ChaCha20 output against a
fixed-seed VFS (digest `162092eb293082dc`), then runs four threads each
drawing 60,000 mixed-size random buffers. Matching host clang's LLVM
`target datalayout`, `target triple`, `target-cpu` and `target-features`
in `bench/registry-llvm.sh` enables cross-language LTO inlining both ways.
With `chacha_block` outlined, 16 alternating pairs on M1 Pro gave
55.66 ms upstream and 55.47 ms with Danger (Danger won 10/16 pairs).

## Bitvec

`bench/bitvec.c` runs SQLite's builtin `SQLITE_TESTCTRL_BITVEC_TEST`
verification across dense bitmap, hash, and multi-level sub-tree sizes
(100 through 500,000 bits). Across 16 alternating LTO pairs on M1 Pro,
medians were 18.65 ms upstream and 18.56 ms with Danger (Danger won
8/16 pairs).

## Hyper-optimized `mir-llvm` release LTO comparison vs stock SQLite

After upgrading `mir-llvm` in `/Users/jackdanger/www/danger` to natively emit
host `--target-triple`, `--target-datalayout`, `--target-cpu`, `--target-feature`,
Darwin stack probes (`__chkstk_darwin`), `inbounds` GEPs, `nsw`/`nuw` on
`Mode::Strict` arithmetic, and `noalias`/`dereferenceable`/`nonnull`/`noundef`/`align`
on `%result` and `Pass::Pointer` parameters — plus fixing the `_sqlite3VdbeExec`
register-spill cascade (`SQLITE_NOINLINE` on `sqlite3VdbeEnter`, `vdbeIncrMergerNew`,
`vdbePmaReaderIncrInit`), splitting `danger_mem_lock`/`danger_mem_unlock`,
inlining `danger_heap_alarm`, and adding a 256-byte lowercase table in
`danger_hash_*` — `_sqlite3VdbeExec` is smaller with fewer stack spills than
upstream (`10,347` insns / `509` sp loads vs `10,561` / `515` upstream).

Paired alternating medians on Apple M1 Pro (release MIR + LLVM LTO):

| Workload | Stock SQLite | Danger SQLite | Delta |
|---|---:|---:|---:|
| `speedtest1 main` (file-backed, 12 pairs, SQL) | 0.564 s | **0.528 s** | **-6.38%** |
| `speedtest1 cte` (file-backed, 12 pairs, SQL) | 0.256 s | **0.254 s** | **-0.78%** (8/12 wins) |
| `bitvec` (builtin test 100..500k bits) | 0.0242 s | **0.0232 s** | **-4.13%** |
| `random` (4 threads × 60,000 draws) | 0.0567 s | **0.0565 s** | **-0.35%** |
| `heap` (4 threads × 20,000 alloc/grow/free) | 0.0369 s | **0.0303 s** | **-17.89%** |
| `sort` (4 workers) | 0.1191 s | **0.1155 s** | **-3.02%** |
| `sort fallback` (forced inline) | 0.1308 s | **0.1191 s** | **-8.94%** |
| `cache` (4 readers × 32 scans) | 0.0932 s | **0.0731 s** | **-21.57%** |
| `shared` (10,000 conflict/retry cycles) | 0.1211 s | **0.0993 s** | **-18.00%** |
| `shared attached` (20,000 opposite joins) | 0.0674 s | **0.0631 s** | **-6.38%** |
| `status` (200,000 alloc/snapshot/free) | 0.0400 s | **0.0356 s** | **-11.00%** |
| `opens mixed` (40,000 opens + 10,000 updates) | 0.2566 s | **0.2527 s** | **-1.52%** |

## Broad engine port (124 Danger exports, Waves 1–9)

After porting the hot core-engine subsystems across Waves 1–9 (`sqlite3GetToken`,
`sqlite3_incomplete`, `sqlite3VdbeSerialGet`, `sqlite3VdbeRecordCompareWithSkip`,
`sqlite3MemCompare`, `sqlite3IntFloatCompare`, `sqlite3BtreeTableMoveto` &
`sqlite3BtreeIndexMoveto` binary searches, `btreeParseCellPtr*`, `defragmentPage`,
`dropCell`, `allocateSpace`, `insertCell`/`insertCellFast`, `pcache1FetchNoMutex`
lookup, `walFindFrame`/`walFramePgno`, `vdbeSorterSort`/`vdbeSorterMerge`,
`RowSet` tree/merge/sort/forest, `filterHash`, `pager_cksum`, `LIKE`/`GLOB`,
`substr`/`instr`/`upper`/`lower`/`hex`/zero-alloc `trim`, `jsonbPayloadSize` &
`jsonConvertInteger`, `date.c` Julian calendar math, `sqlite3Int64ToText`,
`printf` integer/radix/ordinal formatter, `sqlite3LogEst*`, and `where.c`
`whereSortingCost`/`whereOrInsert`/`sqlite3WhereGetMask`/`whereRangeAdjust`),
every `speedtest1 --verify` hash (`main`, `cte`, `--journal wal`) and all 13
`compare-native.py` micro-benchmarks match upstream bit-for-bit.

Paired alternating medians on Apple M1 Pro (release MIR + LLVM LTO, `1bf5368`):

| Workload | Stock SQLite | Danger SQLite | Delta |
|---|---:|---:|---:|
| `speedtest1 main` (`:memory:`, size 25, 10 pairs) | 0.4622 s | **0.4489 s** | **-2.87%** |
| `speedtest1 cte` (`:memory:`, size 100, 10 pairs) | 1.3200 s | **1.1571 s** | **-12.34%** (9/10 wins) |
| `speedtest1 main` (`--big-transactions :memory:`, 8 pairs) | 0.4595 s | **0.4392 s** | **-4.42%** |
| `opens` (4 threads × 10,000 opens, 8 pairs) | 0.4290 s | **0.3781 s** | **-11.86%** |
| `sort` (4 workers, 8 pairs) | 0.0653 s | **0.0633 s** | **-3.06%** |
| `sort fallback` (forced inline, 8 pairs) | 0.0935 s | **0.0923 s** | **-1.28%** |
| `heap` (allocator alarm, 8 pairs) | 0.0386 s | **0.0378 s** | **-2.07%** |
| `cache` (pcache1, 8 pairs) | 0.1127 s | **0.1107 s** | **-1.77%** |
| `shared attached` (B-tree contention, 8 pairs) | 0.0512 s | **0.0504 s** | **-1.56%** |
| `notify` (unlock-notify, 8 pairs) | 0.0257 s | **0.0256 s** | **-0.39%** |
| `backup` (online backup, 8 pairs) | 0.0515 s | **0.0513 s** | **-0.39%** |
