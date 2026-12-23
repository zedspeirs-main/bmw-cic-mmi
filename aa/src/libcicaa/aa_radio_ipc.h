#ifndef AA_RADIO_IPC_H
#define AA_RADIO_IPC_H
#include "aa_wl_bootstrap.h"
/* Separate AA process; caller owns preconnected trusted AF_UNIX control fd.
 * Returns 1 only when provider acknowledges a successful phone bootstrap.
 * Caller closes fd on all outcomes; on failure must also close projection fd.
 * Timeout includes waiting for credentials, bootstrap and acknowledgment.
 * guard is mandatory, must be nonblocking, and returns >0 while approved.
 * No network listener, USB library, or provider code is linked here. */
int aa_radio_ipc_bootstrap(int fd,unsigned timeout_ms,int (*guard)(void *),
                          void *user,enum aa_wl_error *error);
#endif
