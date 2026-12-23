#include "aa_wl_bootstrap.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct captured { unsigned char bytes[4][516]; unsigned lengths[4], count; int short_send; };
static int capture(void *opaque, const unsigned char *p, unsigned n)
{
    struct captured *a = opaque;
    assert(a->count < 4 && n <= sizeof a->bytes[0]);
    memcpy(a->bytes[a->count], p, n);
    a->lengths[a->count++] = n;
    return a->short_send ? (int)n-1 : (int)n;
}
static struct aa_wl_config config(void)
{
    struct aa_wl_config c = {"192.168.50.1", 5288, "CIC-Test",
                             "test-passphrase", {2,1,2,3,4,5}, 1,1,5000};
    return c;
}
static void begin(struct aa_wl_bootstrap *b, struct captured *a, uint32_t now)
{
    struct aa_wl_config c = config();
    memset(a, 0, sizeof *a);
    assert(aa_wl_begin(b, &c, capture, a, now) == 0);
    assert(b->phase == AA_WL_WAIT_INFO && a->count == 1);
}
static const unsigned char request[] = {0,0,0,2};
static const unsigned char start_ok[] = {0,2,0,7,0x18,0};
static const unsigned char connect_ok[] = {0,2,0,6,0x08,0};
static void creds_zero(const struct aa_wl_bootstrap *b)
{
    unsigned i;
    assert(!b->credentials_len);
    for (i=0;i<sizeof b->credentials;i++) assert(!b->credentials[i]);
}
static void exact_vectors(void)
{
    struct aa_wl_bootstrap b;
    struct captured a;
    const unsigned char start[] = {0,17,0,1,10,12,'1','9','2','.','1','6','8','.','5','0','.','1',16,0xa8,0x29};
    const unsigned char info[] = {0,50,0,3,10,8,'C','I','C','-','T','e','s','t',
        18,15,'t','e','s','t','-','p','a','s','s','p','h','r','a','s','e',
        26,17,'0','2',':','0','1',':','0','2',':','0','3',':','0','4',':','0','5',
        32,8,40,1};
    begin(&b,&a,0);
    assert(a.lengths[0] == sizeof start && !memcmp(a.bytes[0],start,sizeof start));
    assert(aa_wl_feed(&b,request,4,1)==0);
    assert(a.lengths[1] == sizeof info && !memcmp(a.bytes[1],info,sizeof info));
    assert(aa_wl_feed(&b,start_ok,6,2)==0);
    assert(b.phase==AA_WL_WAIT_CONNECT); creds_zero(&b);
    assert(aa_wl_feed(&b,connect_ok,6,3)==1 && b.phase==AA_WL_READY);
    aa_wl_clear(&b); assert(b.phase==AA_WL_IDLE);
}
static void split_and_coalesced(void)
{
    struct aa_wl_bootstrap b;
    struct captured a;
    unsigned i;
    unsigned char both[12];
    begin(&b,&a,10);
    for(i=0;i<sizeof request;i++) assert(aa_wl_feed(&b,request+i,1,11+i)==0);
    assert(a.count==2);
    memcpy(both,start_ok,6); memcpy(both+6,connect_ok,6);
    assert(aa_wl_feed(&b,both,12,20)==1);
    creds_zero(&b);
    /* A trailing byte after READY must not be silently ignored. */
    {
        unsigned char extra[7];
        begin(&b,&a,0);
        assert(!aa_wl_feed(&b,request,4,1));
        assert(!aa_wl_feed(&b,start_ok,6,2));
        memcpy(extra,connect_ok,6);extra[6]=0;
        assert(aa_wl_feed(&b,extra,7,3)<0&&b.error==AA_WL_SEQUENCE);
    }
}
static void authorization_and_config(void)
{
    struct aa_wl_bootstrap b;
    struct captured a = {0};
    struct aa_wl_config c = config();
    c.peer_authorized=0;
    assert(aa_wl_begin(&b,&c,capture,&a,0)<0 && b.error==AA_WL_UNAUTHORIZED && !a.count);
    creds_zero(&b);
    c=config(); c.ap_ready=0;
    assert(aa_wl_begin(&b,&c,capture,&a,0)<0 && !a.count);
    c=config(); c.passphrase="short";
    assert(aa_wl_begin(&b,&c,capture,&a,0)<0 && !a.count);
    c=config(); c.ipv4="8.8.8.8";
    assert(aa_wl_begin(&b,&c,capture,&a,0)<0 && !a.count);
    c=config(); c.bssid[0]=1;
    assert(aa_wl_begin(&b,&c,capture,&a,0)<0 && !a.count);
}
static void malformed_and_sequence(void)
{
    struct aa_wl_bootstrap b;
    struct captured a;
    const unsigned char oversized[]={2,1,0,2};
    const unsigned char missing[]={0,2,0,7,8,0}; /* wrong field for status */
    const unsigned char duplicate[]={0,4,0,7,24,0,24,0};
    const unsigned char wrong_wire[]={0,2,0,7,26,0};
    begin(&b,&a,0); assert(aa_wl_feed(&b,oversized,4,1)<0 && b.error==AA_WL_FRAME);
    begin(&b,&a,0); assert(aa_wl_feed(&b,start_ok,6,1)<0 && b.error==AA_WL_SEQUENCE);
    begin(&b,&a,0); assert(!aa_wl_feed(&b,request,4,1));
    assert(aa_wl_feed(&b,missing,6,2)<0 && b.error==AA_WL_FRAME);
    begin(&b,&a,0); assert(!aa_wl_feed(&b,request,4,1));
    assert(aa_wl_feed(&b,duplicate,8,2)<0 && b.error==AA_WL_FRAME);
    begin(&b,&a,0); assert(!aa_wl_feed(&b,request,4,1));
    assert(aa_wl_feed(&b,wrong_wire,6,2)<0 && b.error==AA_WL_FRAME);
    creds_zero(&b);
}
static void rejection_and_unknown_fields(void)
{
    struct aa_wl_bootstrap b;
    struct captured a;
    const unsigned char rejected[]={0,11,0,6,8,0xfd,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,1};
    const unsigned char start_extra[]={0,5,0,7,10,1,'x',24,0};
    begin(&b,&a,0); assert(!aa_wl_feed(&b,request,4,1));
    assert(!aa_wl_feed(&b,start_extra,sizeof start_extra,2));
    assert(aa_wl_feed(&b,rejected,sizeof rejected,3)<0 && b.error==AA_WL_PHONE_REJECTED);
    creds_zero(&b);
}
static void deadline_and_io_failure(void)
{
    struct aa_wl_bootstrap b;
    struct captured a;
    begin(&b,&a,UINT32_MAX-100);
    assert(aa_wl_tick(&b,100)==0);
    assert(aa_wl_tick(&b,4899)<0 && b.error==AA_WL_TIMEOUT);
    creds_zero(&b);
    begin(&b,&a,0); a.short_send=1;
    assert(aa_wl_feed(&b,request,4,1)<0 && b.error==AA_WL_IO);
    creds_zero(&b);
}
static void bounded_retry(void)
{
    struct aa_wl_bootstrap b;
    struct captured a;
    begin(&b,&a,0);
    assert(!aa_wl_feed(&b,request,4,1)); assert(!aa_wl_feed(&b,request,4,2));
    assert(!aa_wl_feed(&b,request,4,3)); assert(a.count==4);
    assert(aa_wl_feed(&b,request,4,4)<0 && b.error==AA_WL_SEQUENCE);
    creds_zero(&b);
}
int main(void)
{
    exact_vectors(); split_and_coalesced(); authorization_and_config();
    malformed_and_sequence(); rejection_and_unknown_fields();
    deadline_and_io_failure(); bounded_retry();
    puts("aa_wl_bootstrap: 7 scenario groups passed");
    return 0;
}
