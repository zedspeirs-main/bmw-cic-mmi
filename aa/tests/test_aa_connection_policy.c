#include "../src/libcicaa/aa_connection_policy.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
int main(void)
{
    struct aa_connection_switch s={0,0};
    assert(aa_connection_select(AA_MODE_AUTO,0)==AA_PATH_USB);
    assert(aa_connection_select(AA_MODE_AUTO,AA_DEVICE_UNKNOWN)==AA_PATH_USB);
    assert(aa_connection_select(AA_MODE_AUTO,AA_DEVICE_RADIO)==AA_PATH_WIRELESS);
    assert(aa_connection_select(AA_MODE_AUTO,AA_DEVICE_RADIO|AA_DEVICE_PHONE)==AA_PATH_USB);
    assert(aa_connection_select(AA_MODE_WIRELESS,AA_DEVICE_PHONE)==AA_PATH_WAIT);
    assert(aa_connection_select(AA_MODE_WIRELESS,AA_DEVICE_RADIO|AA_DEVICE_PHONE)==AA_PATH_WIRELESS);
    assert(aa_connection_select(AA_MODE_USB,AA_DEVICE_RADIO)==AA_PATH_USB);
    assert(aa_connection_select(4,AA_DEVICE_RADIO)==AA_PATH_WAIT);
    assert(aa_is_radio(0xbda,0xc820)&&aa_is_radio(0x2357,0x13c)&&aa_is_radio(0xbda,0x1a2b));
    assert(!aa_phone_hint(0xbda,0xc820,0xff,0)&&!aa_phone_hint(0x2357,0x13c,6,0));
    assert(aa_phone_hint(0x18d1,0x2d00,0xff,0)&&aa_phone_hint(0x04e8,1,0,0));
    assert(!aa_phone_hint(0x05ac,1,6,0)&&!aa_phone_hint(0x1234,1,0xff,0));
    assert(!aa_phone_hint(0x18d1,0x2d00,0xff,1));
    assert(!aa_connection_usb_due(&s,AA_MODE_AUTO,AA_DEVICE_PHONE,100));
    assert(!aa_connection_usb_due(&s,AA_MODE_AUTO,AA_DEVICE_PHONE,599));
    assert(!aa_connection_usb_due(&s,AA_MODE_AUTO,AA_DEVICE_UNKNOWN,600));
    assert(!aa_connection_usb_due(&s,AA_MODE_AUTO,AA_DEVICE_PHONE,700));
    assert(aa_connection_usb_due(&s,AA_MODE_AUTO,AA_DEVICE_PHONE,1200));
    assert(!aa_connection_usb_due(&s,AA_MODE_WIRELESS,AA_DEVICE_PHONE,2000));
    assert(!aa_connection_usb_due(&s,AA_MODE_AUTO,AA_DEVICE_PHONE,ULONG_MAX-249));
    assert(aa_connection_usb_due(&s,AA_MODE_AUTO,AA_DEVICE_PHONE,250));
    /* Transport hints use the same exact iPhone IDs on AA and CP. */
    assert(aa_usb_inventory_flag(0x05ac,0x12a8,6,0)==AA_DEVICE_IPHONE);
    assert(aa_usb_inventory_flag(0x05ac,0x12ac,255,1)==AA_DEVICE_IPHONE);
    assert(!aa_usb_inventory_flag(0x05ac,0x1234,6,0));
    assert(!mmi_usb_known_iphone(0x1234,0x12a8));
    assert(aa_usb_inventory_flag(0x18d1,0x2d01,0xff,0)==AA_DEVICE_PHONE);
    assert(aa_usb_inventory_flag(0x0bda,0xc820,0xff,0)==AA_DEVICE_RADIO);
    assert(aa_usb_inventory_flag(0x04e8,1,6,0)==AA_DEVICE_PHONE);
    assert(!aa_usb_inventory_flag(0x1234,1,8,0));
    for(int mode=0;mode<=2;++mode)
        for(int devices=-1;devices<=7;++devices)
            for(int background=0;background<=1;++background){
                int yield=background && (mode==AA_MODE_AUTO || mode==AA_MODE_USB) && devices>=0 &&
                    (devices&AA_DEVICE_IPHONE) && !(devices&AA_DEVICE_PHONE);
                assert(aa_other_phone(mode,devices,background)==yield);
                assert(aa_connection_select_intent(mode,devices,background)==
                    (yield?AA_PATH_WAIT:aa_connection_select(mode,devices)));
            }
    /* Wired background discovery must not monopolize an iPhone simply
     * because the AA pairing store is empty or USB-only was configured. */
    assert(aa_connection_select_intent(AA_MODE_USB,AA_DEVICE_IPHONE,1)==AA_PATH_WAIT);
    assert(aa_connection_select_intent(AA_MODE_USB,AA_DEVICE_IPHONE,0)==AA_PATH_USB);
    assert(aa_connection_select_intent(AA_MODE_USB,AA_DEVICE_IPHONE|AA_DEVICE_PHONE,1)==AA_PATH_USB);
    assert(aa_connection_select_intent(AA_MODE_USB,AA_DEVICE_UNKNOWN,1)==AA_PATH_USB);
    assert(aa_connection_select_intent(AA_MODE_USB,AA_DEVICE_RADIO,1)==AA_PATH_USB);
    struct aa_connection_switch o={0,0};
    int iphone=AA_DEVICE_IPHONE|AA_DEVICE_RADIO;
    assert(!aa_other_usb_due(&o,AA_MODE_AUTO,iphone,1,1,100));
    assert(!aa_other_usb_due(&o,AA_MODE_AUTO,iphone,1,1,599));
    assert(aa_other_usb_due(&o,AA_MODE_AUTO,iphone,1,1,600));
    assert(!aa_other_usb_due(&o,AA_MODE_AUTO,iphone,1,0,1000)); // established: no preempt
    assert(!aa_other_usb_due(&o,AA_MODE_AUTO,iphone,0,1,2000)); // manual
    assert(!aa_other_usb_due(&o,AA_MODE_AUTO,iphone,1,1,2100));
    assert(!aa_other_usb_due(&o,AA_MODE_AUTO,AA_DEVICE_UNKNOWN,1,1,2600));
    assert(!aa_other_usb_due(&o,AA_MODE_AUTO,iphone,1,1,ULONG_MAX-249));
    assert(aa_other_usb_due(&o,AA_MODE_AUTO,iphone,1,1,250));
    struct aa_other_hold hold={ULONG_MAX-999,AA_HOLD_WIRED};
    assert(aa_other_hold_wait(&hold,8999,0,35000UL));
    assert(!aa_other_hold_wait(&hold,9000,0,35000UL));
    hold.active=0;assert(!aa_other_hold_wait(&hold,1,1,35000UL));
    aa_other_hold_begin(&hold,1000,AA_HOLD_CP_WINDOW);
    assert(aa_other_hold_wait(&hold,11000,1,35000UL)); /* old 10 s gap was too short */
    assert(aa_other_hold_wait(&hold,35999,1,35000UL));
    assert(!aa_other_hold_wait(&hold,36000,1,35000UL)); /* absent CP must not block forever */
    assert(!aa_other_hold_wait(&hold,2000,0,35000UL)); /* CP closed its window */
    aa_other_hold_begin(&hold,ULONG_MAX-999,AA_HOLD_CP_WINDOW);
    assert(aa_other_hold_wait(&hold,33999,1,35000UL));
    assert(!aa_other_hold_wait(&hold,34000,1,35000UL));
    puts("AA transport selection, known USB identifiers, deferred background handoff and bounded retry: PASS");
    return 0;
}

