# Global status counter reset

`status64_reset.dg` reduces `src/status.c`'s `sqlite3StatusUp()` and
`sqlite3_status64()` paths to one status slot. `sqlite3StatusUp()` updates the
current value and raises its high-water mark while the caller holds the mutex
selected by `statMutex[op]`. `sqlite3_status64()` takes that same allocator or
pcache mutex, copies current and high-water values for its outputs, and, when
`resetFlag` is set, resets the high-water value to the current value before
unlocking.

Two callers increment the slot while a public status query with reset is
scheduled among them. The model checks that updates are accounted for, the
high-water value never drops below current, and reset keeps the observed
high-water value while establishing the current value as the new baseline.
Mutants omit high-water maintenance or reset it to zero. Both should be
rejected. These are model mutations, not reports of bugs in SQLite.

Validation with Danger `ab096c460` (using
`DANGER_HOME=/Users/jackdanger/www/danger`):

- `danger check danger/status/status64_reset.dg --brief`: pass, 9 settled
  claims
- `danger test danger/status/status64_reset.dg --brief`: both expected mutants
  rejected in coarse and fine modes; strong audit results are included in the
  report

This is a bounded model with one status slot and two increments of one unit.
It abstracts each update and the public read/reset critical section as an
atomic transition, relying on the source's mutex discipline for serialization.
It does not model the SQLite mutex implementation, concurrent decrements,
integer overflow, all ten status opcodes, allocator or pcache callers, or
instruction-level races if the C mutex discipline is violated. It found no
counterexample in the modeled SQLite behavior.

The optional 64-bit native build uses Danger for increments, decrements,
peak samples and status64 snapshots with reset. C still selects the mutex
and owns the storage. Updates require the caller to hold that mutex.
Snapshots acquire it in Danger. Z3 5.5.0 settled all claims of the bounded
model in status64_reset.proof. Its scope limits above still apply to the
native implementation.
