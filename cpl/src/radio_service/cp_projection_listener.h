#ifndef CP_PROJECTION_LISTENER_H
#define CP_PROJECTION_LISTENER_H
#include "cp_byte_bridge.h"

struct netif;
struct cp_projection_listener;
struct cp_projection_conn;
/* Callback must verify the live AP's authenticated station/session and the
 * separately approved Bluetooth handoff. IP match alone is not authorization.
 * Callback is called outside the lwIP core lock, must not block. */
typedef int (*cp_projection_authorize_fn)(void *user, const uint8_t peer_ip[4]);
/* Opens one IPv4 TCP listener on the actual private /24 AP (.1), expected
 * client .2. Binds both exact IP and lwIP netif, no wildcard/default fallback.
 * The netif is borrowed and MUST outlive listener and accepted connection.
 * All operations are by one worker; no concurrent close or netif removal. */
struct cp_projection_listener *cp_projection_listener_open(struct netif *,
                const uint8_t client_ip[4], unsigned port, cp_projection_authorize_fn, void *);
/* Nonblocking accept: 1 accepted (listener becomes consumed), 0 no pending,
 * -2 rejected peer (may retry within caller's bounded admission deadline),
 * -1 fatal. Caller owns accepted connection and closes it after bridge ends. */
int cp_projection_listener_accept(struct cp_projection_listener *, struct cp_projection_conn **);
void cp_projection_listener_close(struct cp_projection_listener *);
/* Borrowed callback context; valid while conn lives. */
int cp_projection_conn_io(struct cp_projection_conn *, struct cp_byte_io *);
void cp_projection_conn_close(struct cp_projection_conn *);
#endif
