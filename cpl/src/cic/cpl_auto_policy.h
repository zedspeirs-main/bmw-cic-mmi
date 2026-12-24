#ifndef CPL_AUTO_POLICY_H
#define CPL_AUTO_POLICY_H
/* Transport intent for the CarPlay auto-open path. Manual Connect retains
 * legacy selection. Presence of an RTL dongle alone is never evidence of
 * an iPhone when the Android Auto radio installation also exists. */
enum cpl_auto_target {
    CPL_AUTO_NONE = 0,
    CPL_AUTO_USB = 1,
    CPL_AUTO_WIFI = 2
};
enum cpl_start_result {
    CPL_START_OK = 0,
    CPL_START_ALREADY = 1,
    CPL_START_RADIO_BUSY = 2,
    CPL_START_TARGET_GONE = 3
};
static inline int cpl_auto_select(int iphone, int wired_hung, int rtl,
                                  int aa_radio_managed)
{
    if (iphone || wired_hung) return CPL_AUTO_USB;
    if (rtl && !aa_radio_managed) return CPL_AUTO_WIFI;
    return CPL_AUTO_NONE;
}
static inline int cpl_auto_matches(int requested, int observed)
{
    return (requested == CPL_AUTO_USB || requested == CPL_AUTO_WIFI) &&
           requested == observed;
}
#endif
