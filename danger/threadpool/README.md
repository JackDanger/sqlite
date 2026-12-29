# SQLite worker create and join model

`create_join.dg` models the ownership path in `src/threads.c` from
`sqlite3ThreadCreate` through `sqlite3ThreadJoin`, including the
`pthread_create` failure fallback that runs the task synchronously and marks
the wrapper done. `src/vdbesort.c:vdbeSorterJoinAll` is a caller. Two workers
produce independent results. Mutants skip waiting or corrupt the synchronous
result.

With Danger `0a0839b54`, check settles 10 claims. `danger test` passes all
eight cases and the audit closes all 41 generated mutations. This abstracts
pthread/Win32 handles, allocation and OS errors. It models result publication
and wrapper ownership, not the C thread implementation.
