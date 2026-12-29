# SQLite mutex models

`global.dg` abstracts the lifecycle in `src/main.c:sqlite3_initialize` and
`sqlite3_shutdown`, with the mutex interface selected in `src/mutex.c` and
provided by `src/mutex_unix.c` or `src/mutex_w32.c`. One caller owns the
initialization transition while another waits. A recursive call by the owner
returns while the state is initializing. Shutdown happens after initialization.

`danger test danger/mutex/global.dg --brief` passes six cases. Its audit is
strong and closes all 24 generated mutations. The `restart_recursive_init`
variant must violate one-time initialization. The `nonrecursive_master`
variant must deadlock at recursive entry.

This is a protocol model. It does not implement pthread or Windows mutexes,
SQLite's atomics and memory barriers, custom mutex providers, single-thread
mode, or allocation/error paths. The model treats the master mutex as a
recursive gate and records the recursive return explicitly.

`btree_order.dg` separately models the consistent multi-B-tree acquisition
order used by `src/btmutex.c:sqlite3BtreeEnterAll`. It passes four test cases
and closes all four mutations in audit.

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.
