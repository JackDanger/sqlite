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

## Native Unix workers

Danger chooses the pthread or inline path, publishes the initialized
handle, retrieves results, and frees the joined handle. C still allocates
the object and calls the OS and task function pointers. The sorter drains
the final merge task first in Danger because that worker can join lower
slots itself. The first error is retained while all slots are drained.

The model fixes WORKERS at two because both the input and the claims
refer to exactly two slots. Parameterizing it had allowed invalid one-worker
proof attempts. Z3 5.5.0 proved the safety invariants. The combined check
settled ten obligations and the audit closed 41 mutations. Completion
and deadlock freedom rely on bounded exploration. Neither the OS calls
nor the sorter's nested join ordering are established by that proof.
