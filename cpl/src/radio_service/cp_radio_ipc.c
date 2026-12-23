#include "cp_radio_ipc.h"
#include "cp_local_byte_io.h"
#include "radio_ipc_wire.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct cp_radio_ipc {
    struct cp_radio_session *session;
    struct cp_local_byte_io socket;
    struct cp_byte_io io;
    uint32_t (*clock_ms)(void *);
    int (*guard)(void *);
    void *user;
    int fd, configured, confirmed, client_data, phone_data;
    unsigned rx_used, rx_target, tx_used, tx_len;
    unsigned char rx[RADIO_IPC_HEADER + RADIO_IPC_DATA_MAX];
    unsigned char tx[RADIO_IPC_HEADER + RADIO_IPC_DATA_MAX];
};
static void wipe(void *ptr,unsigned len)
{
    volatile unsigned char *p=ptr;
    while(len--) *p++=0;
}
static void close_control(struct cp_radio_ipc *p)
{
    if(p->fd>=0){close(p->fd);p->fd=-1;}
    wipe(p->rx,sizeof(p->rx));wipe(p->tx,sizeof(p->tx));
}
static int fail(struct cp_radio_ipc *p)
{
    close_control(p);
    if(p->session){cp_radio_stop(p->session);p->session=NULL;}
    return -1;
}
struct cp_radio_ipc *cp_radio_ipc_attach(struct cp_radio_session *s,int fd,
    uint32_t (*clock_ms)(void *),int (*guard)(void *),void *u)
{
    struct cp_radio_ipc *p;
    if(!s||!clock_ms||!guard||cp_radio_phase(s)!=CP_RADIO_WAIT_BT)return NULL;
    p=calloc(1,sizeof(*p));
    if(!p)return NULL;
    if(cp_local_byte_io_attach(&p->socket,fd,&p->io)){free(p);return NULL;}
    p->session=s;p->fd=fd;p->clock_ms=clock_ms;p->guard=guard;p->user=u;
    p->rx_target=RADIO_IPC_HEADER;
    return p;
}
static void queue(struct cp_radio_ipc *p,unsigned type,unsigned len)
{
    p->tx[0]=RADIO_IPC_VERSION;p->tx[1]=(unsigned char)type;
    p->tx[2]=(unsigned char)(len>>8);p->tx[3]=(unsigned char)len;
    p->tx_len=len+RADIO_IPC_HEADER;p->tx_used=0;
}
static int config(struct cp_radio_ipc *p)
{
    struct cp_radio_handoff h;
    unsigned char *b=p->tx+RADIO_IPC_HEADER;
    int rc=cp_radio_take_handoff(p->session,&h,p->clock_ms(p->user));
    if(rc==1){
        memcpy(b+RADIO_IPC_IP_OFFSET,h.ipv4,RADIO_IPC_IP_SIZE);
        memcpy(b+RADIO_IPC_SSID_OFFSET,h.ssid,RADIO_IPC_SSID_SIZE);
        memcpy(b+RADIO_IPC_PSK_OFFSET,h.passphrase,RADIO_IPC_PSK_SIZE);
        memcpy(b+RADIO_IPC_BSSID_OFFSET,h.bssid,6);
        b[RADIO_IPC_PORT_OFFSET]=(unsigned char)(h.port>>8);
        b[RADIO_IPC_PORT_OFFSET+1]=(unsigned char)h.port;
        queue(p,RADIO_IPC_CONFIG,RADIO_IPC_CONFIG_SIZE);
        p->configured=1;
    }
    wipe(&h,sizeof(h));
    return rc;
}
/* Read at most one frame per step; never forward incomplete frames. */
static int receive(struct cp_radio_ipc *p)
{
    unsigned len,type;
    int rc;
    rc=p->io.read(p->io.user,p->rx+p->rx_used,p->rx_target-p->rx_used);
    if(rc<=0)return rc;
    p->rx_used+=(unsigned)rc;
    if(p->rx_used<p->rx_target)return 1;
    type=p->rx[1];len=((unsigned)p->rx[2]<<8)|p->rx[3];
    if(p->rx[0]!=RADIO_IPC_VERSION ||
        !((type==RADIO_IPC_DATA && len && len<=RADIO_IPC_DATA_MAX) ||
          (type==RADIO_IPC_CONFIRM && !len)))return -1;
    if(p->rx_used==RADIO_IPC_HEADER && len){
        p->rx_target=RADIO_IPC_HEADER+len;return 1;
    }
    if(p->guard(p->user)<=0)return -1;
    if(type==RADIO_IPC_DATA){
        rc=cp_radio_bootstrap_write(p->session,p->rx+RADIO_IPC_HEADER,len,p->clock_ms(p->user));
        if(rc!=(int)len)return -1;
        p->client_data=1;
    }else{
        /* Do not discard queued phone data or confirm while it is pending. */
        if(!p->client_data || !p->phone_data || p->tx_len || cp_radio_confirm(p->session,p->clock_ms(p->user)))return -1;
        p->confirmed=1;queue(p,RADIO_IPC_ACK,0);
    }
    wipe(p->rx,sizeof(p->rx));p->rx_used=0;p->rx_target=RADIO_IPC_HEADER;
    return 1;
}
int cp_radio_ipc_step(struct cp_radio_ipc *p)
{
    int rc,progress;
    if(!p||!p->session)return -1;
    if(p->guard(p->user)<=0)return fail(p);
    progress=cp_radio_step(p->session,p->clock_ms(p->user));
    if(progress<0)return fail(p);
    if(p->fd<0)return progress;
    if(!p->configured){
        rc=config(p);
        if(rc<0)return fail(p);
        if(!rc){
            /* Detect early input, including EOF, before exposing credentials. */
            unsigned char b;
            if(p->io.read(p->io.user,&b,1)!=0)return fail(p);
            return progress;
        }
    }
    if(p->tx_len){
        if(p->guard(p->user)<=0)return fail(p);
        rc=p->io.write(p->io.user,p->tx+p->tx_used,p->tx_len-p->tx_used);
        if(rc<0)return fail(p);
        p->tx_used+=(unsigned)rc;
        if(p->tx_used!=p->tx_len)return rc?1:progress;
        wipe(p->tx,sizeof(p->tx));p->tx_used=p->tx_len=0;
        if(p->confirmed){close_control(p);return 1;}
        progress=1;
    }
    if(p->guard(p->user)<=0)return fail(p);
    rc=receive(p);
    if(rc<0)return fail(p);
    if(rc>0)progress=1;
    if(p->confirmed)return 1;
    if(p->guard(p->user)<=0)return fail(p);
    rc=cp_radio_bootstrap_read(p->session,p->tx+RADIO_IPC_HEADER,RADIO_IPC_DATA_MAX,p->clock_ms(p->user));
    if(rc<0)return fail(p);
    if(rc){p->phone_data=1;queue(p,RADIO_IPC_DATA,(unsigned)rc);progress=1;}
    return progress;
}
enum cp_radio_phase cp_radio_ipc_phase(const struct cp_radio_ipc *p)
{return p&&p->session?cp_radio_phase(p->session):CP_RADIO_ENDED;}
void cp_radio_ipc_stop(struct cp_radio_ipc *p)
{if(p){fail(p);free(p);}}
