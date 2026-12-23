#include "aa_wl_worker.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
struct fake { uint32_t now; unsigned pos, sends; int mode, revoked; };
static const unsigned char phone[]={0,0,0,2,0,2,0,7,24,0,0,2,0,6,8,0};
static uint32_t clock_ms(void *p){return ((struct fake *)p)->now;}
static int guard(void *p){return !((struct fake *)p)->revoked;}
static int send(void *p,const unsigned char *b,int n)
{struct fake *f=p;assert(n>4 && b[2]==0 && b[3]==(f->sends?3:1));++f->sends;return f->mode==3?n-1:n;}
static int recv(void *p,unsigned char *b,int n,int timeout)
{
    struct fake *f=p; assert(n>0 && timeout>0 && timeout<=50);
    if(f->mode==1){f->now+=(unsigned)timeout;return 0;}
    ++f->now;
    if(f->mode==2)f->revoked=1;
    if(f->mode==4)return -1;
    assert(f->pos<sizeof(phone));*b=phone[f->pos++];return 1;
}
int main(void)
{
    struct aa_wl_config c={"192.168.50.1",5288,"CIC","fresh-session",{2,3,4,5,6,7},1,1,100};
    enum aa_wl_error expected[]={AA_WL_OK,AA_WL_TIMEOUT,AA_WL_UNAUTHORIZED,AA_WL_IO,AA_WL_IO}, e;
    int i;
    for(i=0;i<5;i++){
        struct fake f={0xfffffff0u,0,0,i,0};
        aa_transport_t t={&f,send,recv};
        assert(aa_wl_run(&t,&c,clock_ms,guard,&f,&e)==(i==0?1:-1) && e==expected[i]);
        assert(f.sends==(i==0?2u:1u));
    }
    puts("AA bootstrap worker: OK");return 0;
}
