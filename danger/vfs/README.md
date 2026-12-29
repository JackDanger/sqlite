# SQLite VFS locking model

`rollback_lock.dg` models the rollback-journal exclusion sequence from
`src/os_unix.c:unixLock`. A short shared gate serializes reader admission with
publication of PENDING. The writer drains admitted readers before taking
EXCLUSIVE. The `skip_drain` variant must violate `exclusive_has_no_readers`.

Run it with a current Danger checkout:

```sh
danger check danger/vfs/rollback_lock.dg --brief
danger test danger/vfs/rollback_lock.dg --brief
danger audit danger/vfs/rollback_lock.dg --brief
```

The current model checks two reader processes and one writer. It abstracts
POSIX byte-range locks, file descriptors, rollback journal I/O, process death,
network filesystems, and Windows VFS behavior. It is not a translation of the
SQLite VFS implementation. `danger test` passes the default and mutant cases;
`danger audit` closes all 36 generated mutations with no unnoticed or
undecided breaks. This is a strong audit of this reduced model, not a complete
audit of SQLite locking. `danger prove` was not run because the pinned Z3
binary is unavailable on this machine.

Upstream SQLite source revision: `eb562fa8a74a3ab103dba49b5c0f923dc00ee350`.
