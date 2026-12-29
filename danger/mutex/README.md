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

`recursive_contract.dg` models the provider contract in
`src/mutex_unix.c:pthreadMutexTry/Leave` and
`src/mutex_w32.c:winMutexTry/Leave`: a recursive owner's reference depth must
remain held until matching leaves, and a different thread's try must remain
busy until the outermost leave. The `lose_recursive_reference` and
`acquire_while_contended` variants both violate mutual exclusion. With Danger
67401, check passes, test passes all 6 cases, and audit is strong with 74/74
generated breaks closed. Two accepted audit mutations remove scheduler
barriers that only force the competing try into a particular interval; those
barriers do not represent SQLite lock state. This model abstracts OS mutex
calls, wait queues and fairness, dynamic allocation/free, and provider
initialization; it tests the API ownership contract common to the pthread and
Windows implementations.

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.
