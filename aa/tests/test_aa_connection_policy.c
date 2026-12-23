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
    puts("AA automatic selection policy passed");
    return 0;
}
