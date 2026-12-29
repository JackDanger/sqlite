# JNI thread cache model

[`env_cache_lifetime.dg`](env_cache_lifetime.dg) models two attached JVM threads
concurrently getting and uncaching their per-`JNIEnv` cache rows. In
`sqlite3-jni.c`, `S3JniEnv__get()` and `S3JniEnv_uncache()` both hold
`SJG.envCache.mutex` while moving rows between `aHead` and `aFree`. The model
checks that active rows have allocated storage, both rows are reclaimed after
uncache, cache operations wait until both entries are live, and the cache can
be reused after both threads finish.

The expected mutations remove the cache mutex from `get` and from `uncache`.
Strong audit closes all 44 generated mutations. On Danger
`ab096c460cab5c558e6a755e0379b982ae5dc9bb`, `check` passed, `test` passed all
6 cases, and `audit` was strong (44/44 closed).

Scope: this is a bounded two-thread model of cache-row allocation and free-list
accounting. It does not model JNI global-reference internals, JVM thread exit,
Java callback reentrancy, `pdbOpening` during `sqlite3_open()`, or SQLite
connection/statement ownership. Java's `CApi` documentation requires worker
threads to call `sqlite3_java_uncache_thread()` before they terminate to avoid
retaining cache rows and Java references. The model does not claim that a
missing call is a concurrent SQLite defect; it is a caller cleanup obligation.
