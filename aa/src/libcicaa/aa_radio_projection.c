#include "aa_radio_projection.h"
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static int unix_peer(int fd)
{
#ifdef AF_UNIX
    struct sockaddr_storage p;socklen_t n=sizeof(p);
    return getpeername(fd,(struct sockaddr *)&p,&n)==0&&p.ss_family==AF_UNIX;
#else
    (void)fd;return 0;
#endif
}
static int allowed(struct aa_radio_projection *p)
{return p->fd>=0&&p->guard&&p->guard(p->user)>0;}
static int64_t now_ms(void)
{
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static int send_data(void *u,const unsigned char *b,int n)
{
    struct aa_radio_projection *p=u;int rc;
    if(!allowed(p))return -1;
    rc=p->raw.send(p->raw.ctx,b,n);
    return allowed(p)?rc:-1;
}
static int recv_data(void *u,unsigned char *b,int n,int timeout)
{
    struct aa_radio_projection *p=u;int64_t start=now_ms(),now;
    if(start<0||timeout<0||n<=0)return -1;
    do{
        int rc,left;
        if(!allowed(p))return -1;
        now=now_ms();if(now<0)return -1;
        left=now-start>=timeout?0:(int)(timeout-(now-start));
        rc=p->raw.recv(p->raw.ctx,b,n,left>50?50:left);
        if(!allowed(p))return -1;
        if(rc)return rc;
        if(!left)return 0;
    }while(1);
}
int aa_radio_projection_open(struct aa_radio_projection *p,int control,int projection,
    unsigned timeout,int send_ms,int (*guard)(void *),void *u,
    aa_transport_t *out,enum aa_wl_error *error)
{
    enum aa_wl_error e=AA_WL_CONFIG;
    int rc=-1;
    if(out)memset(out,0,sizeof(*out));
    if(p){memset(p,0,sizeof(*p));p->fd=-1;}
    if(!p||!out||!guard||control<0||projection<0||control==projection||
        !unix_peer(control)||!unix_peer(projection)||send_ms<=0||send_ms>10000)goto done;
    p->guard=guard;p->user=u;p->fd=projection;
    if(aa_tcp_attach(&p->tcp,projection,send_ms,&p->raw)){e=AA_WL_IO;goto done;}
    if(aa_radio_ipc_bootstrap(control,timeout,guard,u,&e)!=1)goto done;
    if(!allowed(p)){e=AA_WL_UNAUTHORIZED;goto done;}
    out->ctx=p;out->send=send_data;out->recv=recv_data;rc=0;
done:
    if(control>=0)close(control);
    if(rc){
        if(projection>=0&&projection!=control)close(projection);
        if(p){memset(p,0,sizeof(*p));p->fd=-1;}
    }
    if(error)*error=e;
    return rc;
}
void aa_radio_projection_close(struct aa_radio_projection *p)
{
    if(!p)return;
    if(p->fd>=0)close(p->fd);
    memset(p,0,sizeof(*p));p->fd=-1;
}
