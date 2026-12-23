#include "cp_byte_bridge.h"

static void clear_bytes(void *ptr, unsigned n)
{
    volatile unsigned char *p = ptr;
    while (n--) *p++ = 0;
}
void cp_byte_bridge_clear(struct cp_byte_bridge *b)
{
    if (b) clear_bytes(b, sizeof *b);
}
static int fail(struct cp_byte_bridge *b, enum cp_bridge_error reason)
{
    clear_bytes(b->pending, sizeof b->pending);
    b->running = 0;
    b->error = reason;
    return -1;
}
int cp_byte_bridge_init(struct cp_byte_bridge *b, const struct cp_byte_io *a,
                        const struct cp_byte_io *c, cp_bridge_guard_fn guard, void *u,
                        unsigned idle, unsigned stall, uint32_t now)
{
    if (!b) return -1;
    cp_byte_bridge_clear(b);
    if (!a || !c || !a->read || !a->write || !c->read || !c->write ||
        !guard || !idle || idle > 3600000u || !stall || stall > 60000u)
        return fail(b, CP_BRIDGE_CONFIG);
    b->side[0].user = a->user; b->side[0].read = a->read; b->side[0].write = a->write;
    b->side[1].user = c->user; b->side[1].read = c->read; b->side[1].write = c->write;
    b->guard = guard; b->guard_user = u;
    b->idle_ms = idle; b->stall_ms = stall; b->last_progress = now;
    if (guard(u) <= 0) return fail(b, CP_BRIDGE_REVOKED);
    b->running = 1;
    return 0;
}
int cp_byte_bridge_step(struct cp_byte_bridge *b, uint32_t now)
{
    unsigned i;
    int progress = 0;
    if (!b || !b->running) return -1;
    if (b->guard(b->guard_user) <= 0) return fail(b, CP_BRIDGE_REVOKED);
    if ((uint32_t)(now - b->last_progress) >= b->idle_ms)
        return fail(b, CP_BRIDGE_IDLE_TIMEOUT);
    for (i = 0; i < 2; ++i) {
        struct cp_bridge_queue *q = &b->pending[i];
        struct cp_byte_io *src = &b->side[i], *dst = &b->side[1-i];
        int rc;
        if (q->len) {
            if ((uint32_t)(now - q->last_write) >= b->stall_ms)
                return fail(b, CP_BRIDGE_STALL);
            if (b->guard(b->guard_user) <= 0) return fail(b, CP_BRIDGE_REVOKED);
            rc = dst->write(dst->user, q->data + q->offset, q->len);
            if (rc < 0 || (unsigned)rc > q->len) return fail(b, CP_BRIDGE_IO);
            if (rc > 0) {
                q->offset += (unsigned)rc;
                q->len -= (unsigned)rc;
                q->last_write = now;
                progress = 1;
            }
        }
        /* Read again only after draining: no unbounded buffering or
         * memmove on the hot path, and backpressure reaches the source. */
        if (!q->len) {
            q->offset = 0;
            if (b->guard(b->guard_user) <= 0) return fail(b, CP_BRIDGE_REVOKED);
            rc = src->read(src->user, q->data, sizeof q->data);
            if (rc < 0 || (unsigned)rc > sizeof q->data) return fail(b, CP_BRIDGE_IO);
            if (rc > 0) {
                q->len = (unsigned)rc;
                q->last_write = now;
                progress = 1;
            }
        }
    }
    if (progress) b->last_progress = now;
    return progress;
}
