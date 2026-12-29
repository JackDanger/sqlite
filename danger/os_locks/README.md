# SQLite OS lock models

## POSIX close and inode locks

`posix_close.dg` models the SQLite Unix VFS rule described beside
`unixInodeInfo` in `src/os_unix.c` (around `setPendingFd`,
`closePendingFds`, and `unixClose`). POSIX record locks belong to the
process. Closing another descriptor for the same inode can clear the process's
locks, so SQLite queues an unused descriptor while the inode has locks and
closes queued descriptors after the final lock is released.

The model considers two lock holders and one concurrent close on one inode.
It checks that a held process lock survives the close and that a queued
close is drained after both holders finish. The `close_locked_descriptor`
variant drops the process lock immediately. The `skip_release_wait` variant
lets holders finish without observing the close-side release signal.

With Danger `1413df360`, `danger check` passes with nine settled claims,
`danger test` passes six coarse/fine cases, and `danger audit` is strong.
The four mutations involving relaxed ordering are refused as races, while no
mutation is unnoticed or untested.

This does not model cross-process ownership, descriptor reuse, every POSIX
fcntl transition, LinuxThreads compatibility, `flock`, Windows locks, actual
file descriptors, or I/O. It is a protocol model of one SQLite Unix-VFS close
hazard, not a translation of the OS locking implementation.

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.

## Windows pending-byte admission

`windows_pending_gate.dg` reduces `winLock()` and `winUnlock()` in
`src/os_win.c` to the admission protocol around SQLite's `PENDING_BYTE` and
shared-byte range. A reader admitted before a writer's pending lock may finish;
the pending phase blocks later readers while the writer drains earlier readers
and takes the exclusive range. The model checks that exclusive ownership never
overlaps readers and that the pending gate remains in force during the drain.

The reader's short shared lock on the pending byte, its shared-region lock, and
release of that temporary byte lock are represented as one serialized
admission step. A reader-release signal represents already admitted reads
finishing independently. The model abstracts `LockFileEx`, Windows error and
retry behavior, byte offsets, read-only handling, `winCheckReservedLock`, and
the kernel's lock ownership. It does not establish Windows implementation
equivalence or model every lock transition.

With Danger `67401ecc9d262cfc8d0d20a319c2fedba9de1c29`, check passes with ten
settled claims, all six coarse/fine test cases pass, and audit is strong with
32/32 mutations closed. `danger prove` settles every claim and writes the
checked helper facts in `windows_pending_gate.proof`. The
`reader_ignores_pending_gate` and `writer_skips_reader_drain` variants are
expected to violate the corresponding safety claims.

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.
