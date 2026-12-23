/* Standalone QNX SH4 loader + genuine project DSO smoke, no hardware I/O.
 * Host mode exercises the exact same DSO via the Linux SH4 loader. */
#include <stddef.h>
#include "aa_wl_bootstrap.h"
#include "wireless/ap_wpa2.h"
#ifdef CIC_SMOKE_HOST
#include <dlfcn.h>
#include <unistd.h>
#define C_NOW RTLD_NOW
#else
extern int write(int,const void *,unsigned);
extern void *dlopen(const char *,int);
extern void *dlsym(void *,const char *);
#define C_NOW 2 /* existing CIC AAPlugin ABI */
#endif

static void out(const char *s)
{unsigned n=0;while(s[n])n++;while(n){int k=(int)write(1,s,n);if(k<=0)return;s+=k;n-=(unsigned)k;}}
static int same(const unsigned char *a,const unsigned char *b,unsigned n)
{while(n--){if(*a++!=*b++)return 0;}return 1;}
static int capture(void *u,const unsigned char *p,unsigned n)
{
    unsigned *count=u;
    if(n<4||n>516||!p)return -1;
    (*count)++;return (int)n;
}
int main(void)
{
    static const char *const need[]={"calloc","free","memcmp","memcpy","memset","strcmp","strlen",0};
    static const unsigned char expected[32]={
        0xf4,0x2c,0x6f,0xc5,0x2d,0xf0,0xeb,0xef,0x9e,0xbb,0x4b,0x90,0xb3,0x8a,0x5f,0x90,
        0x2e,0x83,0xfe,0x1b,0x13,0x5a,0x70,0xe2,0x3a,0xed,0x76,0x2e,0x97,0x10,0xa1,0x2e};
    /* Standard WPA2 PMK vector (password, IEEE). */
    static const unsigned char req[]={0,0,0,2},start[]={0,2,0,7,0x18,0},ack[]={0,2,0,6,0x08,0};
    static const struct aa_wl_config cfg={"192.168.50.1",5288,"CIC-Test","test-passphrase",{2,1,2,3,4,5},1,1,5000};
    static struct aa_wl_bootstrap state;
    unsigned count=0,i;
    unsigned char pmk[32];
    void *self,*core;
    unsigned (*alarm_fn)(unsigned);
    int (*pmk_fn)(const char *,const char *,uint8_t *);
    int (*begin)(struct aa_wl_bootstrap *,const struct aa_wl_config *,aa_wl_send_fn,void *,uint32_t);
    int (*feed)(struct aa_wl_bootstrap *,const unsigned char *,unsigned,uint32_t);
    void (*clear)(struct aa_wl_bootstrap *);
    out("CIC-MMI-CORE-SMOKE-v1\n");
    self=dlopen(0,C_NOW);
    if(!self){out("LIBC_HANDLE=FAIL\n");return 2;}
    alarm_fn=(unsigned (*)(unsigned))dlsym(self,"alarm");
    if(!alarm_fn){out("ALARM=FAIL\n");return 2;}
    alarm_fn(30);
    for(i=0;need[i];i++){
        if(!dlsym(self,need[i])){out("MISSING_LIBC=");out(need[i]);out("\n");return 3;}
    }
    out("LIBC_IMPORTS=PASS\n");
    core=dlopen("./libcic_protocol.experimental.so",C_NOW);
    if(!core){out("DSO_LOAD=FAIL\n");return 4;}
    out("DSO_LOAD=PASS\n");
    pmk_fn=(int (*)(const char *,const char *,uint8_t *))dlsym(core,"ap_wpa2_pbkdf2_pmk");
    begin=(int (*)(struct aa_wl_bootstrap *,const struct aa_wl_config *,aa_wl_send_fn,void *,uint32_t))dlsym(core,"aa_wl_begin");
    feed=(int (*)(struct aa_wl_bootstrap *,const unsigned char *,unsigned,uint32_t))dlsym(core,"aa_wl_feed");
    clear=(void (*)(struct aa_wl_bootstrap *))dlsym(core,"aa_wl_clear");
    if(!pmk_fn||!begin||!feed||!clear){out("CORE_EXPORTS=FAIL\n");return 5;}
    out("CORE_EXPORTS=PASS\n");
    if(pmk_fn("password","IEEE",pmk)||!same(pmk,expected,32)){out("WPA2_PMK=FAIL\n");return 6;}
    out("WPA2_PMK=PASS\n");
    if(begin(&state,&cfg,capture,&count,0)||state.phase!=AA_WL_WAIT_INFO||count!=1||
       feed(&state,req,sizeof req,1)||count!=2||
       feed(&state,start,sizeof start,2)||feed(&state,ack,sizeof ack,3)!=1||
       state.phase!=AA_WL_READY){out("AA_BOOTSTRAP=FAIL\n");return 7;}
    clear(&state);
    if(state.phase!=AA_WL_IDLE){out("AA_CLEAR=FAIL\n");return 8;}
    out("AA_BOOTSTRAP=PASS\n");
    out("CIC-MMI-CORE-SMOKE END PASS\n");
    alarm_fn(0);
    return 0;
}
