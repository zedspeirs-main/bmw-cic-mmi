#ifndef AA_CONNECTION_POLICY_H
#define AA_CONNECTION_POLICY_H
/* Transport selection and USB classification, shared by target and host tests.
 * No attach, AOA vendor request, native display operation or credentials here. */
#include "../../../shared/projection_usb_evidence.h"
enum aa_connection_mode { AA_MODE_AUTO=0, AA_MODE_USB=1, AA_MODE_WIRELESS=2 };
enum aa_connection_path { AA_PATH_WAIT=0, AA_PATH_USB=1, AA_PATH_WIRELESS=2 };
enum { AA_DEVICE_PHONE=1, AA_DEVICE_RADIO=2, AA_DEVICE_IPHONE=4, AA_DEVICE_UNKNOWN=-1 };
static inline int aa_is_radio(unsigned vid,unsigned pid)
{
    if(vid==0x2357 && pid==0x013c)return 1;
    if(vid!=0x0bda)return 0;
    switch(pid){
    case 0xc820:case 0xc821:case 0xc811:case 0xc82a:case 0xc82b:
    case 0xb820:case 0xb82b:case 0xc80c:case 0x1a2b:return 1;
    default:return 0;
    }
}
static inline int aa_phone_hint(unsigned vid,unsigned pid,unsigned cls,unsigned iface)
{
    if(iface!=0 || !vid || vid==0x05ac || vid==0x0bda || vid==0x2357)return 0;
    if(mmi_usb_aoa_accessory(vid,pid))return 1;
    if(cls==6)return 1; /* MTP/PTP: candidate only; AOA still must succeed */
    if(cls!=0xff&&cls!=0&&cls!=0xef)return 0;
    switch(vid){
    case 0x18d1:case 0x04e8:case 0x2717:case 0x22b8:case 0x2a70:
    case 0x12d1:case 0x0bb4:case 0x054c:case 0x1004:case 0x22d9:return 1;
    default:return 0;
    }
}
static inline int aa_usb_inventory_flag(unsigned vid,unsigned pid,unsigned cls,unsigned iface)
{
    if(mmi_usb_known_iphone(vid,pid))return AA_DEVICE_IPHONE;
    if(aa_is_radio(vid,pid))return AA_DEVICE_RADIO;
    return aa_phone_hint(vid,pid,cls,iface)?AA_DEVICE_PHONE:0;
}
/* Only a background, automatic request yields before Android negotiation.
 * If both an Android candidate and a known iPhone are present, retain
 * existing selection; the shared claim prevents simultaneous backends.
 * Unknown/overflow and mere Apple vendor are not positive evidence. */
static inline int aa_other_phone(int mode,int devices,int background)
{
    return background && (mode==AA_MODE_AUTO || mode==AA_MODE_USB) && devices>=0 &&
           (devices&AA_DEVICE_IPHONE) && !(devices&AA_DEVICE_PHONE);
}
static inline int aa_connection_select(int mode,int devices)
{
    if(mode==AA_MODE_USB)return AA_PATH_USB;
    if(mode==AA_MODE_WIRELESS)return devices>=0&&(devices&AA_DEVICE_RADIO)?AA_PATH_WIRELESS:AA_PATH_WAIT;
    if(mode!=AA_MODE_AUTO)return AA_PATH_WAIT;
    if(devices<0||(devices&AA_DEVICE_PHONE))return AA_PATH_USB;
    if(devices&AA_DEVICE_RADIO)return AA_PATH_WIRELESS;
    /* Preserve legacy USB discovery for unrecognised Android vendors when
       no supported radio is present. */
    return AA_PATH_USB;
}
static inline int aa_connection_select_intent(int mode,int devices,int background)
{
    return aa_other_phone(mode,devices,background)?AA_PATH_WAIT:aa_connection_select(mode,devices);
}
#define AA_OTHER_RETRY_MS 10000UL
enum aa_hold_kind { AA_HOLD_NONE=0, AA_HOLD_WIRED=1, AA_HOLD_CP_WINDOW=2 };
struct aa_other_hold { unsigned long since; int active; };
static inline void aa_other_hold_begin(struct aa_other_hold *h,unsigned long now,int kind)
{h->since=now;h->active=kind;}
static inline int aa_other_hold_wait(const struct aa_other_hold *h,unsigned long now,
                                     int cp_window_present,unsigned long cp_offer_ms)
{
    unsigned long elapsed=now-h->since;
    if(h->active==AA_HOLD_WIRED)return elapsed<AA_OTHER_RETRY_MS;
    if(h->active==AA_HOLD_CP_WINDOW)return cp_window_present&&elapsed<cp_offer_ms;
    return 0;
}
/* During a wireless session require a continuous 500 ms positive USB hint.
 * Unknown/absent resets the debounce. No selection is changed while a worker
 * is running; callers stop it and wait for both backend and HMI teardown. */
struct aa_connection_switch { unsigned long first; int seen; };
static inline int aa_connection_usb_due(struct aa_connection_switch *s,int mode,int devices,unsigned long now)
{
    if(mode!=AA_MODE_AUTO||devices<0||!(devices&AA_DEVICE_PHONE)){s->seen=0;return 0;}
    if(!s->seen){s->seen=1;s->first=now;return 0;}
    return (unsigned long)(now-s->first)>=500UL;
}
/* Only while a radio bootstrap is pending; an existing AA session keeps
 * its ownership. Match on two observations at least 500 ms apart. */
static inline int aa_other_usb_due(struct aa_connection_switch *s,int mode,int devices,
                                   int background,int pending,unsigned long now)
{
    if(!pending || !aa_other_phone(mode,devices,background)){s->seen=0;return 0;}
    if(!s->seen){s->seen=1;s->first=now;return 0;}
    return (unsigned long)(now-s->first)>=500UL;
}
#endif

