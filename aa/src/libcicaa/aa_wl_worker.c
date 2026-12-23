#include "aa_wl_worker.h"
struct worker {
    aa_transport_t *t;
    uint32_t (*clock_ms)(void *);
    int (*guard)(void *);
    void *user;
    uint32_t start, timeout;
    enum aa_wl_error failure;
};
static int allowed(struct worker *w)
{
    if (w->guard(w->user) <= 0) { w->failure = AA_WL_UNAUTHORIZED; return 0; }
    if (w->clock_ms(w->user)-w->start >= w->timeout) {
        w->failure = AA_WL_TIMEOUT; return 0;
    }
    return 1;
}
static int send_frame(void *u, const unsigned char *b, unsigned n)
{
    struct worker *w = u;
    int rc;
    if (!allowed(w)) return -1;
    rc = w->t->send(w->t->ctx,b,(int)n);
    return allowed(w) ? rc : -1;
}
int aa_wl_run(aa_transport_t *t, const struct aa_wl_config *cfg,
              uint32_t (*clock_ms)(void *), int (*guard)(void *), void *u,
              enum aa_wl_error *error)
{
    struct aa_wl_bootstrap b;
    struct worker w;
    unsigned char buf[128];
    int rc = -1;
    if (error) *error = AA_WL_CONFIG;
    if (!t || !t->send || !t->recv || !cfg || !clock_ms || !guard) return -1;
    w.t=t; w.clock_ms=clock_ms; w.guard=guard; w.user=u;
    w.start=clock_ms(u); w.timeout=cfg->timeout_ms; w.failure=AA_WL_OK;
    aa_wl_clear(&b);
    if (guard(u) <= 0) { w.failure = AA_WL_UNAUTHORIZED; goto done; }
    if (aa_wl_begin(&b,cfg,send_frame,&w,w.start) < 0) goto done;
    for (;;) {
        uint32_t elapsed, remaining;
        int n;
        if (!allowed(&w)) break;
        elapsed = clock_ms(u)-w.start;
        if (elapsed >= w.timeout) { w.failure = AA_WL_TIMEOUT; break; }
        remaining = w.timeout-elapsed;
        n = t->recv(t->ctx,buf,sizeof(buf),remaining < 50 ? (int)remaining : 50);
        if (!allowed(&w)) break;
        if (n < 0 || n > (int)sizeof(buf)) { w.failure=AA_WL_IO; break; }
        if (!n) continue;
        rc = aa_wl_feed(&b,buf,(unsigned)n,clock_ms(u));
        if (rc) {
            if (rc > 0 && !allowed(&w)) rc = -1;
            break;
        }
        rc = -1;
    }
done:
    if (error) *error = w.failure != AA_WL_OK ? w.failure : b.error;
    aa_wl_clear(&b);
    return rc;
}
