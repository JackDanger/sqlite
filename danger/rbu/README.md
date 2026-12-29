# SQLite RBU VFS cross-file lifetime

`cross_file_lifetime.dg` models the lifetime dependency between an RBU main
database handle and a later WAL-file or `xAccess()` operation. The source
registers main handles in the mutex-protected `pMain` and `pMainRbu` lists,
looks them up by their WAL-name pointer, and removes them before the underlying
file is closed. A lookup returns a raw `rbu_file *` after releasing the list
mutex, so this model also makes the caller-serialization dependency explicit:
the matched handle must remain live until `rbuVfsOpen()` or `rbuVfsAccess()`
finishes using it.

The model's baseline assumes SQLite serializes operations on the same
connection across lookup, use, and close. `no_connection_serialization`
removes that protection and expects a stale-pointer use. `free_before_unlink`
reverses the source's remove-before-close order and expects a dead entry to
remain published. These variants are demonstrations of the required ordering,
not reports of confirmed SQLite defects.

Scope: one main handle, one matching WAL lookup, and one close. It abstracts
the linked-list walk and pointer identity as atomic under the RBU VFS list
mutex; it does not model path canonicalization, multiple matching connections,
RBU stage transitions, lower VFS behavior, or allocation/free internals. In
particular, the same-connection serialization assumption is a boundary of this
model and should be rechecked if the VFS call paths or SQLite threading
contract change.

Source: `ext/rbu/sqlite3rbu.c`, `rbuMainlistAdd()`, `rbuMainlistRemove()`,
`rbuFindMaindb()`, `rbuVfsOpen()`, `rbuVfsAccess()`, and `rbuVfsClose()`.
Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.

Run with a current Danger build:

```sh
danger check danger/rbu/cross_file_lifetime.dg
danger test danger/rbu/cross_file_lifetime.dg
danger audit danger/rbu/cross_file_lifetime.dg
```
