#include "aa_radio_ipc.h"
#include "aa_tcp.h"
#include "aa_wl_worker.h"
#include "radio_ipc_wire.h"
#include <string.h>
#include <sys/socket.h>
#include <time.h>

struct client {
    aa_transport_t raw;
    struct aa_tcp tcp;
    int (*guard)(void *);
    void *user;
    uint32_t started, timeout;
    int clock_failed;
    unsigned used,target,offset;
    unsigned char frame[RADIO_IPC_HEADER+RADIO_IPC_DATA_MAX];
};
static void wipe(void *ptr,unsigned n)
{volatile unsigned char *p=ptr;while(n--)*p++=0;}
static uint32_t now_ms(void *u)
{
    struct client *c=u;
    struct timespec ts;
    if(clock_gettime(CLOCK_MONOTONIC,&ts)){c->clock_failed=1;return 0;}
    return (uint32_t)ts.tv_sec*1000u+(uint32_t)ts.tv_nsec/1000000u;
}
static int allowed(void *u)
{
    struct client *c=u;
    return !c->clock_failed && c->guard(c->user)>0;
}
static unsigned remaining(struct client *c)
{
    uint32_t elapsed=now_ms(c)-c->started;
    return !c->clock_failed && elapsed<c->timeout?c->timeout-elapsed:0;
}
static void reset(struct client *c)
{
    wipe(c->frame,sizeof(c->frame));
    c->used=c->offset=0;c->target=RADIO_IPC_HEADER;
}
/* Nonblocking across partial frames; one total receive deadline. */
static int frame_read(struct client *c,unsigned type,unsigned wait)
{
    uint32_t start=now_ms(c);
    while(allowed(c)){
        unsigned total=remaining(c),elapsed=now_ms(c)-start,left,len;
        int n;
        if(!total)return -1;
        if(elapsed>=wait)return 0;
        left=wait-elapsed;if(left>total)left=total;if(left>50)left=50;
        if(c->used==c->target && c->used>=RADIO_IPC_HEADER)return 1;
        n=c->raw.recv(c->raw.ctx,c->frame+c->used,(int)(c->target-c->used),(int)left);
        if(n<0)return -1;
        if(!n)continue;
        c->used+=(unsigned)n;
        if(c->used==RADIO_IPC_HEADER && c->target==RADIO_IPC_HEADER){
            len=((unsigned)c->frame[2]<<8)|c->frame[3];
            if(c->frame[0]!=RADIO_IPC_VERSION||c->frame[1]!=type||
                !((type==RADIO_IPC_CONFIG && len==RADIO_IPC_CONFIG_SIZE)||
                  (type==RADIO_IPC_DATA && len && len<=RADIO_IPC_DATA_MAX)||
                  (type==RADIO_IPC_ACK && !len)))return -1;
            c->target=RADIO_IPC_HEADER+len;
        }
        if(c->used==c->target)return 1;
    }
    return -1;
}
static int frame_send(struct client *c,unsigned type,const unsigned char *p,unsigned n)
{
    unsigned char b[RADIO_IPC_HEADER+RADIO_IPC_DATA_MAX];
    unsigned left=remaining(c);
    int rc;
    if(!allowed(c)||!left||n>RADIO_IPC_DATA_MAX)return -1;
    b[0]=RADIO_IPC_VERSION;b[1]=(unsigned char)type;
    b[2]=(unsigned char)(n>>8);b[3]=(unsigned char)n;
    if(n)memcpy(b+RADIO_IPC_HEADER,p,n);
    c->tcp.send_timeout_ms=(int)(left<250?left:250);
    rc=c->raw.send(c->raw.ctx,b,(int)(n+RADIO_IPC_HEADER));
    wipe(b,sizeof(b));
    return rc==(int)(n+RADIO_IPC_HEADER)&&allowed(c)&&remaining(c)?(int)n:-1;
}
static int bt_send(void *u,const unsigned char *b,int n)
{return n>0?frame_send(u,RADIO_IPC_DATA,b,(unsigned)n):-1;}
static int bt_recv(void *u,unsigned char *b,int n,int timeout)
{
    struct client *c=u;
    unsigned available,take;
    int rc;
    if(n<=0||timeout<=0)return -1;
    rc=frame_read(c,RADIO_IPC_DATA,(unsigned)timeout);
    if(rc<=0)return rc;
    available=c->target-RADIO_IPC_HEADER-c->offset;
    take=available<(unsigned)n?available:(unsigned)n;
    memcpy(b,c->frame+RADIO_IPC_HEADER+c->offset,take);
    c->offset+=take;if(c->offset==c->target-RADIO_IPC_HEADER)reset(c);
    return (int)take;
}
static int canonical_string(const unsigned char *p,unsigned n)
{
    unsigned i=0;
    while(i<n&&p[i])++i;
    if(!i||i==n)return 0;
    while(i<n)if(p[i++])return 0;
    return 1;
}
int aa_radio_ipc_bootstrap(int fd,unsigned timeout,int (*guard)(void *),void *u,
                          enum aa_wl_error *error)
{
    struct client c;
    struct aa_wl_config cfg;
    aa_transport_t bt;
    enum aa_wl_error e=AA_WL_CONFIG;
    struct sockaddr_storage peer;
    socklen_t plen=sizeof(peer);
    unsigned char credentials[RADIO_IPC_CONFIG_SIZE];
    unsigned left;
    int rc=-1;
    memset(&c,0,sizeof(c));memset(&cfg,0,sizeof(cfg));memset(credentials,0,sizeof(credentials));
#ifdef AF_UNIX
    memset(&peer,0,sizeof(peer));
    if(!guard||!timeout||timeout>120000||
       getpeername(fd,(struct sockaddr *)&peer,&plen)||plen<2||peer.ss_family!=AF_UNIX||
       aa_tcp_attach(&c.tcp,fd,250,&c.raw))goto done;
#else
    (void)fd;(void)timeout;(void)guard;(void)u;(void)peer;(void)plen;goto done;
#endif
    c.guard=guard;c.user=u;c.timeout=timeout;c.started=now_ms(&c);reset(&c);
    e=AA_WL_IO;
    if(frame_read(&c,RADIO_IPC_CONFIG,timeout)!=1)goto done;
    memcpy(credentials,c.frame+RADIO_IPC_HEADER,sizeof(credentials));reset(&c);
    e=AA_WL_CONFIG;
    if(!canonical_string(credentials+RADIO_IPC_IP_OFFSET,RADIO_IPC_IP_SIZE)||
       !canonical_string(credentials+RADIO_IPC_SSID_OFFSET,RADIO_IPC_SSID_SIZE)||
       !canonical_string(credentials+RADIO_IPC_PSK_OFFSET,RADIO_IPC_PSK_SIZE))goto done;
    cfg.ipv4=(char *)credentials+RADIO_IPC_IP_OFFSET;
    cfg.ssid=(char *)credentials+RADIO_IPC_SSID_OFFSET;
    cfg.passphrase=(char *)credentials+RADIO_IPC_PSK_OFFSET;
    memcpy(cfg.bssid,credentials+RADIO_IPC_BSSID_OFFSET,6);
    cfg.port=((unsigned)credentials[RADIO_IPC_PORT_OFFSET]<<8)|credentials[RADIO_IPC_PORT_OFFSET+1];
    cfg.peer_authorized=cfg.ap_ready=1;
    cfg.timeout_ms=remaining(&c);
    bt.ctx=&c;bt.send=bt_send;bt.recv=bt_recv;
    if(aa_wl_run(&bt,&cfg,now_ms,allowed,&c,&e)!=1)goto done;
    wipe(credentials,sizeof(credentials));
    /* No trailing bytes in an already buffered DATA frame may be ignored. */
    e=AA_WL_FRAME;
    if(c.used)goto done;
    e=AA_WL_IO;
    if(frame_send(&c,RADIO_IPC_CONFIRM,NULL,0)!=0)goto done;
    left=remaining(&c);
    if(!left||frame_read(&c,RADIO_IPC_ACK,left)!=1||!allowed(&c)||!remaining(&c))goto done;
    rc=1;e=AA_WL_OK;
done:
    if(rc<0&&c.guard){
        if(!allowed(&c))e=c.clock_failed?AA_WL_IO:AA_WL_UNAUTHORIZED;
        else if(!remaining(&c))e=AA_WL_TIMEOUT;
    }
    if(error)*error=e;
    wipe(credentials,sizeof(credentials));wipe(&c,sizeof(c));wipe(&cfg,sizeof(cfg));
    return rc;
}
