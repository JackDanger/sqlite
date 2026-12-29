# POSIX close and inode lock model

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
