# Heap hard-limit alarm

[`hard_limit_alarm.dg`](hard_limit_alarm.dg) models the shared heap accounting
path in `src/malloc.c`: `sqlite3MallocAlarm()`, `mallocWithAlarm()`,
`sqlite3Malloc()`, and `sqlite3_hard_heap_limit64()`.

Allocator A starts with 5 bytes in use and requests 2 bytes. The soft alarm
causes A to release the memory mutex while reclaiming memory. Allocator B can
reserve 1 byte during that gap. When A reacquires the mutex, it must compare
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

Validation with Danger `67401ecc9d262cfc8d0d20a319c2fedba9de1c29`:

- `check`: pass, 8 settled claims
- `test`: 4/4 cases pass; strong audit, 18/18 generated breaks closed
- `prove`: every claim settled

The checker-generated induction artifact is
[`hard_limit_alarm.proof`](hard_limit_alarm.proof).
