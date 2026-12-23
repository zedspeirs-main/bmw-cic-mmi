#ifndef AA_RADIO_PROJECTION_H
#define AA_RADIO_PROJECTION_H
#include "aa_radio_ipc.h"
#include "aa_tcp.h"
/* Provider-independent adapter for the existing aa_session transport contract.
 * One worker; no concurrent close. Do not copy/move a live context. On open,
 * ownership of both distinct descriptors transfers on all outcomes; the
 * control fd is closed before return. Caller closes the context after use.
 * Do not pass an already-open context or use the transport after close.
 * The client guard is checked around IO, not merely during bootstrap. */
struct aa_radio_projection {
    struct aa_tcp tcp;
    aa_transport_t raw;
    int fd;
    int (*guard)(void *);
    void *user;
};
int aa_radio_projection_open(struct aa_radio_projection *,int control_fd,int projection_fd,
    unsigned bootstrap_ms,int send_ms,int (*guard)(void *),void *,
    aa_transport_t *,enum aa_wl_error *);
void aa_radio_projection_close(struct aa_radio_projection *);
#endif
