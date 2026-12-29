# VDBE sorter refill handoff

`incr_double_buffer.dg` models the multi-threaded `IncrMerger` refill protocol
in `src/vdbesort.c`. The reader consumes `aFile[0]` while a worker fills
`aFile[1]`. At the buffer boundary, the reader waits for the worker's
completion signal before switching buffers. The worker may report end of input
only after it finishes populating the output buffer.

The model has one worker, two buffers, one refill, and one boundary crossing.
It checks that the reader does not consume an empty buffer, that the published
chunk is complete, and that EOF follows refill completion. Mutations skip the
wait, write into the buffer being read, or report EOF before the refill is
ready. This is a bounded model of the handoff protocol; it does not model the
merge tree, file I/O, errors, repeated refills, or SQLite's thread provider.

With Danger `1413df360`, `danger test` passes all 8 coarse/fine cases and the
audit is strong, closing all 29 generated mutations. `danger check` settles 11
claims. The model does not claim equivalence to the C implementation beyond
this stated protocol and bound.

## Native merge handoff and concurrency findings

The Unix threaded swap now calls danger_merge_swap. A failed join returns
before either file changes. A successful join swaps both descriptors and
offsets, then checks for EOF before launching another refill. Z3 5.5.0
proved all claims of incr_double_buffer.dg. The model covers one handoff.
It does not represent comparator selection, OS thread failures or file I/O.

On arm64 macOS, ThreadSanitizer twice reported a one-byte data race in
the original C path with SQLITE_DANGER disabled. A worker in
vdbeSorterFlushThread → vdbeSorterListToPMA → vdbeSorterSort →
vdbeSorterGetCompare read VdbeSorter.typeMask while sqlite3VdbeSorterWrite
on the main thread updated that field. This was found during runtime
validation. No incorrect SQL output was observed. To repeat in a generated
build directory with sqlite3.c and sqlite3.h, set ROOT to the checkout:

    clang -g -O1 -fsanitize=thread -DSQLITE_MAX_WORKER_THREADS=4 \
      -DSQLITE_ENABLE_UNLOCK_NOTIFY -I. sqlite3.c "$ROOT/bench/sort.c" -o tsan-sort
    ./tsan-sort

A separate source candidate is SortSubtask.bDone. The main thread polls
this plain integer before joining and workers write it at completion.
The comment accepts stale hints. Six diagnostic runs changing only
typeMask to atomic access produced no report for bDone. It remains
unconfirmed.

The Danger configuration uses relaxed atomic accesses for both hints.
The writer alone narrows the mask, and workers read a single snapshot.
The join still publishes the actual result. One sanitizer run of the
updated C build completed cleanly. The linked Danger object was built
separately without sanitizer instrumentation, so coverage is incomplete.

A subsequent run via bench/check-tsan.sh added sanitize_thread to the
Danger IR before compilation and verified read and write instrumentation
in the object. The original C path again reported typeMask. The instrumented
Danger sorter finished without a report on that run.
