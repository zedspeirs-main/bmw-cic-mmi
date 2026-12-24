#include <assert.h>
#include <stdio.h>
#include "../src/cic/cpl_auto_policy.h"
int main(void)
{
    /* Exhaustive presence matrix (real iPhone, known hung USB, dongle,
     * managed/ambiguous AA radio directory). USB always wins. */
    for (int iphone = 0; iphone <= 1; ++iphone)
        for (int hung = 0; hung <= 1; ++hung)
            for (int rtl = 0; rtl <= 1; ++rtl)
                for (int managed = 0; managed <= 1; ++managed) {
                    const int observed = cpl_auto_select(iphone, hung, rtl, managed);
                    const int expected = iphone || hung ? CPL_AUTO_USB :
                                         rtl && !managed ? CPL_AUTO_WIFI : CPL_AUTO_NONE;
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
    puts("CarPlay auto transport policy: PASS (16 presence combinations)");
    return 0;
}
