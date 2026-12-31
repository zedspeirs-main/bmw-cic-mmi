#ifndef CPL_PAGE_DEMAND_H
#define CPL_PAGE_DEMAND_H
#include "../../../shared/projection_page_evidence.h"
/* HMI-only; focus and visibility are not toggles. A positive event can arrive
 * before the asynchronous hide command runs; use intent, not physical video. */
struct CplPageDemand {
    int hidden;
    void reset() { hidden=0; }
    int event(int value, bool visibility, bool session, bool armed,
              bool wanted, bool interrupted) {
        if (!session || !mmi_page_value(value)) return 0;
        if (visibility) hidden=!value;
        if (!armed) return 0;
        if (!value) return wanted ? -1 : 0;
        return interrupted && !wanted && mmi_page_focus_return(value,hidden) ? 1 : 0;
    }
    bool key(const unsigned* v, unsigned valid, bool session, bool interrupted, bool wanted) const {
        return session && interrupted && !wanted && !hidden && mmi_page_key_press(v,valid);
    }
};
/* Poll-thread-only display demand. Only accepted executor requests advance
 * the latch. A pending stop or unavailable executor can be reconsidered. */
struct CplDisplayDemand {
    int requested, hidden, awaiting_show;
    void reset() { requested=hidden=awaiting_show=0; }
    void confirm_show() { awaiting_show=0; }
    bool closed(bool want) {
        if (requested && (!want || hidden || awaiting_show)) { reset(); return true; }
        return false;
    }
    int command(bool want, bool ready, bool keep_audio) const {
        if (want && !requested && ready) return 1;
        if (want && requested && hidden) return 6;
        if (!want && requested && !hidden) return keep_audio?5:4;
        return 0;
    }
    void accepted(int cmd) {
        if (cmd==1) { requested=1; hidden=awaiting_show=0; }
        else if (cmd==4) reset();
        else if (cmd==5) { hidden=1; awaiting_show=0; }
        else if (cmd==6) { hidden=0; awaiting_show=1; }
    }
};
#endif
