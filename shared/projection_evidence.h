#ifndef MMI_PROJECTION_EVIDENCE_H
#define MMI_PROJECTION_EVIDENCE_H
/* Versioned 32-bit value returned by each backend's optional dlsym API.
 * No pointer, allocation, or dependency on a QNX-specific IPC ABI.
 * A snapshot describes a session, NOT ownership, focus or visible pixels. */
enum mmi_platform { MMI_NONE=0, MMI_AA=1, MMI_CP=2, MMI_CONFLICT=3 };
enum mmi_transport { MMI_UNKNOWN=0, MMI_USB=1, MMI_WIFI=2 };
enum mmi_phase {
    MMI_IDLE=0, MMI_WAITING=1, MMI_LINK=2, MMI_PROTOCOL=3,
    MMI_SESSION=4, MMI_SCREEN_READY=5, MMI_VIDEO=6, MMI_CLOSING=7
};
#define MMI_EVIDENCE_VERSION 1u
#define MMI_EVIDENCE(platform,transport,phase) \
    ((MMI_EVIDENCE_VERSION<<24)|((unsigned)(platform)<<16)| \
     ((unsigned)(transport)<<8)|(unsigned)(phase))
#define MMI_PLATFORM(v) (((v)>>16)&255u)
#define MMI_TRANSPORT(v) (((v)>>8)&255u)
#define MMI_PHASE(v) ((v)&255u)
static inline int mmi_evidence_valid(unsigned v, unsigned platform)
{
    return (v>>24)==MMI_EVIDENCE_VERSION &&
           (platform==MMI_AA || platform==MMI_CP) &&
           MMI_PLATFORM(v)==platform && MMI_TRANSPORT(v)<=MMI_WIFI &&
           MMI_PHASE(v)<=MMI_CLOSING &&
           (MMI_PHASE(v)!=MMI_IDLE || MMI_TRANSPORT(v)==MMI_UNKNOWN);
}
static inline int mmi_evidence_confirmed(unsigned v, unsigned platform)
{
    return mmi_evidence_valid(v,platform) &&
           MMI_PHASE(v)>=MMI_PROTOCOL && MMI_PHASE(v)<=MMI_VIDEO;
}
/* Unknown/legacy APIs, link activity, timeouts and adapter presence are
 * not platform evidence. A conflict is never silently resolved by guessing. */
static inline int mmi_projection_select(unsigned aa, unsigned cp)
{
    int a=mmi_evidence_confirmed(aa,MMI_AA);
    int c=mmi_evidence_confirmed(cp,MMI_CP);
    return a ? (c ? MMI_CONFLICT : MMI_AA) : (c ? MMI_CP : MMI_NONE);
}
static inline int mmi_aa_phase(int stage)
{
    if(stage>=7) return MMI_VIDEO;
    if(stage>=6) return MMI_SCREEN_READY;
    if(stage>=4) return MMI_SESSION;
    if(stage>=1) return MMI_PROTOCOL;
    return MMI_LINK;
}
#endif
