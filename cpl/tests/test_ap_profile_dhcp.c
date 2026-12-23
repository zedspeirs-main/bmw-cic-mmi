#include "wireless/cp_ap_profile.h"
#include "net/cp_dhcpd.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int rng(void *user, uint8_t *out, size_t n)
{
    unsigned i;
    for (i=0;i<n;++i) out[i]=(uint8_t)(i+*(unsigned *)user);
    return *(unsigned *)user==255 ? -1 : 0;
}
static void profile(void)
{
    unsigned seed=1;
    struct cp_ap_profile p={"BMW-CIC-AA",{192,168,50},0};
    struct cp_ap_plan plan;
    assert(!cp_ap_plan_make(&plan,&p,rng,&seed));
    assert(plan.channel==36 && plan.server_ip[3]==1 && plan.client_ip[3]==2);
    assert(plan.netmask[2]==255 && plan.netmask[3]==0 && strlen(plan.passphrase)==24);
    char prev[25]; memcpy(prev,plan.passphrase,sizeof prev);
    ++seed;
    assert(!cp_ap_plan_make(&plan,&p,rng,&seed) && strcmp(prev,plan.passphrase));
    p.channel=52; assert(cp_ap_plan_make(&plan,&p,rng,&seed)==-1 && !plan.passphrase[0]);
    p.channel=48; p.subnet[0]=8; assert(cp_ap_plan_make(&plan,&p,rng,&seed)==-1);
    p.subnet[0]=172; p.subnet[1]=16; assert(!cp_ap_plan_make(&plan,&p,rng,&seed));
    p.subnet[1]=32; assert(cp_ap_plan_make(&plan,&p,rng,&seed)==-1);
    p.subnet[0]=10; p.ssid="a\nb"; assert(cp_ap_plan_make(&plan,&p,rng,&seed)==-1);
    p.ssid="CIC"; seed=255;
    assert(cp_ap_plan_make(&plan,&p,rng,&seed)==-1 && !plan.passphrase[0]);
}
static size_t packet(uint8_t *q,const uint8_t *mac,unsigned type)
{
    memset(q,0,300); q[0]=1; q[1]=1; q[2]=6;
    memcpy(q+28,mac,6); q[236]=99; q[237]=130; q[238]=83; q[239]=99;
    q[240]=53; q[241]=1; q[242]=(uint8_t)type; q[243]=255;
    return 244;
}
static int option(const uint8_t *q,size_t n,unsigned wanted)
{
    size_t i=240;
    while(i<n && q[i]!=255) {
        unsigned code=q[i++]; if(!code) continue;
        assert(i<n); unsigned len=q[i++]; assert(i+len<=n);
        if(code==wanted) return 1;
        i+=len;
    }
    return 0;
}
static void dhcp(void)
{
    struct cp_dhcpd_cfg cfg={{192,168,50,1},{192,168,50,2},{255,255,255,0},3600,1};
    struct cp_dhcpd_state st; uint8_t q[300], r[576]; int bcast;
    const uint8_t a[]={2,1,2,3,4,5}, b[]={2,9,8,7,6,5};
    cp_dhcpd_state_init(&st,&cfg);
    size_t n=packet(q,a,1);
    assert(!cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast));
    cp_dhcpd_state_set_peer(&st,a);
    size_t m=cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast);
    assert(m>=300 && r[242]==2 && bcast && !st.has_lease);
    assert(r[16]==192 && r[19]==2 && !option(r,m,3) && !option(r,m,6));
    n=packet(q,b,3); assert(!cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast));
    n=packet(q,a,3); q[24]=1; assert(!cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast));
    q[24]=0; assert(!cp_dhcpd_process(&st,q,n-1,r,sizeof r,&bcast));
    m=cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast);
    assert(m>=300 && r[242]==5 && st.has_lease);
    cp_dhcpd_state_set_peer(&st,b);
    assert(!st.has_lease && !cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast));
    n=packet(q,b,3); assert(cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast)>0 && st.has_lease);
    cp_dhcpd_state_set_peer(&st,NULL);
    assert(!st.has_peer && !st.has_lease && !cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast));
    cfg.require_peer=0; cp_dhcpd_state_init(&st,&cfg);
    assert(cp_dhcpd_process(&st,q,n,r,sizeof r,&bcast)>0); /* old path */
}
int main(void)
{
    profile(); dhcp();
    puts("AP profile and peer-bound DHCP packet tests passed");
    return 0;
}
