#include "aa_usb_rx.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    struct aa_usb_rx rx={0,0};
    unsigned char src[16],dst[16];unsigned i;
    for(i=0;i<sizeof src;i++)src[i]=(unsigned char)(i+1);
    memset(dst,0,sizeof dst);
    assert(aa_usb_rx_complete(&rx,src,sizeof src,16,dst,3)==3);
    assert(rx.off==3&&rx.len==13&&!memcmp(src,dst,3));
    assert(aa_usb_rx_complete(&rx,src,sizeof src,1,dst,1)<0);
    assert(aa_usb_rx_take(&rx,src,sizeof src,dst+3,4)==4);
    assert(aa_usb_rx_take(&rx,src,sizeof src,dst+7,9)==9);
    assert(!rx.off&&!rx.len&&!memcmp(src,dst,sizeof src));
    assert(aa_usb_rx_complete(&rx,src,sizeof src,17,dst,16)<0);
    assert(aa_usb_rx_complete(&rx,src,sizeof src,16,dst,1)==1);
    aa_usb_rx_reset(&rx); /* disconnect before draining old URB */
    memset(src,0x55,sizeof src);
    assert(aa_usb_rx_take(&rx,src,sizeof src,dst,16)==0);
    assert(aa_usb_rx_complete(&rx,src,sizeof src,16,dst,16)==16);
    assert(!memcmp(src,dst,sizeof src));
    assert(aa_usb_rx_complete(&rx,src,sizeof src,0,dst,16)==0);
    assert(aa_usb_rx_take(&rx,src,sizeof src,dst,-1)<0);
    rx.off=17;rx.len=1;assert(aa_usb_rx_take(&rx,src,sizeof src,dst,1)<0);
    assert(!rx.off&&!rx.len);
    puts("USB RX: partial completion, bounds and disconnect/reconnect reset passed");
    return 0;
}
