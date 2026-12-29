# OPFS worker protocol

[`opfs_single_flight.dg`](opfs_single_flight.dg) models the shared-memory request handoff used by the OPFS VFS. In `ext/wasm/api/opfs-common-shared.pp.js`, `opRun()` serializes arguments, stores `-1` in the return-code slot, writes an operation ID to `whichOp`, notifies the worker, and waits until the return-code slot changes. In `ext/wasm/api/sqlite3-opfs-async-proxy.pp.js`, `waitLoop()` reads and clears `whichOp`, dispatches that operation, and `storeAndNotify()` publishes its result and notifies the caller.

The model covers one caller, one outstanding operation, and one async worker. It checks that the worker dispatches the requested operation, consumes the request before returning, and that the caller observes the published result. The `wrong_operation` mutant dispatches a different operation; `skip_completion` omits the response and deadlocks the caller. `RC_OK` is a placeholder result: real OPFS calls can also return errors, and their concrete result depends on file state and I/O. This model does not check the SQLite result semantics, message passing, serialization, JavaScript event-loop behavior, or the browser memory model. It abstracts `Atomics.wait`/`notify` as shared atomic state and scheduler interleavings.

Validation with Danger `ab096c460cab5c558e6a755e0379b982ae5dc9bb`:

```text
danger test danger/wasm/opfs_single_flight.dg --brief
passed: 6, failed: 0; audit: strong (29 breaks, none unnoticed)

danger audit danger/wasm/opfs_single_flight.dg --brief
strong; 29 mutations closed
```

No new possible concurrency bug was identified in the inspected OPFS worker protocol. The source comments do describe occasional spurious `Atomics.wait()` wakeups in some browser/load combinations; the implementation handles those by checking the slot value and looping. This model does not reproduce browser-specific wakeup behavior, so that behavior remains outside its scope. `danger prove` was not run.

## OPFS-WL lock admission

[`opfs_wl_lock_admission.dg`](opfs_wl_lock_admission.dg) models the shared and exclusive lock lifecycle for one OPFS filename. `sqlite3-vfs-opfs-wl.pp.js` sends `xLock` and `xUnlock` through the shared VFS proxy. In `sqlite3-opfs-async-proxy.pp.js`, the Web Locks implementation requests `navigator.locks` in `shared` or `exclusive` mode, acquires a sync access handle while holding that Web Lock, and closes the handle before releasing the Web Lock. The model checks that a shared holder and an exclusive holder do not overlap, a sync handle stays inside its holder's Web Lock, and both resources are released at completion. The `bypass_exclusive_admission` and `release_web_lock_before_handle` mutants exercise the two key exclusions.

This model is distinct from `opfs_single_flight.dg`: Web Locks control same-file cross-worker lock admission, while `Atomics.wait`/`notify` on `whichOp` and `rc` carry a single synchronous-to-async worker request and response. The model has one shared holder and one exclusive waiter, and abstracts browser Web Locks queue ordering, JS promise scheduling, OPFS handle errors, and actual file I/O. Although the source says Web Locks can distribute contended requests in FIFO order, it does not promise fairness, so the model makes no fairness claim.

The inspected source also records a possible race in `getSyncHandle()` (`sqlite3-opfs-async-proxy.pp.js`): a file deleted while a worker is waiting to acquire its sync access handle can result in `NotFoundError`; the comment cites one report and says a viable test has been difficult. `GetSyncHandleError.convertRc()` maps this to `SQLITE_CANTOPEN`; it maps `NoModificationAllowedError` to `SQLITE_BUSY`. This is a source-documented candidate, not a finding from this model, which does not cover file deletion or handle acquisition failures. Reopening or recreating the file is mentioned as a possible response in the source comment, not implemented or verified here.

Validation with Danger `ab096c460cab5c558e6a755e0379b982ae5dc9bb`:

```text
danger check danger/wasm/opfs_wl_lock_admission.dg --brief
pass; 20 reachable states settled

danger test danger/wasm/opfs_wl_lock_admission.dg --brief
passed: 6, failed: 0; audit: strong (52 breaks, none unnoticed)

danger audit danger/wasm/opfs_wl_lock_admission.dg --brief
strong; 52 mutations closed
```

`danger prove` was not run.
