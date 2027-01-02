#include <stdlib.h>

/* Panic-abort runtime hooks matching `rustc -C panic=abort` for unproved functions.
** All Z3-proved contracts in danger/native/contracts.rs have zero panic branches. */
void rattle_user_abort(void) {
    abort();
}

long rattle_system_call(long n, long a1, long a2, long a3, long a4, long a5, long a6) {
    (void)n; (void)a1; (void)a2; (void)a3; (void)a4; (void)a5; (void)a6;
    abort();
}
