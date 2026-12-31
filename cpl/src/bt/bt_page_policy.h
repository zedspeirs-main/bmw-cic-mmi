#ifndef BT_PAGE_POLICY_H
#define BT_PAGE_POLICY_H

/* Protocol-neutral round-robin policy. The caller supplies only eligibility
 * bits, never bond keys. Cursor addresses the next candidate, not the number
 * of failures (which saturates independently). */
#define BT_PAGE_FAST_MS 4000UL
#define BT_PAGE_SLOW_MS 30000UL
#define BT_PAGE_FAST_TRIES 8U
#define BT_PAGE_MAX_PEERS 16U

struct bt_page_policy {
    unsigned cursor;
    unsigned failures;
};
static inline void bt_page_reset(struct bt_page_policy *p)
{
    p->cursor = p->failures = 0;
}
static inline int bt_page_choose(struct bt_page_policy *p, unsigned count,
                                 unsigned eligible)
{
    unsigned n;
    if (!count || count > BT_PAGE_MAX_PEERS) return -1;
    for (n = 0; n < count; ++n) {
        unsigned i = (p->cursor % count + n) % count;
        if (eligible & (1U << i)) {
            p->cursor = (i + 1U) % count;
            return (int)i;
        }
    }
    return -1;
}
static inline unsigned long bt_page_failed(struct bt_page_policy *p)
{
    if (p->failures <= BT_PAGE_FAST_TRIES) ++p->failures;
    return p->failures <= BT_PAGE_FAST_TRIES ? BT_PAGE_FAST_MS : BT_PAGE_SLOW_MS;
}
#endif
