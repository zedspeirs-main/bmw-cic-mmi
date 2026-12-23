#ifndef AA_TCP_H
#define AA_TCP_H
#include "aa_core.h"

/* Experimental byte-stream adapter for an already connected POSIX socket.
 * Caller owns fd and closes it after aa_session returns. The adapter sets fd
 * nonblocking; no other reader or writer may use it. A negative callback
 * result is fatal for the session (including a partially sent frame).
 * No discovery, pairing, listener or wireless policy is implemented here. */
struct aa_tcp { int fd; int send_timeout_ms; };
int aa_tcp_attach(struct aa_tcp *ctx, int fd, int send_timeout_ms,
                  aa_transport_t *transport);
#endif
