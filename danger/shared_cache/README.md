# SQLite shared-cache table locks

`table_locks.dg` models the table-level shared-cache lock policy in
`src/btree.c`, especially `querySharedCacheTableLock()` and
`setSharedCacheTableLock()`. Concurrent read locks may coexist. A writer
keeps its table lock through the write and releases it afterward. A writer
request made while another connection holds the table's read lock is
rejected. The `ignore_conflicts` variant demonstrates why that check is
required. The `read_uncommitted` variant captures the documented exception
that one reader may omit its table read lock, while a writer still checks
ordinary readers.

Run with a current Danger build:

```sh
danger check danger/shared_cache/table_locks.dg
danger test danger/shared_cache/table_locks.dg
danger audit danger/shared_cache/table_locks.dg
```

The model has two readers and one writer on a single table. `danger test`
checks eight cases across coarse and fine atomicity and the audit closes all
16 generated breaks. It abstracts SQLite's lock list, connection mutexes,
schema root-page special cases, table/index root mapping and actual
SQLITE_LOCKED return/retry behavior. It does not model the full shared-cache
implementation.

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.

## Native shared-cache path

When SQLITE_DANGER is enabled on arm64 macOS, the B-tree code calls
`danger_conflict`, `danger_acquire`, `danger_release` and `danger_downgrade`
in [lib.dg](../native/lib.dg) with the shared B-tree mutex held. SQLite
retains exclusive-writer admission, pending flags, connection notifications,
allocation and the decision to skip a read lock. Danger walks the actual
BtLock list, retains the strongest lock on repeat requests, and unlinks
the embedded schema record without freeing it. The build asserts the
expected field offsets and lock constants.

The two-reader, one-writer model passed check, eight test expectations
and a strong audit with 16 mutations closed. With Z3 5.5.0 the standalone
proof remains conditional on arithmetic overflow. The combined check
with `--prove` settled ten obligations for the model. Neither result
proves pointer safety or the C calling convention.

[shared.c](../../bench/shared.c) interleaves two connections in one thread.
It checks read sharing, independent tables, rejected upgrades, retry after
reader commit, retention of a write lock after a read, read-uncommitted
behavior and the final row value. It does not measure parallel throughput.
