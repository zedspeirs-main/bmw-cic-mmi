#ifndef CP_BYTE_BRIDGE_H
#define CP_BYTE_BRIDGE_H
#include <stdint.h>

/* Generic nonblocking, ordered stream. >0 bytes, 0 would block, <0 fatal
 * (including EOF). The implementation must never return more than requested.
 * One worker owns both endpoints; the bridge does not close either endpoint. */
struct cp_byte_io {
    void *user;
    int (*read)(void *user, unsigned char *buf, unsigned len);
    int (*write)(void *user, const unsigned char *buf, unsigned len);
};
typedef int (*cp_bridge_guard_fn)(void *user); /* >0 current session authorized */
#define CP_BRIDGE_BUFFER 16384u
enum cp_bridge_error {
    CP_BRIDGE_OK, CP_BRIDGE_CONFIG, CP_BRIDGE_REVOKED, CP_BRIDGE_IDLE_TIMEOUT,
    CP_BRIDGE_STALL, CP_BRIDGE_IO
};
struct cp_bridge_queue {
    unsigned char data[CP_BRIDGE_BUFFER];
    unsigned offset, len;
    uint32_t last_write;
};
struct cp_byte_bridge {
    struct cp_byte_io side[2];
    struct cp_bridge_queue pending[2]; /* source i, destination 1-i */
    cp_bridge_guard_fn guard;
    void *guard_user;
    uint32_t idle_ms, stall_ms, last_progress;
    enum cp_bridge_error error;
    int running;
};
/* now_ms: monotonic milliseconds modulo 2^32. Caller provides periodic steps,
 * even when idle. Nonzero timeouts: idle <= 1 hour, stall <= 60 seconds. */
int cp_byte_bridge_init(struct cp_byte_bridge *, const struct cp_byte_io *,
                        const struct cp_byte_io *, cp_bridge_guard_fn, void *,
                        unsigned idle_ms, unsigned stall_ms, uint32_t now_ms);
/* Nonblocking, bounded work: -1 terminal, 0 idle, 1 made progress.
 * On terminal error discard queued bytes; close both connections and never
 * retry those bytes in a new protocol session. No graceful half-close. */
int cp_byte_bridge_step(struct cp_byte_bridge *, uint32_t now_ms);
void cp_byte_bridge_clear(struct cp_byte_bridge *);
#endif
