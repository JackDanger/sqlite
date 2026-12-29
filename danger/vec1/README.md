# vec1 training worker model

`training_partition.dg` models the optional `ext/vec1` training path with two
Lloyd's jobs over four vectors. `ASSIGN_VECTORS_TO_JOB` in `ext/vec1/vec1.c`
assigns each job a contiguous range. `vec1LloydsWork` writes the job's
`aCount` and `aSum` buffers, which are private to that job. The queue worker
runs `xWork` before linking the job onto `pFinished` under the queue mutex;
`vec1JobQueueFinishJobs` consumes finished jobs before the caller combines
their accumulators.

The model checks that each input vector belongs to one job, the combined
count and sum match the four inputs, and a finished job publishes its private
result. Its mutations overlap the ranges and publish completion before work.
This represents the ownership and completion boundary; it does not model
floating-point rounding, multiple training iterations, allocation or error
paths, mutex implementation details, or the complete waiting-list scheduler.
`vec1` is an optional extension, so this model does not describe SQLite core
connections or the default SQLite build.

Validated with Danger `ab096c460cab5c558e6a755e0379b982ae5dc9bb`:
`check` passes; all 6 coarse/fine expectations pass; the strong audit closes
57 mutations.
