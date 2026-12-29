# Named shared in-memory database lifetime

`shared_store_lifetime.dg` models one named shared memdb store, its registry
entry, reference count, and per-store mutex. `memdbOpen()` finds the object and
increments `nRef` while holding `SQLITE_MUTEX_STATIC_VFS1` and the store mutex.
`memdbClose()` holds those same locks while it removes a final-reference store
from `memdb_g.apMemStore[]`; only after the unlink does it decrement `nRef` and
free the object. The source is `src/memdb.c:memdbOpen`, `memdbClose`, and the
shared `MemStore` access rules near the type definition.

The model checks that an open cannot retrieve a freed store, that a concurrent
open keeps an existing store registered after another handle closes, and that
reopening a name after final close creates a new generation. The expected
`free_before_unlink` and `skip_final_unlink` mutations both expose a published
registry entry for a freed object.

Scope is one name, one starting reference, one concurrent open, and one close.
It abstracts allocation failure, store data access, multiple names, multiple
simultaneous closes, and SQLite's actual mutex implementations. The `.dg` file
is a model of the source protocol; SQLite still executes the C implementation.

With Danger `67401ecc9d262cfc8d0d20a319c2fedba9de1c29` on the M1 Pro,
`check` settled all 11 claims, `test` passed 6/6 coarse and fine cases, and
`audit` closed all 32 generated mutations with none unnoticed or undecided.
`prove` reported every claim proved for this bounded model.

The arm64 native build now transitions the stored lock level, reader count
and writer flag in Danger. It also unlinks the final named store under
both registry and store mutexes. SQLite retains mutex acquisition, store
lookup, reference updates and deallocation. The existing lifetime proof
does not cover the reader and writer lock state machine.
