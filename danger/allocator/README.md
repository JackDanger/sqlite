# Heap hard-limit alarm

[`hard_limit_alarm.dg`](hard_limit_alarm.dg) models the shared heap accounting
path in `src/malloc.c`: `sqlite3MallocAlarm()`, `mallocWithAlarm()`,
`sqlite3Malloc()`, and `sqlite3_hard_heap_limit64()`.

Allocator A starts with 5 bytes in use and requests 2 bytes. The soft alarm
causes A to release the memory mutex while reclaiming memory. Allocator B can
reserve 1 byte (2 with larger_peer) during that gap. When A reacquires the mutex, it must compare
the current usage against the hard limit before accepting its request. The
`stale_hard_limit_check` variant uses A's pre-alarm snapshot and reaches the
hard limit; the expected failing variant checks that this real regression is
rejected.

The model checks a fixed two-caller interleaving with small integer byte
counts. It abstracts allocator callbacks and block allocation as atomic
accounting updates. The audit accepts removal of a modeled lock wrapper and
removal of the scheduling wait because this abstraction does not model
interleaving inside one accounting update, and the wait only forces the alarm
window for the counterexample. These accepts do not cover SQLite's mutex
implementation; the repository's mutex models cover that mechanism.

Validation with Danger `ab096c460cab5c558e6a755e0379b982ae5dc9bb`:

- `check`: pass, 8 settled claims
- `test`: 8/8 cases pass; strong audit, 18/18 generated breaks closed
- `prove`: every claim settled

The checker-generated induction artifact is
[`hard_limit_alarm.proof`](hard_limit_alarm.proof).

## Reproduced realloc interleaving

[heap-window.c](../../bench/heap-window.c) installs a wrapper around the
default mutex methods. After the real STATIC_MEM unlock during realloc,
it lets a second thread allocate 4,096 bytes before resuming. The original
1,024-byte block is being grown to 5,120 bytes. The soft threshold is
3,072 bytes and the hard limit is 7,168 bytes. The original C path accepts
the growth using the earlier 1,024-byte usage, giving 9,216 bytes total.
This is a stale decision across two critical sections. No unsynchronized
load is required. The diagnostic returns 1 when usage exceeds the limit.

From the paired build directory, with ROOT pointing to the checkout:

    clang -I. sqlite3.c "$ROOT/bench/heap-window.c" -o original-window
    ./original-window
    clang -I. -DSQLITE_DANGER -DSQLITE_MAX_WORKER_THREADS=4 -DSQLITE_ENABLE_UNLOCK_NOTIFY sqlite3.c registry.o "$ROOT/bench/heap-window.c" -o danger-window
    ./danger-window

Danger releases the mutex for reclamation and reads the current limit
and usage after reacquisition. It rejected growth at 5,120 bytes in use,
including with SQLITE_ENABLE_MEMORY_MANAGEMENT. The same recheck now
guards retries after failed malloc and realloc. Those retry paths are
source candidates only, as the diagnostic does not inject allocator failure.
The larger_peer variant checks the overrun case in bounded schedules.
