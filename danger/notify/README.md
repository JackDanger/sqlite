# SQLite unlock-notify model

`unlock_notify.dg` reduces `sqlite3_unlock_notify()` and
`sqlite3ConnectionUnlocked()` from `src/notify.c`. It models two connections
blocked on one owner, callback grouping for the same callback, releasing the
owner, and a final wait-edge registration that would close a three-connection
cycle. `skip_cycle_check` and `drop_callback_batch` are expected failures.

Run:

```sh
danger check danger/notify/unlock_notify.dg --brief
danger test danger/notify/unlock_notify.dg --brief
danger audit danger/notify/unlock_notify.dg --brief
```

On Danger `0a0839b54`, check settles 15 claims, six coarse/fine test cases
pass, and the audit closes all 28 generated mutations. The model abstracts
SQLite connection objects and callback function identity as fixed booleans,
models one callback group and one blocker, and omits allocation failure,
connection close, cancellation/override, and actual C callback execution. It
does not replace `notify.c`.

Upstream SQLite revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.
