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
