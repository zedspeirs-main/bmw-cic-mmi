#include "bt_pairing.h"
#include "bt/bt_rtl_fw.h"
#include "bt/bt_l2cap.h"
#include "bt/bt_sdp.h"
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
/* Restore the service-discovery phase of the field-proven AA enrollment.
 * Only public AA SDP records; no RFCOMM projection, key disclosure or CarPlay.
 * ACL data is scoped to the sole accepted pairing candidate. */
static const struct bt_sdp_service aa_service={
    {0x4d,0xe1,0x7a,0x00,0x52,0xcb,0x11,0xe6,0xbd,0xf4,0x08,0x00,0x20,0x0c,0x9a,0x66},5
};
struct pair_sdp {
    struct bt_hci_usb *usb;
    struct bt_pairing *pair;
    struct bt_l2cap *l2;
    uint8_t rx[2048];
    size_t used,need;
};
static unsigned le16(const uint8_t *p){return p[0]|((unsigned)p[1]<<8);}
static int tx(void *u,const uint8_t *p,size_t n)
{
    struct pair_sdp *a=u;size_t off=0;
    if(!a->pair->connected)return -1;
    while(off<n){
        uint8_t b[676];size_t k=n-off;
        unsigned h=(a->pair->handle&0xfff)|((off?1u:2u)<<12);
        if(k>672)k=672;
        b[0]=(uint8_t)h;b[1]=(uint8_t)(h>>8);
        b[2]=(uint8_t)k;b[3]=(uint8_t)(k>>8);
        memcpy(b+4,p+off,k);
        if(a->usb->send_acl(a->usb,b,k+4))return -1;
        off+=k;
    }
    return 0;
}
static void opened(void *u,uint16_t cid,uint16_t psm,int initiator)
{
    struct pair_sdp *a=u;(void)initiator;
    if(psm!=BT_L2CAP_PSM_SDP)bt_l2cap_disconnect(a->l2,cid);
}
static void data(void *u,uint16_t cid,uint16_t psm,const uint8_t *p,size_t n)
{
    struct pair_sdp *a=u;uint8_t rsp[640];size_t k;
    if(psm!=BT_L2CAP_PSM_SDP)return;
    k=bt_sdp_server_handle_service(&aa_service,p,n,rsp,sizeof(rsp));
    if(k)(void)bt_l2cap_send(a->l2,cid,rsp,k);
}
static void acl_input(struct pair_sdp *a,const uint8_t *p,size_t n)
{
    unsigned h,d,pb;
    if(n<4||!a->pair->connected)return;
    h=le16(p);d=le16(p+2);pb=(h>>12)&3;
    if((h&0xfff)!=a->pair->handle||(h&0xc000)||d+4u!=n)return;
    p+=4;
    if(pb==0||pb==2){
        a->used=a->need=0;
        if(d<4)return;
        a->need=le16(p)+4u;
        if(a->need>sizeof(a->rx)||d>a->need){a->need=0;return;}
    }else if(pb!=1||!a->need)return;
    if(d>a->need-a->used){a->used=a->need=0;return;}
    memcpy(a->rx+a->used,p,d);a->used+=d;
    if(a->used==a->need){
        bt_l2cap_input(a->l2,a->rx,a->need);
        a->used=a->need=0;
    }
}
int bt_pair_run_named(struct bt_hci_usb *usb,const char *name,const char *fw,
    unsigned window,int (*decide)(void *,const struct bt_pair_challenge *),
    int (*cancel)(void *),void *u,struct bt_pair_bond *out,char display[BT_PAIR_NAME_SIZE])
{
    struct bt_pairing s;
    struct pair_sdp a;
    struct bt_l2cap_ops ops;
    uint8_t acl[2052];
    int64_t ready_at=-1;
    uint8_t e[257],local[248]={0},mask[8]={0xff,0xff,0xfb,0xff,0x07,0xf8,0xbf,0x1d};
    uint8_t on=1,scan=3,off=0;int64_t now;
    int rc=-1,started=0,controller=0,name_requested=0;size_t n;
    memset(&s,0,sizeof(s));memset(&a,0,sizeof(a));memset(&ops,0,sizeof(ops));
    if(out)bt_pair_clear(out,sizeof(*out));
    if(display)display[0]=0;
    if(!usb||!usb->send_cmd||!usb->recv_evt||!usb->send_acl||!usb->recv_acl||!name||!out||!decide||!cancel||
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
    a.usb=usb;a.pair=&s;ops.user=&a;ops.acl_tx=tx;ops.on_open=opened;ops.on_data=data;
    a.l2=bt_l2cap_create(&ops);if(!a.l2)goto done;
    started=1;if(send_cmd(usb,0x0c1a,&scan,1))goto done;
    while(!cancel(u)){
        struct bt_pair_challenge c;
        int nread;now=clock_ms();if(now<0)break;
        bt_pair_tick(&s,(uint32_t)now);
        if(s.phase==BT_PAIR_FAILED)break;
        if(s.phase==BT_PAIR_READY){
            if(ready_at<0){
                ready_at=now;
                /* Once all SSP, key, authentication and encryption checks
                 * succeed, a later SDP read/ACL close must not discard the
                 * authenticated key. Explicit cancellation still wins. */
                rc=bt_pair_get_bond(&s,out);
                if(rc)break;
            }
            /* Best effort only, after authentication. No extra wait beyond
             * the existing SDP window, and never fail enrollment for a name. */
            if(display&&s.connected&&!name_requested){
                uint8_t req[10]={0};
                memcpy(req,s.peer_le,6);req[6]=1;
                name_requested=send_cmd(usb,0x0419,req,sizeof req)==0?1:-1;
            }
            /* Give the phone time to open SDP and finish service discovery.
             * The absolute enrollment window still bounds authentication.
             * No second candidate is accepted in READY. */
            if(!s.connected||now-ready_at>=5000)break;
        }
        if(bt_pair_get_challenge(&s,&c)){
            int decision=decide(u,&c);
            if(decision){
                now=clock_ms();if(now<0||cancel(u)||bt_pair_decide(&s,&c,decision>0,(uint32_t)now))break;
            }
        }
        if(s.connected){
            nread=usb->recv_acl(usb,acl,sizeof(acl),25);
            if(nread<0||cancel(u))break;
            if(nread>0)acl_input(&a,acl,(size_t)nread);
        }
        nread=usb->recv_evt(usb,e,sizeof(e),50);
        now=clock_ms();
        if(nread<0||now<0||cancel(u))break;
        if(nread>0){
            if(display&&name_requested==1&&s.phase==BT_PAIR_READY&&
                nread==257&&e[0]==0x07&&e[1]==255&&e[2]==0&&
                !memcmp(e+3,s.peer_le,6)){
                unsigned i;
                /* Conservative printable ASCII, no injected controls.
                 * Unknown/unsupported names remain an explicit fallback. */
                for(i=0;i<BT_PAIR_NAME_SIZE-1&&e[9+i];i++){
                    if(e[9+i]<32||e[9+i]>126){i=0;break;}
                    display[i]=(char)e[9+i];
                }
                display[i]=0;name_requested=2;
            }
            /* The pairing state machine deliberately ignores READY events.
             * Accept disconnect only for the already authenticated handle. */
            if(s.phase==BT_PAIR_READY&&nread==6&&e[0]==5&&e[1]==4&&e[2]==0&&
                (le16(e+3)&0xfff)==s.handle)s.connected=0;
            else bt_pair_event(&s,e,(size_t)nread,(uint32_t)now);
        }
        bt_pair_clear(e,sizeof(e));
    }
done:
    if(cancel(u))rc=-1;
    if(a.l2)bt_l2cap_destroy(a.l2);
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
                if(nread==6&&e[0]==5&&e[1]==4&&e[2]==0&&
                    ((e[3]|((unsigned)e[4]<<8))&0xfff)==s.handle)break;
            }
        }
        (void)send_cmd(usb,0x0c1a,&off,1);
        (void)send_cmd(usb,0x0c03,NULL,0);
    }
    bt_pair_clear(&s,sizeof(s));bt_pair_clear(e,sizeof(e));
    if(rc){bt_pair_clear(out,sizeof(*out));if(display)display[0]=0;}
    return rc;
}

int bt_pair_run(struct bt_hci_usb *usb,const char *name,const char *fw,
    unsigned window,int (*decide)(void *,const struct bt_pair_challenge *),
    int (*cancel)(void *),void *u,struct bt_pair_bond *out)
{
    return bt_pair_run_named(usb,name,fw,window,decide,cancel,u,out,NULL);
}
