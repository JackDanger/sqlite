# Automatic extension registry

`registry_fastpath.dg` isolates access to the automatic-extension count
`sqlite3Autoext.nExt` in `src/loadext.c`. Registration, cancellation, and reset
read or mutate the registry while holding `SQLITE_MUTEX_STATIC_MAIN`.
`sqlite3AutoLoadExtensions()` has an empty-list fast path that reads `nExt`
before it acquires that mutex. `openDatabase()` calls the loader while holding
the new connection's `db->mutex` in `src/main.c`; that is a different mutex.

The checked access contract serializes the count read with registry writes.
The `source_unlocked_empty_fastpath` variant represents the unlocked source
read and is expected to violate the no-overlapping-access claim when a
registration update crosses that read. The model uses atomic byte cells to
make the access interleaving explicit; SQLite's `nExt` field is a non-atomic
`u32`. It does not model C's undefined behavior for a data race, nor does it
claim an extension callback must run for every open call that overlaps a
registration call.

There is a **possible source race candidate**, not a confirmed SQLite bug.
The source has a reader and writers without a common mutex at this fast path,
but I have not reproduced a sanitizer report or established the public API's
required ordering for overlapping open and registration calls. The expected
failure in this model is an injected source-shaped variant; it is not evidence
that an upstream SQLite execution was observed to fail.

Validation with Danger `ab096c460cab5c558e6a755e0379b982ae5dc9bb`:

- `check`: pass, 12 settled claims
- `test`: 6/6 cases pass
- `audit`: strong, all 31 generated mutations closed

Commands:

```sh
danger check danger/loadext/registry_fastpath.dg --brief
danger test danger/loadext/registry_fastpath.dg --brief
danger audit danger/loadext/registry_fastpath.dg --brief
```
