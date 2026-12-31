#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/bt/bt_sdp.h"

static const uint8_t other_uuid[16] = {0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff,1};
static void be16(uint8_t *o, unsigned x) { o[0]=(uint8_t)(x>>8);o[1]=(uint8_t)x; }
static size_t response(uint8_t *o, unsigned tid, const uint8_t *data, size_t n,
                       const uint8_t *token, size_t tn)
{
    o[0]=7; be16(o+1,tid);be16(o+3,(unsigned)(n+tn+3));be16(o+5,(unsigned)n);
    memcpy(o+7,data,n);o[7+n]=(uint8_t)tn;
    if(tn) memcpy(o+8+n,token,tn);
    return 8+n+tn;
}
static size_t start(struct bt_sdp_probe *p,const uint8_t uuid[16],uint8_t req[64],unsigned tid)
{
    size_t n;
    bt_sdp_probe_init(p,uuid);
    n=bt_sdp_probe_build(p,(uint16_t)tid,req,64);
    assert(n==35 && !memcmp(req+8,uuid,16) && req[34]==0);
    return n;
}
int main(void)
{
    struct bt_sdp_probe p;
    struct bt_sdp_service service;
    uint8_t req[64],rsp[672],full[672],buf[672],token[2]={1,2};
    size_t n,m,bytes;
    memcpy(service.uuid,BT_UUID_IAP2_IPHONE,16);
    service.channel=19;
    n=start(&p,BT_UUID_IAP2_IPHONE,req,0x1234);
    m=bt_sdp_server_handle_service(&service,req,n,full,sizeof(full));
    assert(m>8);
    assert(bt_sdp_probe_feed(&p,full,m)==19);
    assert(!bt_sdp_probe_build(&p,0x1235,req,sizeof(req)));

    /* Different UUID with an otherwise valid RFCOMM channel isn't the
     * requested platform. Server-produced empty records are NOT_FOUND. */
    n=start(&p,other_uuid,req,0x1234);
    m=bt_sdp_server_handle_service(&service,req,n,rsp,sizeof(rsp));
    assert(bt_sdp_probe_feed(&p,rsp,m)==BT_SDP_PROBE_NOT_FOUND);
    memcpy(service.uuid,other_uuid,16);
    n=start(&p,other_uuid,req,0x1234);
    m=bt_sdp_server_handle_service(&service,req,n,rsp,sizeof(rsp));
    assert(bt_sdp_probe_feed(&p,rsp,m)==19); /* generic, caller supplied UUID */
    start(&p,BT_UUID_IAP2_IPHONE,req,0x1234);
    assert(bt_sdp_probe_feed(&p,rsp,m)==BT_SDP_PROBE_NOT_FOUND);

    /* Valid reply from an older transaction leaves the current probe pending. */
    start(&p,BT_UUID_IAP2_IPHONE,req,0x1235);
    assert(bt_sdp_probe_feed(&p,full,((size_t)full[3]<<8)+full[4]+5)==BT_SDP_PROBE_STALE);
    assert(p.waiting && p.used==0);
    bytes=((size_t)full[5]<<8)+full[6];
    /* Split even within UUID: parse only after final continuation. */
    m=response(buf,0x1235,full+7,11,token,2);
    assert(bt_sdp_probe_feed(&p,buf,m)==BT_SDP_PROBE_MORE);
    assert(bt_sdp_probe_build(&p,0x1236,req,64)==37 && req[34]==2 && !memcmp(req+35,token,2));
    m=response(buf,0x1236,full+18,bytes-11,NULL,0);
    assert(bt_sdp_probe_feed(&p,buf,m)==19);

    /* Repeated continuation token cannot loop indefinitely. */
    start(&p,BT_UUID_IAP2_IPHONE,req,1);
    m=response(buf,1,full+7,1,token,2);
    assert(bt_sdp_probe_feed(&p,buf,m)==BT_SDP_PROBE_MORE);
    assert(bt_sdp_probe_build(&p,2,req,64));
    m=response(buf,2,full+8,1,token,2);
    assert(bt_sdp_probe_feed(&p,buf,m)==BT_SDP_PROBE_ERROR);
    /* A record containing only the RFCOMM attribute isn't proof of service. */
    start(&p,BT_UUID_IAP2_IPHONE,req,1);
    {const uint8_t proto_only[]={0x35,19,0x35,17,0x09,0,4,0x35,12,
     0x35,3,0x19,1,0,0x35,5,0x19,0,3,8,19};
     m=response(buf,1,proto_only,sizeof(proto_only),NULL,0);
     assert(bt_sdp_probe_feed(&p,buf,m)==BT_SDP_PROBE_NOT_FOUND);}
    /* Exact packet length and continuation bounds, no partial positives. */
    start(&p,BT_UUID_IAP2_IPHONE,req,1);
    m=response(buf,1,full+7,bytes,NULL,0);
    assert(bt_sdp_probe_feed(&p,buf,m-1)==BT_SDP_PROBE_ERROR);
    start(&p,BT_UUID_IAP2_IPHONE,req,1);
    m=response(buf,1,full+7,bytes,token,2);
    assert(bt_sdp_probe_feed(&p,buf,m)==BT_SDP_PROBE_MORE);
    assert(bt_sdp_probe_build(&p,2,req,64));
    m=response(buf,2,full+7,0,token,2);
    assert(bt_sdp_probe_feed(&p,buf,m)==BT_SDP_PROBE_ERROR);
    /* Size/round limit checks with well-formed response frames. */
    start(&p,BT_UUID_IAP2_IPHONE,req,1);
    memset(rsp,0,512);
    for(unsigned i=1;i<=2;++i) {
        token[0]=(uint8_t)i;
        m=response(buf,i,rsp,512,token,2);
        assert(bt_sdp_probe_feed(&p,buf,m)==BT_SDP_PROBE_MORE);
        assert(bt_sdp_probe_build(&p,(uint16_t)(i+1),req,64));
    }
    m=response(buf,3,rsp,1,NULL,0);
    assert(bt_sdp_probe_feed(&p,buf,m)==BT_SDP_PROBE_ERROR);
    start(&p,BT_UUID_IAP2_IPHONE,req,1);
    for(unsigned i=1;i<=4;++i) {
        token[0]=(uint8_t)i;
        m=response(buf,i,rsp,1,token,2);
        assert(bt_sdp_probe_feed(&p,buf,m)==(i==4?BT_SDP_PROBE_ERROR:BT_SDP_PROBE_MORE));
        if(i<4) assert(bt_sdp_probe_build(&p,(uint16_t)(i+1),req,64));
    }
    puts("SDP probe: PASS (exact UUID, transaction, continuation, limits, negative evidence)");
    return 0;
}
