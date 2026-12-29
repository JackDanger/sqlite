# Online backup concurrency model

`step_update.dg` models the source-before-destination lock order in
`src/backup.c` (`sqlite3_backup_step`) and the source-write callback path
(`backupUpdate` / `sqlite3BackupUpdate`). A page copied before a source write
must be refreshed by the callback. A page copied after the write sees the new
value directly. The `skip_update` mutant demonstrates the stale-backup failure.

Run:

```sh
/Users/jackdanger/www/danger/target/release/danger check danger/backup/step_update.dg --brief
/Users/jackdanger/www/danger/target/release/danger test danger/backup/step_update.dg --brief
/Users/jackdanger/www/danger/target/release/danger audit danger/backup/step_update.dg --brief
```

The model represents one page and one source write. It does not implement the
SQLite backup API, page cache, disk persistence, multi-page restart, busy/locked
return codes, or concurrent unsynchronized calls to `backup_remaining()` and
`backup_pagecount()`. SQLite documents the latter as non-thread-safe in the
`THREAD SAFETY NOTES` block near the top of `src/backup.c`.

The native arm64 path now attaches and detaches backups from the pager
list in Danger. It walks the list on source updates, locks each eligible
destination for the page copy, and preserves a failed copy's error code.
External changes rewind every attached backup to page one. SQLite still
owns source locking, page I/O, transactions and allocation.

Z3 5.5.0 proved both invariants in step_update.dg. The model covers one
page and one destination. The two-destination list, restart behavior,
error handling and ABI remain outside that proof.
