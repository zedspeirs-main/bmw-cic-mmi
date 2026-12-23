#ifndef AA_WL_WORKER_H
#define AA_WL_WORKER_H
#include "aa_core.h"
#include "aa_wl_bootstrap.h"
/* Separate AA process: trusted, already connected generic byte transport.
 * clock returns monotonic ms modulo 2^32; guard confirms local authorization.
 * Caller owns transport, must bound its send timeout, and close it on failure.
 * No global state, Bluetooth stack, AP, or projection connection here.
 * Returns 1 after both phone status confirmations, -1 otherwise.
 * Neither credentials nor raw phone messages are logged. */
int aa_wl_run(aa_transport_t *, const struct aa_wl_config *,
              uint32_t (*clock_ms)(void *), int (*guard)(void *), void *,
              enum aa_wl_error *error);
#endif
