# SQLite WAL protocol model

`protocol.dg` models a reader holding a WAL snapshot while writers append
frames and a checkpointer backfills frames. It also checks that two scheduled
writers never own the write transaction at once. These are the protocol
properties around `sqlite3WalBeginReadTransaction()`,
`sqlite3WalBeginWriteTransaction()`, `sqlite3WalEndWriteTransaction()`, and
`sqlite3WalCheckpoint()` in `src/wal.c`. The read-mark rules and checkpoint
bound are documented beside `WalCkptInfo.aReadMark[]` in the same file.

The model uses one reader, two possible writers, two appended frames, and one
checkpoint. It abstracts WAL-index memory, POSIX locks, checksum and frame
I/O, checkpoint restart, multiple reader slots, snapshot recovery, process
failure, and busy-handler behavior. The mutants remove the read-mark clamp or
allow overlapping writers. This is a bounded protocol model, not an
implementation of SQLite's WAL code.

With a current Danger CLI:

```sh
danger check danger/wal/protocol.dg --brief
danger test danger/wal/protocol.dg --brief
danger audit danger/wal/protocol.dg --brief
danger prove danger/wal/protocol.dg --brief
```

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.

On the M1 Pro check at integration, `check` passed with 13 settled claims,
`test` passed both atomicity modes for all three expectations, and `audit`
closed all 38 breaks. `prove` is currently refused because the pinned Z3
5.5.0 executable is missing from this machine's cache.
