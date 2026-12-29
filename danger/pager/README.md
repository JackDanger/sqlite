# Pager phase model

`transition.dg` encodes pager phase names from `src/pager.c` and checks that a
write reaches `WRITER_CACHEMOD` before database modification, and that commit
publication follows the database write. Its variants skip the cache phase or
publish a commit too early.

This is a focused executable model, not a replacement for `pager.c`. It does
not model journal contents, file-system errors, rollback recovery, WAL, or VFS
locks. The VFS locking model is maintained separately.

Run `danger test danger/pager/transition.dg --brief` from the repository root.
