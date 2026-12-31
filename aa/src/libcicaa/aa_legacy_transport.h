#ifndef AA_LEGACY_TRANSPORT_H
#define AA_LEGACY_TRANSPORT_H
#include "../../../shared/projection_evidence.h"
/* launch214 compatibility. Only a confirmed AA session may report connected.
 * Closing, idle, invalid versions and unknown connected transports do not. */
static inline int aa_legacy_transport_state(unsigned ev)
{
    unsigned t, p;
    if (!mmi_evidence_valid(ev, MMI_AA)) return 0;
    t = MMI_TRANSPORT(ev); p = MMI_PHASE(ev);
    if (p == MMI_IDLE || p == MMI_CLOSING) return 0;
    if (p >= MMI_SESSION)
        return t == MMI_USB ? 3 : t == MMI_WIFI ? 4 : 0;
    return t == MMI_USB ? 1 : t == MMI_WIFI ? 2 : 5;
}
#endif
