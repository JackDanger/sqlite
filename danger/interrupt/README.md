# Connection interrupt lifetime

`statement_lifetime.dg` models the connection interrupt flag across a running
statement, a second statement started before the running count reaches zero,
and a later statement started after the connection is idle. `sqlite3_interrupt()`
publishes `db->u1.isInterrupted` with an atomic store and does not take
`db->mutex`. `sqlite3Step()` clears that flag only when `db->nVdbeActive` is
zero before starting a VDBE (`src/main.c`, `src/vdbeapi.c`). Progress checks
read the atomic flag in `src/util.c`, and the VDBE also checks it while
executing (`src/vdbe.c`).

The model checks that an interrupt reaches a statement started while an older
statement is still active, remains set when only one of multiple active
statements completes, and does not leak into a later statement after the
running count reaches zero. It also represents the documented idle-call case:
the C entry point stores the flag unconditionally, but the next statement
start clears it while the active count is zero.

```sh
danger check danger/interrupt/statement_lifetime.dg --brief
danger test danger/interrupt/statement_lifetime.dg --brief
danger audit danger/interrupt/statement_lifetime.dg --brief
```

The expected variants deliberately remove the active-statement guard, clear
the flag when a non-final statement completes, skip the idle reset, or omit
the interrupt store. They are injected model mutations, not reports of bugs
in upstream SQLite.

This is a bounded protocol model with one existing statement and two
subsequent statements. It abstracts each atomic load/store and activity-count
change as a scheduler step. It does not model SQL bytecode, instruction-level
polling frequency, the documented case where a statement is too close to
completion to observe an interrupt, connection close races, or every path
that sets or clears `isInterrupted` (including allocation failure and parser
paths).

Source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.
