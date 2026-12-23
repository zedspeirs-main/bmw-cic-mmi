#ifndef AA_USB_RX_H
#define AA_USB_RX_H
/* USB transfer completion may be larger than AA's available frame buffer.
 * Retain bytes only within the current URB/session. No QNX ABI dependency. */
#include <string.h>
struct aa_usb_rx { unsigned off, len; };

static inline void aa_usb_rx_reset(struct aa_usb_rx *r)
{ r->off=0; r->len=0; }

static inline int aa_usb_rx_take(struct aa_usb_rx *r,const unsigned char *src,
                                 unsigned cap,unsigned char *dst,int n)
{
    unsigned k;
    if(!r||!src||!dst||n<=0)return -1;
    if(r->off>cap||r->len>cap-r->off){aa_usb_rx_reset(r);return -1;}
    k=r->len<(unsigned)n?r->len:(unsigned)n;
    if(k)memcpy(dst,src+r->off,k);
    r->off+=k;r->len-=k;
    if(!r->len)aa_usb_rx_reset(r);
    return (int)k;
}
static inline int aa_usb_rx_complete(struct aa_usb_rx *r,const unsigned char *src,
                                     unsigned cap,unsigned got,unsigned char *dst,int n)
{
    if(!r||!src||!dst||n<=0||r->len||got>cap)return -1;
    r->off=0;r->len=got;
    return aa_usb_rx_take(r,src,cap,dst,n);
}
#endif
