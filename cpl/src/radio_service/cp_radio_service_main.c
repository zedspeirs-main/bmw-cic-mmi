/* Experimental one-shot standalone radio provider. Not part of libcicplay. */
#include "cp_radio_ipc.h"
#include "cp_local_byte_io.h"
#include "cic/usb_rtl8821cu_qnx.h"
#include "radio_owner_lock.h"
#include "radio_diag.h"
#include "radio_local_fd.h"
#include "radio_boot_trace.h"
#include "bt_pair_store.h"
#include <poll.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define ENTROPY_BYTES 4096u
static volatile sig_atomic_t stopped,clock_failed;
static int watchdog=-1;
struct entropy_pool { pthread_mutex_t lock; unsigned used; uint8_t bytes[ENTROPY_BYTES]; };
static void on_signal(int sig){(void)sig;stopped=1;}
static int64_t clock64(void)
{
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)){clock_failed=1;return 0;}
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static uint32_t clock32(void *u){(void)u;return (uint32_t)clock64();}
static int cancelled(void)
{
    struct pollfd p;
    int r;
    if(stopped||clock_failed)return 1;
    if(watchdog<0)return 0;
    p.fd=watchdog;p.events=POLLIN;p.revents=0;
    r=poll(&p,1,0);
    /* Parent pipe must remain open and silent. EOF, data, or error revokes. */
    return r>0||(r<0&&errno!=EINTR);
}
static int guard(void *u){(void)u;return !cancelled();}
static void pause_ms(void){struct timespec t={0,1000000};nanosleep(&t,NULL);}
static int entropy_take(void *u,uint8_t *out,size_t len)
{
    struct entropy_pool *p=u;int rc=-1;
    pthread_mutex_lock(&p->lock);
    if(!cancelled()&&len<=ENTROPY_BYTES-p->used){
        memcpy(out,p->bytes+p->used,len);
        cp_ap_secure_clear(p->bytes+p->used,len);
        p->used+=(unsigned)len;rc=0;
    }
    pthread_mutex_unlock(&p->lock);
    return rc;
}
/* Trusted supervisor supplies fresh CSPRNG bytes over an inherited socket
 * before USB acquisition. The CIC has no guaranteed kernel RNG. No fallback
 * to clock jitter, fixed seed, persistence, or byte reuse is allowed. */
static int entropy_fill(struct entropy_pool *pool,struct cp_byte_io *io)
{
    unsigned n=0;
    int64_t deadline=clock64()+3000;
    while(!cancelled()&&clock64()<deadline&&n<ENTROPY_BYTES){
        int rc=io->read(io->user,pool->bytes+n,ENTROPY_BYTES-n);
        if(rc<0)return -1;
        if(!rc){pause_ms();continue;}
        n+=(unsigned)rc;
    }
    return n==ENTROPY_BYTES&&!cancelled()?0:-1;
}
static int integer(const char *s,unsigned max,unsigned *out)
{
    unsigned n=0;
    if(!s||!*s)return -1;
    for(;*s;s++){
        unsigned digit;
        if(*s<'0'||*s>'9')return -1;
        digit=(unsigned)(*s-'0');
        if(digit>max||n>(max-digit)/10)return -1;
        n=n*10+digit;
    }
    *out=n;return 0;
}
static int hex(char v)
{
    if(v>='0'&&v<='9')return v-'0';
    if(v>='a'&&v<='f')return v-'a'+10;
    if(v>='A'&&v<='F')return v-'A'+10;
    return -1;
}
static int decode(const char *s,uint8_t *out,unsigned count,char sep)
{
    unsigned i,j=0;
    if(strlen(s)!=count*2+(sep?count-1:0))return -1;
    for(i=0;i<count;i++){
        int a=hex(s[j++]),b=hex(s[j++]);
        if(a<0||b<0)return -1;
        out[i]=(uint8_t)(a*16+b);
        if(sep&&i+1<count&&s[j++]!=sep)return -1;
    }
    return 0;
}
static int mac_ok(const uint8_t *m,int wifi)
{
    unsigned i,any=0,all=255;
    for(i=0;i<6;i++){any|=m[i];all&=m[i];}
    return any&&all!=255&&(!wifi||!(m[0]&1));
}
static int configure(struct cp_radio_cfg *c,int argc,char **argv,int fds[3])
{
    unsigned i,n;int selected_mode=-1;
    if(argc!=12&&argc!=14)return -1;
    for(i=0;i<3;i++){
        if(integer(argv[i+1],65535,&n)||n<3)return -1;
        fds[i]=(int)n;
    }
    if(fds[0]==fds[1]||fds[0]==fds[2]||fds[1]==fds[2])return -1;
    if(!strcmp(argv[4],"paired")){
        if((selected_mode=bt_pair_store_target(argv[10],c->bt_peer))<0)return -1;
    }else if(decode(argv[4],c->bt_peer,6,':')||!mac_ok(c->bt_peer,0))return -1;
    if(!strcmp(argv[5],"auto")){
        if(strcmp(argv[4],"paired"))return -1;
        c->ephemeral_wifi=1;c->saved_bt=selected_mode==0;
    }else if(decode(argv[5],c->wifi_peer,6,':')||!mac_ok(c->wifi_peer,1))return -1;
    if(decode(argv[6],c->service.uuid,16,0)||integer(argv[7],30,&n)||!n)return -1;
    c->service.channel=(uint8_t)n;
    if(!bt_sdp_service_valid(&c->service)||!argv[8][0]||strlen(argv[8])>31||
       !argv[9][0]||!argv[10][0])return -1;
    for(i=0;argv[8][i];i++)if(argv[8][i]<32||argv[8][i]>126)return -1;
    if(integer(argv[11],65535,&n)||!n)return -1;
    c->port=n;c->ap.profile.ssid=argv[8];c->bt.local_name=argv[8];
    c->ap.fw_dir=c->bt.fw_dir=argv[9];c->bt.state_dir=argv[10];
    c->ap.profile.subnet[0]=192;c->ap.profile.subnet[1]=168;c->ap.profile.subnet[2]=50;
    c->ap.profile.channel=36;
    c->admission_ms=90000;c->idle_ms=120000;c->stall_ms=10000;
    return 0;
}
int main(int argc,char **argv)
{
    struct cp_radio_cfg c;
    struct entropy_pool pool;
    struct cp_local_byte_io sockets[3];
    struct cp_byte_io io[3];
    struct cp_rtl_qnx *usb=NULL;
    struct rtl_usb *wifi=NULL;
    struct bt_hci_usb *bt=NULL;
    struct cp_radio_session *session=NULL;
    struct cp_radio_ipc *ipc=NULL;
    struct sigaction action;
    int fds[3],i,rc=1,lock=-1,phase=40;
    unsigned wd;
    memset(fds,0xff,sizeof fds);
    memset(&c,0,sizeof(c));memset(&pool,0,sizeof(pool));memset(&action,0,sizeof(action));
    radio_trace(RADIO_TRACE_P,phase,0);
    if(configure(&c,argc,argv,fds)){
        radio_diag(2,"usage: cic-radio-service CONTROL_FD PROJECTION_FD ENTROPY_FD BT_MAC WIFI_MAC SDP_UUID_HEX RFCOMM_CHANNEL SSID FW_DIR BOND_DIR TCP_PORT [WATCHDOG_FD LOCK_FILE]\n");
        return 2;
    }
    phase=41;radio_trace(RADIO_TRACE_P,phase,0);
    if(argc==14){
        if(integer(argv[12],65535,&wd)||wd<3||wd==(unsigned)fds[0]||
           wd==(unsigned)fds[1]||wd==(unsigned)fds[2]||!argv[13][0]||
           !radio_local_input((int)wd)||
           fcntl((int)wd,F_SETFD,FD_CLOEXEC)<0)return 2;
        watchdog=(int)wd;
    }
#ifdef CP_RADIO_STANDALONE_SIGPIPE
    if(signal(SIGPIPE,SIG_IGN)==SIG_ERR)return 1;
#endif
    if(pthread_mutex_init(&pool.lock,NULL))return 1;
    action.sa_handler=on_signal;sigemptyset(&action.sa_mask);
    if(sigaction(SIGTERM,&action,NULL)||sigaction(SIGINT,&action,NULL))goto done;
    /* Check every local endpoint and entropy BEFORE touching USB hardware. */
    for(i=0;i<3;i++){
        phase=42+i;radio_trace(RADIO_TRACE_P,phase,0);
        if(cp_local_byte_io_attach(&sockets[i],fds[i],&io[i])||
           fcntl(fds[i],F_SETFD,FD_CLOEXEC)<0)goto done;
    }
    phase=45;radio_trace(RADIO_TRACE_P,phase,0);
    if(argc==14){lock=radio_lock_open(argv[13],1);if(lock<0)goto done;}
    if(!strcmp(argv[4],"paired")){
        uint8_t selected[6];
        int mode=bt_pair_store_target(c.bt.state_dir,selected);
        if(mode<0||memcmp(selected,c.bt_peer,6)||
           (c.ephemeral_wifi&&c.saved_bt!=(mode==0)))goto done;
    }
    phase=46;radio_trace(RADIO_TRACE_P,phase,0);
    if(cancelled()||entropy_fill(&pool,&io[2]))goto done;
    close(fds[2]);fds[2]=-1;
    c.ap.random=entropy_take;c.ap.user=&pool;
    if(cancelled())goto done;
    /* Supervisor must ensure exclusive use: no production CarPlay USB owner.
     * The existing QNX backend handles supported USB IDs and mode switching. */
    phase=47;radio_trace(RADIO_TRACE_P,phase,0);
    usb=cp_rtl_qnx_open(clock64()+10000,cancelled,&wifi,&bt);
    if(!usb||!wifi||!bt||cancelled())goto done;
    phase=48;radio_trace(RADIO_TRACE_P,phase,0);
    session=cp_radio_start(wifi,bt,&c,fds[1],clock32(NULL));
    if(!session)goto done;
    fds[1]=-1;
    phase=49;radio_trace(RADIO_TRACE_P,phase,0);
    ipc=cp_radio_ipc_attach(session,fds[0],clock32,guard,NULL);
    if(!ipc)goto done;
    fds[0]=-1;session=NULL;
    phase=50;radio_trace(RADIO_TRACE_P,phase,0);
    while(!cancelled()){
        int step=cp_radio_ipc_step(ipc);
        if(step<0)break;
        if(!step)pause_ms();
    }
    if(stopped&&!clock_failed)rc=0;
done:
    if(rc)radio_trace(RADIO_TRACE_P,phase,errno);
    if(ipc)cp_radio_ipc_stop(ipc);
    if(session)cp_radio_stop(session);
    if(usb)cp_rtl_qnx_close(usb);
    if(watchdog>=0)close(watchdog);
    if(lock>=0)close(lock);
    for(i=0;i<3;i++)if(fds[i]>=0)close(fds[i]);
    cp_ap_secure_clear(pool.bytes,sizeof(pool.bytes));
    pthread_mutex_destroy(&pool.lock);
    if(rc)radio_diag(2,"cic-radio-service: session ended or startup failed\n");
    return rc;
}
