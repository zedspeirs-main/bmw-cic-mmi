#ifndef CPL_AUTO_POLICY_H
#define CPL_AUTO_POLICY_H
/* Transport intent for the CarPlay auto-open path. Manual Connect retains
 * legacy selection. Presence of an RTL dongle is not phone detection:
 * on a shared installation, wireless auto-open needs explicit preference
 * and prior CarPlay enrollment. */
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
enum cpl_wireless_priority {
    CPL_WIRELESS_STANDALONE = 0,
    CPL_WIRELESS_AA = 1,
    CPL_WIRELESS_CARPLAY = 2
};
static inline int cpl_auto_select(int iphone, int wired_hung, int rtl,
                                  int wireless_priority)
{
    if (iphone || wired_hung) return CPL_AUTO_USB;
    if (rtl && (wireless_priority == CPL_WIRELESS_STANDALONE ||
                wireless_priority == CPL_WIRELESS_CARPLAY)) return CPL_AUTO_WIFI;
    return CPL_AUTO_NONE;
}
static inline int cpl_auto_matches(int requested, int observed)
{
    return (requested == CPL_AUTO_USB || requested == CPL_AUTO_WIFI) &&
           requested == observed;
}
/* Wireless adapter presence is not a confirmed projection. For automatic
 * Wi-Fi starts keep the HMI media path idle until the receiver has video.
 * Manual and USB starts preserve the existing parallel initialization. */
static inline int cpl_auto_media_ready(int automatic_wireless, int video_ready)
{
    return !automatic_wireless || video_ready;
}
/* Do not revoke an established/negotiating session in response to a
 * preference change. Only give up an idle automatic wireless listener. */
static inline int cpl_auto_idle_revoke(int target, int phone_seen, int preference)
{
    return target == CPL_AUTO_WIFI && !phone_seen &&
           preference != CPL_WIRELESS_STANDALONE &&
           preference != CPL_WIRELESS_CARPLAY;
}
#endif
