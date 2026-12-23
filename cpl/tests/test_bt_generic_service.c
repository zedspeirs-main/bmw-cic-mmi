#include "bt_sdp.h"
#include "bt_rfcomm.h"
#include "cp_log.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const struct bt_sdp_service svc = {
    {0x4d,0xe1,0x7a,0x00,0x52,0xcb,0x11,0xe6,0xbd,0xf4,0x08,0x00,0x20,0x0c,0x9a,0x66}, 7
};
static void test_sdp(void)
{
    uint8_t q[64], r[128], eir[18];
    size_t n = bt_sdp_client_build_iap2_req(0x1234,q,sizeof q);
    assert(n == 32);
    memcpy(q+8, svc.uuid, 16);
    size_t m = bt_sdp_server_handle_service(&svc,q,n,r,sizeof r);
    assert(m > 10 && r[0] == 7 && r[1] == 0x12 && r[2] == 0x34);
    assert(bt_sdp_client_parse_rfcomm_ch(r,m) == 7);
    assert(bt_sdp_client_parse_rfcomm_ch(r,bt_sdp_server_handle(q,n,r,sizeof r)) == -1);
    memcpy(q+8,BT_UUID_IAP2_ACCESSORY,16);
    assert(bt_sdp_client_parse_rfcomm_ch(r,bt_sdp_server_handle(q,n,r,sizeof r)) == 19);
    assert(bt_sdp_client_parse_rfcomm_ch(r,bt_sdp_server_handle_service(&svc,q,n,r,sizeof r)) == -1);
    memcpy(q+8,svc.uuid,16);
    /* Narrow response budget exercises continuation. */
    q[24]=0; q[25]=7;
    m=bt_sdp_server_handle_service(&svc,q,n,r,sizeof r);
    assert(m==17 && r[14]==2 && r[16]==7);
    q[31]=2; q[32]=r[15]; q[33]=r[16]; q[4]+=2;
    assert(bt_sdp_server_handle_service(&svc,q,34,r,sizeof r)>0 && r[0]==7);
    q[33]=255;
    assert(bt_sdp_server_handle_service(&svc,q,34,r,sizeof r)==7 && r[0]==1);
    assert(bt_sdp_service_eir(&svc,eir,sizeof eir)==18 && eir[0]==17 && eir[1]==7);
    for(unsigned i=0;i<16;i++) assert(eir[2+i]==svc.uuid[15-i]);
    struct bt_sdp_service invalid=svc; invalid.channel=31;
    assert(!bt_sdp_service_valid(&invalid) && !bt_sdp_service_eir(&invalid,eir,sizeof eir));
}

struct trace { unsigned count, ready; uint8_t last[680]; struct cp_stream *stream; };
static int tx(void *v,const uint8_t *p,size_t n)
{
    struct trace *t=v; assert(n<=sizeof t->last); memcpy(t->last,p,n); ++t->count; return 0;
}
static void ready(void *v,struct cp_stream *s) {struct trace *t=v; ++t->ready; t->stream=s;}
static void frame(struct bt_rfcomm *rf,unsigned dlci,unsigned ctrl,const uint8_t *data,unsigned len)
{
    uint8_t p[128]; assert(len<120);
    p[0]=(uint8_t)((dlci<<2)|3); p[1]=(uint8_t)ctrl; p[2]=(uint8_t)((len<<1)|1);
    if(len) memcpy(p+3,data,len);
    p[3+len]=bt_rfcomm_fcs(p,(ctrl&~0x10u)==0xef?2:3);
    bt_rfcomm_input(rf,p,4+len);
}
static void test_rfcomm(void)
{
    struct trace t={0};
    struct bt_rfcomm_ops ops={tx,ready,NULL,&t};
    struct bt_rfcomm *rf=bt_rfcomm_create_responder(7,&ops);
    assert(rf && !bt_rfcomm_create_responder(0,&ops));
    /* Before multiplexer and after multiplexer, wrong DLCIs never become ready. */
    frame(rf,14,0x3f,NULL,0); assert(t.last[1]==0x1f && !t.ready);
    frame(rf,0,0x3f,NULL,0); assert(t.last[1]==0x73);
    frame(rf,38,0x3f,NULL,0); assert(t.last[1]==0x1f);
    frame(rf,15,0x3f,NULL,0); assert(t.last[1]==0x1f);
    uint8_t pn[]={0x83,0x11,38,0xf0,0,0,0x80,0,0,7};
    unsigned before=t.count;
    frame(rf,0,0xef,pn,sizeof pn); assert(t.count==before && !t.ready);
    frame(rf,14,0x3f,NULL,0); assert(!t.ready);
    const uint8_t wrong_msc[]={0xe3,5,(38<<2)|3,0x8d};
    frame(rf,0,0xef,wrong_msc,sizeof wrong_msc); assert(!t.ready);
    const uint8_t msc[]={0xe3,5,(14<<2)|3,0x8d};
    frame(rf,0,0xef,msc,sizeof msc); assert(t.ready==1 && t.stream);
    const uint8_t msg[]={1,2,3}; uint8_t buf[8];
    frame(rf,38,0xef,msg,sizeof msg); assert(t.stream->read(t.stream,buf,sizeof buf,0)==0);
    frame(rf,14,0xef,msg,sizeof msg); assert(t.stream->read(t.stream,buf,sizeof buf,0)==3);
    assert(!memcmp(msg,buf,3));
    bt_rfcomm_link_down(rf);
    assert(t.stream->read(t.stream,buf,sizeof buf,0)==-1);
    bt_rfcomm_destroy(rf);
}
int main(void)
{
    cp_log_threshold=CP_LOG_OFF;
    test_sdp(); test_rfcomm();
    puts("generic SDP/EIR and strict RFCOMM tests passed");
    return 0;
}
