#ifndef CPL_AUTO_RETRY_H
#define CPL_AUTO_RETRY_H
#include "cpl_auto_policy.h"
#define CPL_RADIO_RETRY_MS 5000UL
#define CPL_RADIO_RETRY_WINDOW_MS 30000UL
struct cpl_auto_retry {
    int target;
    unsigned long first, last;
};
static inline void cpl_retry_clear(struct cpl_auto_retry *r)
{
    r->target = CPL_AUTO_NONE; r->first = r->last = 0;
}
/* Do not extend an existing wait window after a repeated busy response. */
static inline int cpl_retry_busy(struct cpl_auto_retry *r, int target,
                                 unsigned long now)
{
    if (!cpl_auto_matches(target, target)) return 0;
    if (r->target == target) return 0;
    r->target = target; r->first = r->last = now;
    return 1;
}
/* Unsigned subtraction tolerates monotonic clock wrap on SH4. */
static inline int cpl_retry_due(struct cpl_auto_retry *r, int observed,
                                unsigned long now)
{
    if (r->target == CPL_AUTO_NONE) return CPL_AUTO_NONE;
    if (!cpl_auto_matches(r->target, observed) ||
        now - r->first >= CPL_RADIO_RETRY_WINDOW_MS) {
        cpl_retry_clear(r);
        return CPL_AUTO_NONE;
    }
    if (now - r->last < CPL_RADIO_RETRY_MS) return CPL_AUTO_NONE;
    r->last = now;
    return r->target;
}
#endif
