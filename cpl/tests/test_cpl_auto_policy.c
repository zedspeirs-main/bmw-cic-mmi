#include <assert.h>
#include <stdio.h>
#include <limits.h>
#include "../src/cic/cpl_auto_retry.h"
#include "../src/cic/cpl_auto_policy.h"
int main(void)
{
    /* Exhaustive presence matrix (real iPhone, known hung USB, dongle,
     * wireless platform preference). USB always wins. */
    for (int iphone = 0; iphone <= 1; ++iphone)
        for (int hung = 0; hung <= 1; ++hung)
            for (int rtl = 0; rtl <= 1; ++rtl)
                for (int preference = 0; preference <= 3; ++preference) {
                    const int observed = cpl_auto_select(iphone, hung, rtl, preference);
                    const int expected = iphone || hung ? CPL_AUTO_USB :
                                         rtl && preference != CPL_WIRELESS_AA ? CPL_AUTO_WIFI : CPL_AUTO_NONE;
                    assert(observed == expected);
                    for (int requested = -1; requested <= 3; ++requested)
                        assert(cpl_auto_matches(requested, observed) ==
                               ((requested == CPL_AUTO_USB || requested == CPL_AUTO_WIFI) &&
                                requested == expected));
                }
    /* Queued USB job loses its phone: never promote it to Wi-Fi. */
    assert(!cpl_auto_matches(CPL_AUTO_USB, cpl_auto_select(0,0,1,0)));
    /* New AA installation invalidates a queued standalone wireless start. */
    assert(!cpl_auto_matches(CPL_AUTO_WIFI, cpl_auto_select(0,0,1,1)));
    /* Wired USB recovery retains its transport, even with both dongles. */
    assert(cpl_auto_matches(CPL_AUTO_USB, cpl_auto_select(0,1,1,1)));
    assert(cpl_auto_select(0,0,1,-1) == CPL_AUTO_NONE);
    assert(cpl_auto_select(0,0,1,99) == CPL_AUTO_NONE);
    /* Revoking explicit CarPlay preference refuses a queued wireless start. */
    assert(cpl_auto_matches(CPL_AUTO_WIFI, cpl_auto_select(0,0,1,CPL_WIRELESS_CARPLAY)));
    assert(!cpl_auto_matches(CPL_AUTO_WIFI, cpl_auto_select(0,0,1,CPL_WIRELESS_AA)));
    for (int automatic = 0; automatic <= 1; ++automatic)
        for (int video = 0; video <= 1; ++video)
            assert(cpl_auto_media_ready(automatic, video) == (!automatic || video));
    for (int target = 0; target <= 2; ++target)
        for (int seen = 0; seen <= 1; ++seen)
            for (int pref = -1; pref <= 3; ++pref)
                assert(cpl_auto_idle_revoke(target, seen, pref) ==
                    (target == CPL_AUTO_WIFI && !seen &&
                     pref != CPL_WIRELESS_STANDALONE && pref != CPL_WIRELESS_CARPLAY && pref != CPL_WIRELESS_HANDOFF));
    /* Transport switches are held, not consumed, until teardown is
     * complete. Same-transport re-enumeration cannot preempt or undo a
     * manual Disconnect. A missing target cancels any queued arrival. */
    assert(cpl_auto_pending_action(CPL_AUTO_USB,CPL_AUTO_WIFI,1,0,1,0)==CPL_PENDING_WAIT);
    assert(cpl_auto_pending_action(CPL_AUTO_USB,CPL_AUTO_WIFI,0,0,1,0)==CPL_PENDING_WAIT);
    assert(cpl_auto_pending_action(CPL_AUTO_USB,CPL_AUTO_WIFI,0,0,0,0)==CPL_PENDING_WAIT);
    assert(cpl_auto_pending_action(CPL_AUTO_USB,CPL_AUTO_WIFI,0,0,0,1)==CPL_PENDING_START);
    assert(cpl_auto_pending_action(CPL_AUTO_WIFI,CPL_AUTO_USB,1,0,1,1)==CPL_PENDING_WAIT);
    assert(cpl_auto_pending_action(CPL_AUTO_WIFI,CPL_AUTO_WIFI,1,0,0,1)==CPL_PENDING_DROP);
    assert(cpl_auto_pending_action(CPL_AUTO_WIFI,CPL_AUTO_WIFI,0,1,0,1)==CPL_PENDING_DROP);
    assert(cpl_auto_pending_action(CPL_AUTO_NONE,CPL_AUTO_WIFI,1,0,0,1)==CPL_PENDING_DROP);
    assert(cpl_auto_pending_action(99,CPL_AUTO_NONE,0,0,0,1)==CPL_PENDING_DROP);
    /* Transport revoked after worker creation is a deferred admission,
     * not a real connection requiring a physical unplug. */
    for (int result = -1; result <= 3; ++result)
        for (int automatic = 0; automatic <= 1; ++automatic)
            for (int shown = 0; shown <= 1; ++shown)
                for (int stop = 0; stop <= 1; ++stop)
                    assert(cpl_auto_admission_deferred(result, automatic, shown, stop) ==
                           (automatic && !shown && !stop &&
                           (result == CPL_START_RADIO_BUSY || result == CPL_START_TARGET_GONE)));
    /* The next eligible transport can be selected without a fake unplug. */
    assert(cpl_auto_admission_deferred(CPL_START_TARGET_GONE,1,0,0));
    assert(cpl_auto_pending_action(CPL_AUTO_USB,CPL_AUTO_USB,0,0,0,1)==CPL_PENDING_START);
    assert(!cpl_auto_admission_deferred(CPL_START_TARGET_GONE,1,0,1));
    struct cpl_auto_retry r = {CPL_AUTO_NONE,0,0};
    assert(cpl_retry_busy(&r,CPL_AUTO_WIFI,1000));
    assert(!cpl_retry_due(&r,CPL_AUTO_WIFI,5999));
    assert(cpl_retry_due(&r,CPL_AUTO_WIFI,6000) == CPL_AUTO_WIFI);
    assert(!cpl_retry_busy(&r,CPL_AUTO_WIFI,6000)); /* no extension */
    assert(!cpl_retry_due(&r,CPL_AUTO_WIFI,6001));
    assert(cpl_retry_due(&r,CPL_AUTO_WIFI,11000) == CPL_AUTO_WIFI);
    assert(!cpl_retry_due(&r,CPL_AUTO_WIFI,31000)); /* deadline */
    assert(r.target == CPL_AUTO_NONE);
    assert(cpl_retry_busy(&r,CPL_AUTO_WIFI,40000));
    assert(!cpl_retry_due(&r,CPL_AUTO_NONE,45000)); /* preference revoked */
    assert(r.target == CPL_AUTO_NONE);
    assert(cpl_retry_busy(&r,CPL_AUTO_USB,ULONG_MAX-1000));
    assert(cpl_retry_due(&r,CPL_AUTO_USB,3999) == CPL_AUTO_USB); /* wrap */
    cpl_retry_clear(&r); /* user Disconnect or Auto-off */
    assert(!cpl_retry_due(&r,CPL_AUTO_USB,9000));
    puts("CarPlay auto transport policy: PASS (32 presence/preference combinations + deferred transport + cancelled admission + bounded retry)");
    return 0;
}

