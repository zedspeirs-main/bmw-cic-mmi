#ifndef MMI_PROJECTION_STATUS_H
#define MMI_PROJECTION_STATUS_H
#include "projection_evidence.h"
/* Compact normal-mode status. Unknown/legacy/idle => caller keeps the
 * original result/error text. No assertion about visible video or audio. */
static inline const char *mmi_status_short(unsigned v, unsigned platform, int hu)
{
    if(!mmi_evidence_valid(v,platform)) return 0;
    switch(MMI_PHASE(v)){
    case MMI_IDLE: return 0;
    case MMI_CLOSING: return hu ? "Leválasztás..." : "Disconnecting...";
    case MMI_WAITING:
        if(MMI_TRANSPORT(v)==MMI_WIFI) return hu ? "Wi-Fi: várakozás..." : "Wi-Fi: waiting...";
        if(MMI_TRANSPORT(v)==MMI_USB) return hu ? "USB: várakozás..." : "USB: waiting...";
        return hu ? "Telefon keresése..." : "Waiting for phone...";
    case MMI_LINK:
    case MMI_PROTOCOL:
        return hu ? "Kapcsolódás..." : "Connecting...";
    case MMI_SESSION:
    case MMI_SCREEN_READY:
    case MMI_VIDEO:
        if(MMI_TRANSPORT(v)==MMI_WIFI) return hu ? "Kapcsolódva: Wi-Fi" : "Connected: Wi-Fi";
        if(MMI_TRANSPORT(v)==MMI_USB) return hu ? "Kapcsolódva: USB" : "Connected: USB";
        return hu ? "Kapcsolódva" : "Connected";
    default: return 0;
    }
}
#endif
