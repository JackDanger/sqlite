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

With Danger `67401ecc9d262cfc8d0d20a319c2fedba9de1c29`, `check` settled 9
claims, `test` passed 4/4 cases, and `audit` was strong with 22/22 generated
mutations closed.
