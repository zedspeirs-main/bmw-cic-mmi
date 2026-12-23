#include "aa_radio_runtime.h"
#include "radio_boot_trace.h"
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static void wipe(void *ptr,size_t n)
{volatile unsigned char *p=ptr;while(n--)*p++=0;}
static int64_t now_ms(void)
{
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static int local_socket(int fd)
{
#ifdef AF_UNIX
    struct sockaddr_storage p;socklen_t n=sizeof(p),tn;int type;
    memset(&p,0,sizeof(p));tn=sizeof(type);
    return getpeername(fd,(struct sockaddr *)&p,&n)==0&&n>=2&&p.ss_family==AF_UNIX&&
        getsockopt(fd,SOL_SOCKET,SO_TYPE,&type,&tn)==0&&tn==sizeof(type)&&type==SOCK_STREAM;
#else
    (void)fd;return 0;
#endif
}
static void close_distinct(int a,int b,int c)
{if(a>=0)close(a);if(b>=0&&b!=a)close(b);if(c>=0&&c!=a&&c!=b)close(c);}
int aa_radio_runtime_open(struct aa_radio_runtime *r,int control,int projection,int entropy,
    unsigned timeout,int (*guard)(void *),void *u,aa_transport_t *out,enum aa_wl_error *error)
{
    struct aa_tcp seed;aa_transport_t t;
    unsigned got=0;int64_t start=now_ms(),now;
    int rc=-1,phase=10;
    enum aa_wl_error e=AA_WL_CONFIG;
    if(out)memset(out,0,sizeof(*out));
    if(r){memset(r,0,sizeof(*r));r->projection.fd=-1;}
    if(!r||!out||!guard||!timeout||timeout>120000||start<0||
       control==projection||control==entropy||projection==entropy||
       !local_socket(control)||!local_socket(projection)||!local_socket(entropy))goto done;
    phase=11;radio_trace(RADIO_TRACE_H,phase,0);
    e=AA_WL_IO;
    if(aa_tcp_attach(&seed,entropy,250,&t))goto done;
    phase=12;radio_trace(RADIO_TRACE_H,phase,0);
    while(got<sizeof(r->entropy)){
        int n;now=now_ms();
        if(guard(u)<=0){e=AA_WL_UNAUTHORIZED;goto done;}
        if(now<0||now-start>=3000||now-start>=timeout){e=AA_WL_TIMEOUT;goto done;}
        n=t.recv(t.ctx,r->entropy+got,(int)(sizeof(r->entropy)-got),50);
        if(n<0)goto done;
        got+=(unsigned)n;
    }
    close(entropy);entropy=-1;
    now=now_ms();
    if(now<0||now-start>=timeout){e=AA_WL_TIMEOUT;goto done;}
    phase=13;radio_trace(RADIO_TRACE_H,phase,0);
    rc=aa_radio_projection_open(&r->projection,control,projection,
                timeout-(unsigned)(now-start),1000,guard,u,out,&e);
    control=projection=-1; /* ownership transferred even on failure */
    if(!rc)r->ready=1;
done:
    if(rc)radio_trace(RADIO_TRACE_H,phase,errno);else radio_trace(RADIO_TRACE_H,14,0);
    close_distinct(control,projection,entropy);
    if(rc&&r)aa_radio_runtime_close(r);
    if(error)*error=e;
    return rc;
}
int aa_radio_runtime_entropy(struct aa_radio_runtime *r,unsigned char *out,size_t n,size_t *olen)
{
    if(olen)*olen=0;
    if(!r||!r->ready||!olen||!out||!n||n>sizeof(r->entropy)-r->used)return -1;
    memcpy(out,r->entropy+r->used,n);wipe(r->entropy+r->used,n);
    r->used+=(unsigned)n;*olen=n;return 0;
}
void aa_radio_runtime_close(struct aa_radio_runtime *r)
{
    if(!r)return;
    aa_radio_projection_close(&r->projection);wipe(r,sizeof(*r));r->projection.fd=-1;
}
