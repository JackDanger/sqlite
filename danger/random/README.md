# Shared PRNG state

`prng_serialization.dg` reduces `sqlite3_randomness()` from `src/random.c` to
two concurrent one-byte requests against an already initialized 64-byte output
block. SQLite acquires `SQLITE_MUTEX_STATIC_PRNG` before reading the shared
remaining-byte count, copying output, and decrementing that count. The model
checks that both requests receive different byte positions and the cursor
advances by two.

`drop_prng_mutex` lets both callers observe the same cursor before either
stores its update. The expected failure catches overlapping output positions
and the lost cursor decrement.

This abstraction does not model PRNG seeding, ChaCha20 rounds, entropy-source
behavior, requests larger than one byte, or the mutex provider implementation.
It establishes the buffer-consumption serialization contract only.

With the strengthened refill/counter model, `check` settles all claims,
`test` passes 6/6 cases, and `audit` is strong with 32/32 generated
mutations closed. `danger_randomness` in `danger/native/lib.dg` implements
the ChaCha20 block function and serialized buffer cursor in Danger.
