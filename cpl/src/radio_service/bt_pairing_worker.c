#include "bt_pairing.h"
#include "bt/bt_rtl_fw.h"
#include <string.h>
#include <time.h>
static int64_t clock_ms(void)
{
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static int send_cmd(void *u,uint16_t op,const uint8_t *p,unsigned n)
{
    struct bt_hci_usb *usb=u;uint8_t b[258];
    if(n>255)return -1;
    b[0]=(uint8_t)op;b[1]=(uint8_t)(op>>8);b[2]=(uint8_t)n;
    if(n)memcpy(b+3,p,n);
    return usb->send_cmd(usb,b,n+3);
}
/* Synchronous initialization only, before discoverability is enabled. */
static int init_cmd(struct bt_hci_usb *usb,uint16_t op,const uint8_t *p,unsigned n,
                    int (*cancel)(void *),void *u)
{
    uint8_t e[257];int64_t start=clock_ms();
    if(start<0||cancel(u)||send_cmd(usb,op,p,n))return -1;
    while(!cancel(u)){
        int64_t now=clock_ms();int rc;
        if(now<0||now-start>=2000)return -1;
        rc=usb->recv_evt(usb,e,sizeof(e),100);
        if(rc<0)return -1;
        if(rc<6||e[1]+2u!=(unsigned)rc)continue;
        if(e[0]==0x0e&&e[3]==(uint8_t)op&&e[4]==(uint8_t)(op>>8))return e[5]?-1:0;
        if(e[0]==0x0f&&e[4]==(uint8_t)op&&e[5]==(uint8_t)(op>>8)&&e[2])return -1;
    }
    return -1;
}
int bt_pair_run(struct bt_hci_usb *usb,const char *name,const char *fw,
    unsigned window,int (*decide)(void *,const struct bt_pair_challenge *),
    int (*cancel)(void *),void *u,struct bt_pair_bond *out)
{
    struct bt_pairing s;
    uint8_t e[257],local[248]={0},mask[8]={0xff,0xff,0xfb,0xff,0x07,0xf8,0xbf,0x1d};
    uint8_t on=1,scan=3,off=0;int64_t now;
    int rc=-1,started=0,controller=0;size_t n;
    memset(&s,0,sizeof(s));
    if(out)bt_pair_clear(out,sizeof(*out));
    if(!usb||!usb->send_cmd||!usb->recv_evt||!name||!out||!decide||!cancel||
       window<1000||window>120000)return -1;
    n=strlen(name);if(!n||n>31)return -1;
    memcpy(local,name,n);
    if(cancel(u))return -1;
    if(fw&&fw[0]&&bt_rtl_usb_load_dir(usb,fw))return -1;
    controller=1;
    if(init_cmd(usb,0x0c03,NULL,0,cancel,u)||
       init_cmd(usb,0x0c1a,&off,1,cancel,u)||
       init_cmd(usb,0x0c01,mask,8,cancel,u)||
       init_cmd(usb,0x0c13,local,sizeof(local),cancel,u)||
       init_cmd(usb,0x0c56,&on,1,cancel,u))goto done;
    /* Scan enable is sent asynchronously so a candidate arriving immediately
     * is handled by the actual state machine, not lost in init response wait. */
    now=clock_ms();if(now<0||bt_pair_begin(&s,send_cmd,usb,(uint32_t)now,window))goto done;
    started=1;if(send_cmd(usb,0x0c1a,&scan,1))goto done;
    while(!cancel(u)){
        struct bt_pair_challenge c;
        int nread;now=clock_ms();if(now<0)break;
        bt_pair_tick(&s,(uint32_t)now);
        if(s.phase==BT_PAIR_FAILED)break;
        if(s.phase==BT_PAIR_READY){rc=bt_pair_get_bond(&s,out);break;}
        if(bt_pair_get_challenge(&s,&c)){
            int decision=decide(u,&c);
            if(decision){
                now=clock_ms();if(now<0||cancel(u)||bt_pair_decide(&s,&c,decision>0,(uint32_t)now))break;
            }
        }
        nread=usb->recv_evt(usb,e,sizeof(e),100);
        now=clock_ms();
        if(nread<0||now<0||cancel(u))break;
        if(nread>0)bt_pair_event(&s,e,(size_t)nread,(uint32_t)now);
        bt_pair_clear(e,sizeof(e));
    }
done:
    if(started&&rc)bt_pair_cancel(&s);
    if(controller){
        if(s.connected){
            int64_t start=clock_ms();
            if(rc==0){
                uint8_t disc[3]={(uint8_t)s.handle,(uint8_t)(s.handle>>8),0x13};
                (void)send_cmd(usb,0x0406,disc,3);
            }
            /* Give the phone a bounded opportunity to observe disconnect
             * before resetting the controller, as the normal stack does. */
            while(start>=0){
                int64_t t=clock_ms();int nread;
                if(t<0||t-start>=1000)break;
                nread=usb->recv_evt(usb,e,sizeof(e),100);
                if(nread<0)break;
                if(nread==6&&e[0]==5&&e[1]==4&&
                    ((e[3]|((unsigned)e[4]<<8))&0xfff)==s.handle)break;
            }
        }
        (void)send_cmd(usb,0x0c1a,&off,1);
        (void)send_cmd(usb,0x0c03,NULL,0);
    }
    bt_pair_clear(&s,sizeof(s));bt_pair_clear(e,sizeof(e));
    if(rc)bt_pair_clear(out,sizeof(*out));
    return rc;
}
