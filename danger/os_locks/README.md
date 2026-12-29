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

## POSIX same-process lock upgrade

`posix_pending_upgrade.dg` models the inode-wide lock state transition in
`unixLock()` and `posixUnlock()` in `src/os_unix.c`. It starts with two
`unixFile` handles in one process: one holds RESERVED and one holds SHARED.
When the first handle asks for EXCLUSIVE, SQLite obtains the PENDING byte,
records PENDING in the file and inode state, and returns BUSY while
`unixInodeInfo.nShared > 1`. That failed attempt deliberately leaves the
PENDING gate in place. The second handle's unlock drops `nShared`; a reader
from another process also drains; a retry can then take EXCLUSIVE. A later
same-process handle is not admitted to SHARED during the pending interval.

The three expected mutations remove the pending gate, ignore the
same-process `nShared` guard, or clear PENDING after the BUSY return. Each
breaks its matching claim. These are model mutations, not observed SQLite
bugs. The model does not represent actual `fcntl()` calls, errno mapping,
byte offsets, kernel lock ownership, NFS downgrade handling, threads racing
inside syscalls, or a complete per-file lock state machine. It abstracts each
inode-mutex-protected state transition as one step and bounds the scenario to
two local handles and one external reader.

With Danger `ab096c460cab5c558e6a755e0379b982ae5dc9bb`, `danger check` passes
with eight settled claims, `danger test` passes all eight coarse/fine cases,
and `danger audit` is strong (49 generated mutations closed). `danger prove`
also settled every claim. This is a bounded protocol model and does not
establish equivalence to SQLite's C implementation or prove absence of every
POSIX locking defect.

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.

## POSIX exclusive downgrade and final reader release

`posix_downgrade.dg` models the ordinary `posixUnlock()` transition in
`src/os_unix.c`: an EXCLUSIVE handle is downgraded by setting the shared byte
range to a read lock before clearing PENDING and RESERVED. The inode lock level
then becomes SHARED. This downgrade preserves `nShared` and `nLock`; a later
SHARED handle in the same process can join the inode lock, and only the final
`NO_LOCK` release drops the shared-range OS lock and makes the inode NO_LOCK.
This is distinct from the pending-upgrade model, which ends at EXCLUSIVE and
does not cover downgrade or the subsequent reference-counted release.

The bounded scenario starts with one EXCLUSIVE handle, downgrades it, joins a
second same-process reader, and releases both handles. It checks that the
shared count matches live handle ownership, any nonzero reader count retains a
process lock, and the final release clears the inode lock. The three expected
mutations clear the shared-range lock during downgrade, decrement `nShared`
during downgrade, or release the kernel lock before the last reader exits.
These are model mutations, not observed SQLite bugs.

The model abstracts the `fcntl()` calls and their error paths as an atomic
inode-mutex-protected transition. It does not model the Apple NFS workaround
(`handleNFSUnlock`), kernel byte-range ownership, other processes, descriptor
close, or thread interleavings inside syscalls. Audit accepts the six excluded
ordering/predicate mutations as outside this fixed handle lifecycle; audit
closed 37 generated mutations and found no unnoticed break among the rest.
With Danger `ab096c460cab5c558e6a755e0379b982ae5dc9bb`, check passes with seven
settled claims, test passes all eight cases, and audit is strong.

Upstream source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.

## POSIX WAL shared-memory node lifetime

`shm_node_lifetime.dg` models the `unixShmNode.nRef` lifetime protocol in
`src/os_unix.c`. `unixShmMap()` finds or creates the node and increments
`nRef` while `unixEnterMutex()` is held. `unixShmUnmap()` first removes one
connection from `pFirst` under `pShmMutex`, then decrements `nRef` and calls
`unixShmPurge()` for the last reference while still holding `unixEnterMutex()`.
The shared global mutex makes lookup/ref-increment and last-reference
decrement/purge indivisible with respect to each other.

The model schedules one last close against a second connection mapping the
same SHM node. It checks reference count and node generation, and injects
`release_global_before_purge`: after the close reaches zero references, the
second map may retain the still-published node before a stale purge frees it.
That mutation is expected to violate `mapped_handle_has_live_node`. It is a
model mutation, not an observed SQLite defect.

The model abstracts list operations, allocation, `unixMutex` and `pShmMutex`
implementation, OS mapping/unmapping, file descriptors, errors and
cross-process synchronization. Audit accepts document these boundaries; the
checker treats each protected refcount/list transition as one state update.
This model focuses on the gap between a zero reference count and purge, not on
the lower-level linked-list pointer race.

With Danger `67401ecc9d262cfc8d0d20a319c2fedba9de1c29`, check passes with nine
settled claims, all four test cases pass, and audit is strong with 14/14
mutations closed and no unnoticed or undecided breaks.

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
