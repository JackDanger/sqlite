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
