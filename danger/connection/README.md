# Connection API mutex

This bounded model checks one SQLite connection shared by two API callers and a concurrent close. The default path represents serialized entry through the connection mutex. The `nomutex_connection` variant removes that exclusion, and `close_while_api_runs` represents a close that publishes shutdown without acquiring the connection mutex.

```sh
danger check danger/connection/api_mutex.dg --brief
danger test danger/connection/api_mutex.dg --brief
danger audit danger/connection/api_mutex.dg --brief
```

The expected verdicts are `pass` for the default, `violates one_api_call_per_connection` for `nomutex_connection`, and `violates close_never_overlaps_api` for `close_while_api_runs`. Audit currently closes all 47 generated breaks for this model.

## Source basis and scope

`sqlite3_db_mutex()` returns `db->mutex` in [`src/main.c`](../../src/main.c#L900). The top-level `sqlite3_step()` enters that mutex in [`src/vdbeapi.c`](../../src/vdbeapi.c#L997). SQLite exposes `SQLITE_OPEN_NOMUTEX` and `SQLITE_OPEN_FULLMUTEX` in [`src/sqlite.h.in`](../../src/sqlite.h.in#L619); these options concern use of one connection, while separate connections may be used independently. The public API documentation also describes taking `sqlite3_db_mutex()` around a group of calls when a thread needs exclusive connection use (near `sqlite3_errcode()` in `src/sqlite.h.in`).

The model abstracts each API call as a short critical section and tracks close against an in-flight call. Its `recursive_depth` counter represents same-owner callback re-entry logically: Danger's model mutex does not permit a nested lock acquisition, so this does not verify SQLite's recursive mutex implementation or callback internals. The model does not cover statement lifetime, `sqlite3_close_v2()` zombie handles, all API entry points, separate-connection parallelism, operating-system mutex behavior, or all shutdown/error paths. In particular, the close scenario is a bounded safety abstraction, not a claim that every close API follows precisely this code path.
