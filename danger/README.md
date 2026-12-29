# Concurrency coverage

The checkout contains the complete SQLite upstream source at commit
`eb562fa8a74a3ab103dba49b5c0f923dc00ee350`. The `.dg` files below are
executable concurrency models of selected protocols. The [native build](native/lib.dg)
exports **124 Danger symbols** (~5,500 lines) linked into SQLite via `mir-llvm`
with full cross-language LLVM LTO, replacing critical paths across 23 SQLite
subsystems: automatic-extension registry, 64-bit status counters, B-tree mutex
recursion/ordering/cell parsing/defragmentation/dropCell/allocateSpace/insertCell/table &
index binary search, shared-cache table locks, Unix WAL slot transitions/protocol/hash &
frame lookup, POSIX VFS locks & deferred close, online backup list and restart,
page-cache lookup/pin/unpin/hash removal, unlock-notify wait list, Unix worker
fallback and threaded sorter merge/sort/comparators, named in-memory database
locking, allocator hard-limit check, ChaCha20 PRNG, Bitvec, Hash table, Varints,
interrupt/statement lifetime, SQL lexer (`sqlite3GetToken`) & completeness DFA
(`sqlite3_incomplete`), VDBE record deserialization/comparison/Bloom filter hash/Mem
numeric helpers, RowSet merge/sort/tree/forest, SQL scalar functions (`LIKE`/`GLOB`,
`substr`, `instr`, `upper`, `lower`, `hex`, zero-alloc `trim`), JSONB payload/int
parsing, Date/Time Julian calendar math, `pager_cksum`, `printf` integer/radix/ordinal
formatting, and query-planner `LogEst`/`WhereOrSet`/`whereSortingCost`.
Run `bench/build-native.sh /tmp/sqlite-pair --functional` to build both configurations.
Omit `--functional` for the release MIR and LLVM build on arm64 macOS. The registry model
checks an abstraction and does not prove the FFI implementation.

| SQLite mechanism | Source | Danger model | Current evidence |
|---|---|---|---|
| Rollback-journal admission, pending, reader drain and exclusive lock | `src/os_unix.c:unixLock` | [`vfs/rollback_lock.dg`](vfs/rollback_lock.dg) | check passes; 4 expectations pass; audit strong, 36/36 mutations closed |
| Pager writer phases and serialized connections | `src/pager.c`, `src/btree.c` | [`pager/transition.dg`](pager/transition.dg) | check passes; 6 expectations pass; audit strong, 7/7 mutations closed |
| WAL reader marks, writer exclusion and checkpoint bound | `src/wal.c`, `src/wal.h` | [`wal/protocol.dg`](wal/protocol.dg) | check passes; 6 expectations pass; audit strong, 38/38 mutations closed |
| WAL shared-memory read-slot compatibility and checkpoint exclusion | `src/os_unix.c:unixShmLock`, `src/wal.c:walLockShared/Exclusive` | [`wal/shm_lock_compat.dg`](wal/shm_lock_compat.dg) | check passes; 4 expectations pass; audit strong, 18/18 mutations closed; proof settles all model claims |
| WAL restart/truncate checkpoint barrier and reader generation pins | `src/wal.c:walCheckpoint`, `walRestartHdr` | [`wal/restart_checkpoint.dg`](wal/restart_checkpoint.dg) | check passes; 6 expectations pass; audit strong, 24/24 mutations closed |
| Snapshot validation and read-transaction adoption under checkpoint guard | `src/main.c:sqlite3_snapshot_open`, `src/wal.c:walBeginReadTransaction`, `sqlite3WalSnapshotCheck` | [`wal/snapshot_open.dg`](wal/snapshot_open.dg) | check passes; 8 expectations pass; audit strong, 28/28 mutations closed; proof settles all claims |
| Shared-cache table locks and read-uncommitted exception | `src/btree.c`, `src/btmutex.c` | [`shared_cache/table_locks.dg`](shared_cache/table_locks.dg) | check passes; 8 expectations pass; audit strong, 16/16 mutations closed |
| Online backup source/destination lock order and page refresh | `src/backup.c` | [`backup/step_update.dg`](backup/step_update.dg) | check passes; 4 expectations pass; audit strong, 17/17 mutations closed |
| Failed B-tree try-lock, ordered retry and restoration | `src/btmutex.c` | [btree_retry.dg](mutex/btree_retry.dg) | 6 expectations, strong audit with 13 mutations closed, restoration proved, progress checked on bounded schedules |
| Multi-B-tree lock ordering in a multi-database connection | `src/btmutex.c:sqlite3BtreeEnterAll` | [`mutex/btree_order.dg`](mutex/btree_order.dg) | check/test/audit strong, 4/4 mutations closed |
| Global initialization/shutdown and recursive master mutex lifecycle | `src/main.c:sqlite3_initialize`, `src/main.c:sqlite3_shutdown`, `src/mutex*.c` | [`mutex/global.dg`](mutex/global.dg) | check passes; 6 expectations pass; audit strong, 24/24 mutations closed |
| Recursive mutex owner depth and try-lock exclusion | `src/mutex_unix.c:pthreadMutexTry/Leave`, `src/mutex_w32.c:winMutexTry/Leave`, `src/mutex.c` | [`mutex/recursive_contract.dg`](mutex/recursive_contract.dg) | check passes; 6 expectations pass; audit strong, 74/74 mutations closed; 2 scheduler-barrier accepts |
| Connection API call serialization and close coordination | `src/main.c:sqlite3SafetyCheckOk`, `src/mutex.c`, `src/sqliteInt.h:sqlite3_mutex` | [`connection/api_mutex.dg`](connection/api_mutex.dg) | check passes; 6 expectations pass; audit strong, 47/47 mutations closed |
| Cross-thread interrupt publication and statement activity-count lifetime | `src/main.c:sqlite3_interrupt`, `src/vdbeapi.c:sqlite3Step`, `src/util.c` | [`interrupt/statement_lifetime.dg`](interrupt/statement_lifetime.dg) | check passes; 12 expectations pass; audit strong, 72/72 mutations closed |
| Named shared in-memory store open/close and final unlink | `src/memdb.c:memdbOpen`, `memdbClose` | [`memdb/shared_store_lifetime.dg`](memdb/shared_store_lifetime.dg) | check passes; 6 expectations pass; audit strong, 32/32 mutations closed; proof settles all claims |
| Heap alarm unlock and hard-limit recheck | `src/malloc.c:sqlite3MallocAlarm`, `mallocWithAlarm` | [`allocator/hard_limit_alarm.dg`](allocator/hard_limit_alarm.dg) | check passes; 8 expectations pass; audit strong, 18/18 mutations closed; 3 abstraction accepts; proof settles all claims |
| Global PRNG output buffer cursor serialization | `src/random.c:sqlite3_randomness` | [`random/prng_serialization.dg`](random/prng_serialization.dg) | check passes; 4 expectations pass; audit strong, 22/22 mutations closed |
| Global status highwater read/reset serialization | `src/status.c:sqlite3StatusUp`, `sqlite3_status64` | [`status/status64_reset.dg`](status/status64_reset.dg) | check passes; 6 expectations pass; audit strong, 17/17 mutations closed |
| Automatic-extension registry count access and mutex contract | `src/loadext.c:sqlite3AutoLoadExtensions`, `sqlite3_auto_extension`, `sqlite3_cancel_auto_extension`, `sqlite3_reset_auto_extension` | [`loadext/registry_fastpath.dg`](loadext/registry_fastpath.dg) | check passes; 6 expectations pass; audit strong, 31/31 mutations closed; ThreadSanitizer reproduced the count race |
| vec1 worker job partition, private accumulation, and finish publication | `ext/vec1/vec1.c:ASSIGN_VECTORS_TO_JOB`, `vec1LloydsWork`, `vec1JobQueueFinishJobs` | [`vec1/training_partition.dg`](vec1/training_partition.dg) | check passes; 6 expectations pass; audit strong, 57/57 mutations closed |
| RBU VFS main-handle list lookup and close lifetime | `ext/rbu/sqlite3rbu.c:rbuMainlistAdd`, `rbuMainlistRemove`, `rbuFindMaindb`, `rbuVfsOpen/Access/Close` | [`rbu/cross_file_lifetime.dg`](rbu/cross_file_lifetime.dg) | check passes; 6 expectations pass; audit strong, 20/20 mutations closed; 1 trace-only accept |
| OPFS async worker request handoff and completion publication | `ext/wasm/api/opfs-common-shared.pp.js:opRun`, `sqlite3-opfs-async-proxy.pp.js:storeAndNotify/waitLoop` | [`wasm/opfs_single_flight.dg`](wasm/opfs_single_flight.dg) | check passes; 6 expectations pass; audit strong, 29/29 mutations closed |
| OPFS-WL shared/exclusive admission and sync-handle lifetime | `ext/wasm/api/sqlite3-opfs-async-proxy.pp.js:xLock/xUnlock` | [`wasm/opfs_wl_lock_admission.dg`](wasm/opfs_wl_lock_admission.dg) | check passes; 6 expectations pass; audit strong, 52 mutations closed |
| Page-cache pin/recycle safety | `src/pcache1.c`, `src/pcache.c` | [`pcache/pin_recycle.dg`](pcache/pin_recycle.dg) | check passes; 4 expectations pass; audit strong, 32/32 mutations closed |
| Worker-thread create/join ownership, result publication, and synchronous fallback | `src/threads.c:sqlite3ThreadCreate/Join`, `src/vdbesort.c:vdbeSorterJoinAll` | [`threadpool/create_join.dg`](threadpool/create_join.dg) | check passes; 8 expectations pass; audit strong, 41/41 mutations closed |
| Incremental sorter double-buffer handoff and worker refill publication | `src/vdbesort.c:vdbeSorterRewind`, `vdbeSorterNext` | [`sorter/incr_double_buffer.dg`](sorter/incr_double_buffer.dg) | check passes; 8 expectations pass; audit strong, 29/29 mutations closed |
| Unlock notification callback batching and wait-cycle detection | `src/notify.c:sqlite3_unlock_notify` | [`notify/unlock_notify.dg`](notify/unlock_notify.dg) | check passes; 6 expectations pass; audit strong, 28/28 mutations closed |
| POSIX deferred close while same-process inode locks remain held | `src/os_unix.c:setPendingFd`, `closePendingFds`, `unixClose` | [`os_locks/posix_close.dg`](os_locks/posix_close.dg) | check passes; 6 expectations pass; audit strong, 26/26 mutations closed |
| POSIX same-process RESERVED→PENDING→EXCLUSIVE upgrade and reader drain | `src/os_unix.c:unixLock`, `posixUnlock` | [`os_locks/posix_pending_upgrade.dg`](os_locks/posix_pending_upgrade.dg) | check passes; 8 expectations pass; audit strong, 49/49 mutations closed |
| POSIX EXCLUSIVE→SHARED downgrade and final same-process reader release | `src/os_unix.c:posixUnlock` | [`os_locks/posix_downgrade.dg`](os_locks/posix_downgrade.dg) | check passes; 8 expectations pass; audit strong, 37 mutations closed |
| POSIX WAL shared-memory node lifetime across final unmap and concurrent map | `src/os_unix.c:unixShmMap`, `unixShmUnmap`, `unixShmPurge` | [`os_locks/shm_node_lifetime.dg`](os_locks/shm_node_lifetime.dg) | check passes; 4 expectations pass; audit strong, 14/14 mutations closed; 3 abstraction accepts |
| Windows pending-byte reader admission and writer gate | `src/os_win.c:winLock` | [`os_locks/windows_pending_gate.dg`](os_locks/windows_pending_gate.dg) | check passes; 6 expectations pass; audit strong, 32/32 mutations closed; proof settles all claims |
| JNI per-thread environment cache slot reuse and uncache | `ext/jni/src/org/sqlite/jni/capi/CApi.java` | [`jni/env_cache_lifetime.dg`](jni/env_cache_lifetime.dg) | check passes; 6 expectations pass; audit strong, 44 mutations closed |
| Other Unix VFS lock details, byte-range and process-lifetime interactions | `src/os_unix.c`, `src/os.c` | partly modeled | no OS-level implementation equivalence claim |

Run every checked model together with `danger/verify-models.sh`. Set
`DANGER=/path/to/current/danger` when the `danger` on `PATH` is older than
the current language features.

The latest full suite run used Danger rebased on `a9ae4418f` (`ab82744e9` with hyper-optimized `mir-llvm`).
All 33 current `.dg` models passed `check`, `test`, and strong mutation audit.

## Remaining concurrency surfaces

The 86-file source inventory is not fully classified. Remaining work includes
Unix VFS byte-range and process-lifetime lock transitions beyond the modeled
upgrade/close cases, JNI worker callbacks beyond the environment cache in `ext/jni`, and wasm worker
protocols beyond the OPFS single-flight path. The source paths that do not
represent concurrency should be marked with a reason; they have not all been
reviewed yet.

## Possible SQLite bugs

**Reproduced heap limit overrun.** sqlite3Realloc uses the pre-alarm
usage after releasing and reacquiring the memory mutex. A scheduled
concurrent allocation left 9,216 bytes in use under a 7,168-byte limit.
The [allocator notes](allocator/README.md) document the schedule and fix.

**Sorter data race reported by ThreadSanitizer.** The original C worker
reads typeMask concurrently with the writer in src/vdbesort.c. The
separate bDone scheduling hint is an unconfirmed candidate. See the
[sorter notes](sorter/README.md) for reproduction, scope and mitigation.


**Extension registry race reproduced under ThreadSanitizer.** The original
C path reads wsdAutoext.nExt in sqlite3AutoLoadExtensions before acquiring
STATIC_MAIN. In the mixed opens workload, TSan reported that four-byte
read racing with sqlite3_reset_auto_extension setting the count to zero.
The reader held the connection mutex and the writer held STATIC_MAIN.
The bounded model flagged the access contract earlier. The runtime result
does not establish which callbacks a concurrent open should observe.

Run `bench/check-tsan.sh /tmp/sqlite-tsan` on arm64 macOS with the same
backend tools as the benchmark. It builds separate diagnostic binaries
and exits nonzero for any failed run. At 51b0be8 the original C paths
reported both races. The corresponding Danger runs completed without a
report, including instrumentation of the emitted LLVM IR. These workloads
do not establish race freedom. Logs are saved per executable.

The OPFS VFS also documents a historical file-deletion-while-waiting race in
[`getSyncHandle()`](../ext/wasm/api/sqlite3-opfs-async-proxy.pp.js), with a
reported case in the [SQLite forum](https://sqlite.org/forum/forumpost/9ee7f5340802d600).
The current mapping returns `SQLITE_CANTOPEN` for `NotFoundError`; the source
comment says reopening/recreating the file after deletion is untested. The
forum thread records a 2024 change to report the missing file so SQLite core
could handle the case. This pass has not reproduced a current OPFS failure.

A literal scan for mutex, B-tree, pager, WAL, VFS-lock, pthread, and atomic
operation names found candidates in 86 files across `src/` and `ext/`. The
[path inventory](sqlite-concurrency-source-candidates.txt) makes that scan
reviewable; it is a search aid, not proof that the list is exhaustive. This
table names the protocol areas currently
covered or planned. It is not evidence that every concurrent path in those
files has been modeled. The eventual runtime comparison needs a Danger SQLite
engine that can execute the same SQL workload as the upstream C engine.
