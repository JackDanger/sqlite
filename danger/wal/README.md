# SQLite WAL protocol model

`protocol.dg` models a reader holding a WAL snapshot while writers append
frames and a checkpointer backfills frames. It also checks that two scheduled
writers never own the write transaction at once. These are the protocol
properties around `sqlite3WalBeginReadTransaction()`,
`sqlite3WalBeginWriteTransaction()`, `sqlite3WalEndWriteTransaction()`, and
`sqlite3WalCheckpoint()` in `src/wal.c`. The read-mark rules and checkpoint
bound are documented beside `WalCkptInfo.aReadMark[]` in the same file.

`restart_checkpoint.dg` covers the later RESTART/TRUNCATE barrier in
`walCheckpoint()` (`src/wal.c`, around lines 2444–2478) and the reset performed
by `walRestartHdr()` (around lines 2230–2254). It checks that a fully
backfilled WAL is not restarted while a reader still holds a WAL read mark,
that a busy restart leaves the generation intact, and that the reader is
released after the checkpoint attempt. `skip_reader_barrier` is an expected
bug that changes the WAL generation under a pinned reader. `no_reader` checks
the successful restart and truncate path when no reader blocks it.

This model reduces SQLite's exclusive range of WAL read-lock slots to one
boolean and treats the restart plus truncate as a single state transition. It
does not cover lock admission races between processes, VFS file operations,
crashes between header reset and truncation, partial checkpoints, or WAL-index
recovery.

The protocol model uses one reader, two possible writers, two appended frames,
and one checkpoint. It abstracts WAL-index memory, POSIX locks, checksum and
frame I/O, checkpoint restart, multiple reader slots, snapshot recovery,
process failure, and busy-handler behavior. The mutants remove the read-mark
clamp or allow overlapping writers. The restart model abstracts one reader
lock slot as noted above. These are bounded protocol models, not
implementations of SQLite's WAL code.

`shm_lock_compat.dg` checks the lock-slot compatibility rules underneath the
WAL protocol. It models two connections holding shared locks on one reader
slot and a checkpointer trying to acquire that same slot exclusively. The
shared count is per shared-memory node, so releasing one connection must keep
the OS-level shared lock while another connection still holds the slot. The
`ignore_shared_readers` variant grants exclusive access despite active shared
holders and is expected to violate the mutual-exclusion claim. The modeled
slot corresponds to `WAL_READ_LOCK(0)` (shared-memory lock index 3).

This is a bounded model of one lock slot and two local connections. It
abstracts the OS lock call, other processes, lock ranges, the other seven WAL
lock slots, the `SQLITE_ENABLE_SETLK_TIMEOUT` mutex path, and WAL-index
protocol state. It does not model selecting read marks or checkpoint ranges;
those remain in `protocol.dg` and `restart_checkpoint.dg`.

With a current Danger CLI:

```sh
danger check danger/wal/protocol.dg --brief
danger test danger/wal/protocol.dg --brief
danger audit danger/wal/protocol.dg --brief
danger prove danger/wal/protocol.dg --brief

danger check danger/wal/restart_checkpoint.dg --brief
danger test danger/wal/restart_checkpoint.dg --brief
danger audit danger/wal/restart_checkpoint.dg --brief

danger check danger/wal/shm_lock_compat.dg --brief
danger test danger/wal/shm_lock_compat.dg --brief
danger audit danger/wal/shm_lock_compat.dg --brief
```

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.

On the M1 Pro check at integration, `check` passed with 13 settled claims,
`test` passed both atomicity modes for all three expectations, and `audit`
closed all 38 breaks. `prove` is currently refused because the pinned Z3
5.5.0 executable is missing from this machine's cache.

With Danger upstream `67401ecc9d262cfc8d0d20a319c2fedba9de1c29`, the restart
model passed `check` with 15 settled claims, `test` with 6/6 cases, and a
strong `audit` with 24/24 generated breaks closed. These results are bounded
to the model above.

With the same Danger build, the SHM compatibility model passed `check` with 9
settled claims, `test` with 4/4 cases, and a strong `audit` with 18/18
generated breaks closed.
