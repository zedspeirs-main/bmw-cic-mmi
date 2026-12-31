#include "cp_radio_session.h"
#include "cp_projection_listener.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>
#include "bt_pair_store.h"

struct cp_wireless { int unused; } ap;
struct bt_stack { int unused; } bt;
struct netif { int unused; } net;
struct cp_projection_listener { int unused; } listener;
struct cp_projection_conn { int unused; } conn;
static struct cp_wireless_ap_cfg ac;
static struct bt_stack_cfg bc;
static cp_projection_authorize_fn auth;
static void *auth_user;
static int alive, pending, conn_live, listener_live, ap_live, bt_live, fail_at, rejects, got;
static const uint8_t wifi_mac[6]={2,3,4,5,6,7}, ip[4]={192,168,50,2};
#if defined(CP_RADIO_IPC_TEST) || defined(CP_RADIO_DAEMON_TEST)
#include "cp_radio_ipc.h"
#include "radio_ipc_wire.h"
#include <time.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <signal.h>
static unsigned phone_pos,phone_writes,bt_bytes;
static const unsigned char phone[]={0,0,0,2,0,2,0,7,24,0,0,2,0,6,8,0};
static int read_bt(struct cp_stream *s,uint8_t *b,size_t n,int timeout)
{
    (void)s;assert(n&&timeout==50);
    if(!phone_writes || (phone_pos>=4 && phone_writes<2)||phone_pos==sizeof(phone))return 0;
    *b=phone[phone_pos++];return 1;
}
#else
static int read_bt(struct cp_stream *s,uint8_t *b,size_t n,int timeout)
{ (void)s; assert(n && timeout==50); b[0]=42; return 1; }
#endif
static int write_bt(struct cp_stream *s,const uint8_t *b,size_t n)
{
    (void)s;
#if defined(CP_RADIO_IPC_TEST) || defined(CP_RADIO_DAEMON_TEST)
    assert(n>4&&b[2]==0&&b[3]==(phone_writes?3:1));++phone_writes;bt_bytes+=(unsigned)n;
    if(phone_writes==2){
        /* Exact credential field matches the actual AP snapshot. */
        const unsigned char expected[]={0,43,0,3,10,3,'C','I','C',18,13,
            'f','r','e','s','h','-','s','e','s','s','i','o','n',
            26,17,'0','2',':','0','3',':','0','4',':','0','5',':','0','6',':','0','7',32,8,40,1};
        assert(n==sizeof(expected)&&!memcmp(b,expected,n));
    }
#else
    assert(n==1 && b[0]==42);
#endif
    return 0;
}
static struct cp_stream stream={read_bt,write_bt,NULL};
#ifndef CP_RADIO_DAEMON_TEST
static int rng(void *u,uint8_t *b,size_t n)
{ assert(u==(void *)1); memset(b,42,n); return 0; }
#endif
struct cp_wireless *cp_wireless_start_ap(struct rtl_usb *usb,const struct cp_wireless_ap_cfg *c)
{ uint8_t b; assert(usb && !ap_live && !c->random(c->user,&b,1));
  #ifdef CP_RADIO_DAEMON_TEST
  if(!getenv("CIC_TEST_SYSTEM_ENTROPY")){
      assert(b==42);
      assert(!c->random(c->user,&b,1));printf("test entropy marker: %u\n",(unsigned)b);fflush(stdout);
  }else{
      assert(!c->random(c->user,&b,1));puts("system entropy delivered to provider");fflush(stdout);
  }
#else
  assert(b==42);
#endif
  if(fail_at==1){return NULL;} ac=*c; ap_live=alive=1; return &ap; }
int cp_wireless_ap_alive(struct cp_wireless *w) { assert(w==&ap); return alive; }
struct netif *cp_wireless_ap_netif(struct cp_wireless *w) { assert(w==&ap); return &net; }
void cp_wireless_stop(struct cp_wireless *w)
{ assert(w==&ap && ap_live && !listener_live && !conn_live && !bt_live); ap_live=alive=0; }
const char *cp_wireless_ipv4(const struct cp_wireless *w) { assert(w==&ap); return "192.168.50.1"; }
const char *cp_wireless_ssid(const struct cp_wireless *w) { assert(w==&ap); return "CIC"; }
const char *cp_wireless_passphrase(const struct cp_wireless *w) { assert(w==&ap); return "fresh-session"; }
const uint8_t *cp_wireless_bssid(const struct cp_wireless *w) { assert(w==&ap); return wifi_mac; }
int bt_sdp_service_valid(const struct bt_sdp_service *s) { return s->channel==5; }
struct bt_stack *bt_stack_start_service(struct bt_hci_usb *u,const struct bt_stack_cfg *c,
                       const struct bt_sdp_service *service,const uint8_t peer[6])
{ assert(u && listener_live && service->channel==5 && (peer[0]==1||peer[0]==3));
  if(fail_at==3){return NULL;} bc=*c; bt_live=1;
#ifdef CP_RADIO_DAEMON_TEST
  bc.on_rfcomm_ready(bc.user,&stream,"01:00:00:00:00:00");
#endif
  return &bt; }
void bt_stack_stop(struct bt_stack *b)
{ assert(b==&bt && bt_live && !conn_live && !listener_live); bt_live=0; }
struct cp_projection_listener *cp_projection_listener_open(struct netif *n,
     const uint8_t i[4],unsigned p,cp_projection_authorize_fn f,void *u)
{ assert(n==&net && ap_live && !bt_live && p==5288 && !memcmp(i,ip,4));
  if(fail_at==2){return NULL;} auth=f; auth_user=u; listener_live=1; return &listener; }
int cp_projection_listener_accept(struct cp_projection_listener *l,struct cp_projection_conn **out)
{ assert(l==&listener && listener_live); *out=NULL;
#ifdef CP_RADIO_DAEMON_TEST
  if(phone_pos==sizeof(phone)&&!got&&!conn_live){
      static int associated;
      if(!associated){ac.on_sta_authorized(ac.user,wifi_mac);associated=1;}
      pending=1;
  }
#endif
  if(!pending){return 0;} pending=0; if(!auth(auth_user,ip)){++rejects;return -2;}
  conn_live=1; *out=&conn; return 1; }
void cp_projection_listener_close(struct cp_projection_listener *l)
{ assert(l==&listener && listener_live && ap_live); listener_live=0; }
static int remote_read(void *u,unsigned char *b,unsigned n)
{ (void)u; (void)n; if(got)return 0; *b=23; got=1; return 1; }
static int remote_write(void *u,const unsigned char *b,unsigned n)
{ (void)u; assert(n==1 && *b==24); got=2; return 1; }
int cp_projection_conn_io(struct cp_projection_conn *c,struct cp_byte_io *io)
{ assert(c==&conn && conn_live); io->user=NULL; io->read=remote_read; io->write=remote_write; return 0; }
void cp_projection_conn_close(struct cp_projection_conn *c)
{ assert(c==&conn && conn_live && ap_live); conn_live=0; }

#ifdef CP_RADIO_DAEMON_TEST
#include "cic/usb_rtl8821cu_qnx.h"
struct cp_rtl_qnx { int unused; } usb;
struct cp_rtl_qnx *cp_rtl_qnx_open(int64_t deadline,int (*cancelled)(void),
    struct rtl_usb **w,struct bt_hci_usb **b)
{
    assert(deadline>0);
    if(cancelled())return NULL;
    if(getenv("CIC_TEST_HOLD_USB")){
        struct timespec delay={0,10000000};
        while(!cancelled())nanosleep(&delay,NULL);
        return NULL;
    }
    *w=(void *)1;*b=(void *)2;return &usb;
}
void cp_rtl_qnx_close(struct cp_rtl_qnx *u)
{assert(u==&usb&&!ap_live&&!bt_live&&!conn_live&&!listener_live);}
#else
static struct cp_radio_cfg config(void)
{
    struct cp_radio_cfg c; memset(&c,0,sizeof(c));
    c.ap.profile.ssid="CIC"; c.ap.profile.subnet[0]=192; c.ap.profile.subnet[1]=168; c.ap.profile.subnet[2]=50;
    c.ap.random=rng; c.ap.user=(void *)1; c.bt.local_name="CIC"; c.bt.state_dir="/test";
    c.service.channel=5; memcpy(c.wifi_peer,wifi_mac,6); c.bt_peer[0]=1;
    c.port=5288; c.admission_ms=1000;
#if defined(CP_RADIO_IPC_TEST) || defined(CP_RADIO_DAEMON_TEST)
    c.admission_ms=5000;
#endif
     c.idle_ms=100; c.stall_ms=50; return c;
}
static struct cp_radio_session *start(int fd[2],uint32_t t)
{
    struct cp_radio_cfg c=config();
    assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
    return cp_radio_start((void *)1,(void *)2,&c,fd[0],t);
}
static void closed(int fd[2])
{ char b; assert(fcntl(fd[0],F_GETFD)==-1 && read(fd[1],&b,1)==0); close(fd[1]); }
#ifndef CP_RADIO_IPC_TEST
static void handshake(struct cp_radio_session *s)
{
    struct cp_radio_handoff h;
    uint8_t b;
    assert(cp_radio_take_handoff(s,&h,1)==0);
    bc.on_rfcomm_ready(bc.user,&stream,"01:00:00:00:00:00");
    assert(cp_radio_take_handoff(s,&h,2)==1 && h.port==5288 && !strcmp(h.passphrase,"fresh-session"));
    memset(&h,0,sizeof(h));
    assert(cp_radio_take_handoff(s,&h,2)==-1);
    assert(cp_radio_bootstrap_read(s,&b,1,3)==1 && b==42);
    assert(cp_radio_bootstrap_write(s,&b,1,3)==1);
    ac.on_sta_authorized(ac.user,wifi_mac);
}
int main(void)
{
    struct cp_radio_session *s; int fd[2],i; char b;
    for(i=1;i<=3;i++) {
        fail_at=i; assert(!start(fd,0)); assert(!ap_live&&!bt_live&&!listener_live);
        assert(fcntl(fd[0],F_GETFD)!=-1); close(fd[0]); close(fd[1]);
    }
    fail_at=0; s=start(fd,0); assert(s);
    assert(cp_radio_confirm(s,0)==-1);
    pending=1; assert(cp_radio_step(s,0)==0 && rejects==1);
    handshake(s);
    pending=1; assert(cp_radio_step(s,4)==0 && rejects==2);
    assert(!cp_radio_confirm(s,5));
    pending=1; assert(cp_radio_step(s,6)==1 && cp_radio_phase(s)==CP_RADIO_PROJECTING);
    assert(write(fd[1],"\030",1)==1);
    for(i=0;i<5;i++) assert(cp_radio_step(s,7+i)>=0);
    assert(read(fd[1],&b,1)==1 && b==23 && got==2);
    bc.on_rfcomm_closed(bc.user,"01:00:00:00:00:00");
    assert(cp_radio_step(s,20)==-1 && cp_radio_failure(s)==CP_RADIO_REVOKED);
    closed(fd); cp_radio_stop(s);
    s=start(fd,0xfffffff0u); assert(s);
    assert(cp_radio_step(s,0xfffffff0u+999u)==0);
    assert(cp_radio_step(s,0xfffffff0u+1000u)==-1 && cp_radio_failure(s)==CP_RADIO_TIMEOUT);
    closed(fd); cp_radio_stop(s);
    s=start(fd,0); assert(s); handshake(s);
    ac.on_sta_disconnected(ac.user,wifi_mac,1);
    assert(cp_radio_confirm(s,6)==-1 && cp_radio_failure(s)==CP_RADIO_REVOKED);
    closed(fd); cp_radio_stop(s);
    s=start(fd,0); assert(s); ac.on_sta_authorized(ac.user,wifi_mac);
    assert(cp_radio_step(s,1)==-1 && cp_radio_failure(s)==CP_RADIO_REVOKED);
    closed(fd); cp_radio_stop(s);
    s=start(fd,0); assert(s); alive=0;
    assert(cp_radio_step(s,1)==-1 && cp_radio_failure(s)==CP_RADIO_AP_LOST);
    closed(fd); cp_radio_stop(s);
    s=start(fd,0); assert(s);
    bc.on_rfcomm_ready(bc.user,&stream,"03:00:00:00:00:00");
    assert(cp_radio_step(s,1)==-1 && cp_radio_failure(s)==CP_RADIO_REVOKED);
    closed(fd); cp_radio_stop(s);
    s=start(fd,0); assert(s);
    {
        struct cp_radio_handoff h;
        const uint8_t wrong[6]={2,9,9,9,9,9};
        bc.on_rfcomm_ready(bc.user,&stream,"01:00:00:00:00:00");
        assert(cp_radio_take_handoff(s,&h,1)==1);
        memset(&h,0,sizeof(h));
        assert(cp_radio_confirm(s,2)==0);
        pending=1; assert(cp_radio_step(s,3)==0 && rejects==3);
        ac.on_sta_authorized(ac.user,wrong);
        assert(cp_radio_step(s,4)==-1 && cp_radio_failure(s)==CP_RADIO_REVOKED);
    }
    closed(fd); cp_radio_stop(s);
    s=start(fd,0); assert(s); cp_radio_stop(s); closed(fd);
    {
        char dir[]="/tmp/cic-auto-XXXXXX",path[128];
        struct cp_radio_cfg c=config();
        struct bt_pair_bond bond={{1,0,0,0,0,0},{42},8};
        const uint8_t other[6]={2,9,9,9,9,9};
        assert(mkdtemp(dir));c.bt.state_dir=dir;c.ephemeral_wifi=1;
        memset(c.wifi_peer,0,6);
        assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
        assert(!cp_radio_start((void *)1,(void *)2,&c,fd[0],0));
        close(fd[0]);close(fd[1]);
        assert(!bt_pair_store_new(dir,&bond));
        for(i=0;i<3;i++){
            assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
            s=cp_radio_start((void *)1,(void *)2,&c,fd[0],0);assert(s);
            if(i==0)ac.on_sta_authorized(ac.user,wifi_mac);
            else{handshake(s);if(i==1)ac.on_sta_authorized(ac.user,other);
                 else ac.on_sta_disconnected(ac.user,wifi_mac,1);}
            assert(cp_radio_step(s,4)==-1&&cp_radio_failure(s)==CP_RADIO_REVOKED);
            closed(fd);cp_radio_stop(s);
        }
        /* Most recent bond remains the compatibility selector; older saved
         * phone can authenticate first in explicitly enabled multi-peer mode. */
        { struct bt_pair_bond older=bond;
          older.peer[0]=3;assert(!bt_pair_store_enroll(dir,&older));
          assert(!bt_pair_store_enroll(dir,&bond));c.saved_bt=1;
          assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
          s=cp_radio_start((void *)1,(void *)2,&c,fd[0],0);assert(s&&bc.approved_count==2);
          bc.on_rfcomm_ready(bc.user,&stream,"03:00:00:00:00:00");
          {struct cp_radio_handoff h;assert(cp_radio_take_handoff(s,&h,1)==1);memset(&h,0,sizeof h);}
          cp_radio_stop(s);closed(fd);
          assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
          s=cp_radio_start((void *)1,(void *)2,&c,fd[0],0);assert(s);
          bc.on_rfcomm_ready(bc.user,&stream,"09:00:00:00:00:00");
          assert(cp_radio_step(s,1)==-1&&cp_radio_failure(s)==CP_RADIO_REVOKED);
          closed(fd);cp_radio_stop(s);
          /* Manual selection of older phone must not admit a different saved phone,
           * nor accept a stale all-peer request issued before the selection. */
          assert(!bt_pair_store_set_preference(dir,older.peer));
          memcpy(c.bt_peer,older.peer,6);
          assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
          assert(!cp_radio_start((void *)1,(void *)2,&c,fd[0],0));
          close(fd[0]);close(fd[1]);
          c.saved_bt=0;
          assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
          s=cp_radio_start((void *)1,(void *)2,&c,fd[0],0);assert(s&&bc.approved_count==0);
          bc.on_rfcomm_ready(bc.user,&stream,"01:00:00:00:00:00");
          assert(cp_radio_step(s,1)==-1&&cp_radio_failure(s)==CP_RADIO_REVOKED);
          closed(fd);cp_radio_stop(s);
          assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
          s=cp_radio_start((void *)1,(void *)2,&c,fd[0],0);assert(s);
          bc.on_rfcomm_ready(bc.user,&stream,"03:00:00:00:00:00");
          {struct cp_radio_handoff h;assert(cp_radio_take_handoff(s,&h,1)==1);memset(&h,0,sizeof h);}
          cp_radio_stop(s);closed(fd);
          assert(!bt_pair_store_set_preference(dir,NULL));
        }
        snprintf(path,sizeof(path),"%s/bt_bonds.txt",dir);unlink(path);rmdir(dir);
    }
    puts("radio session lifecycle: OK");
    return 0;
}

#else
static uint32_t clock_ms(void *u)
{
    struct timespec t;(void)u;assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return (uint32_t)t.tv_sec*1000u+(uint32_t)t.tv_nsec/1000000u;
}
static int allowed(void *u){return *(int *)u;}
static void tick(void){struct timespec t={0,1000000};nanosleep(&t,NULL);}
static void read_config(int fd,struct cp_radio_ipc *p)
{
    unsigned char b[RADIO_IPC_HEADER+RADIO_IPC_CONFIG_SIZE];unsigned i=0;
    assert(fcntl(fd,F_SETFL,O_NONBLOCK)==0);
    uint32_t begin=clock_ms(NULL);
    while(i<sizeof(b)){
        int n;assert(clock_ms(NULL)-begin<1000);
        assert(cp_radio_ipc_step(p)>=0);
        n=(int)read(fd,b+i,sizeof(b)-i);if(n>0)i+=(unsigned)n;
        tick();
    }
    assert(b[0]==RADIO_IPC_VERSION&&b[1]==RADIO_IPC_CONFIG&&b[3]==RADIO_IPC_CONFIG_SIZE);
}
static struct cp_radio_ipc *new_ipc(int f[2],int ctl[2],int *guard)
{
    struct cp_radio_session *s=start(f,clock_ms(NULL));
    assert(s&&!socketpair(AF_UNIX,SOCK_STREAM,0,ctl));
    struct cp_radio_ipc *p=cp_radio_ipc_attach(s,ctl[0],clock_ms,allowed,guard);
    assert(p);return p;
}
int main(int argc,char **argv)
{
    int f[2],ctl[2],guard=1,status,i;
    uint32_t begin;
    pid_t pid;
    struct cp_radio_ipc *p;
    assert(argc==2);
    p=new_ipc(f,ctl,&guard);
    pid=fork();assert(pid>=0);
    if(!pid){
        char a[16],b[16];close(f[0]);close(ctl[0]);
        snprintf(a,sizeof(a),"%d",ctl[1]);snprintf(b,sizeof(b),"%d",f[1]);
        execl(argv[1],argv[1],a,b,(char *)0);_exit(127);
    }
    close(f[1]);close(ctl[1]);
    /* Before BT initialization the real provider must not leak credentials. */
    assert(cp_radio_ipc_step(p)==0);
    bc.on_rfcomm_ready(bc.user,&stream,"01:00:00:00:00:00");
    begin=clock_ms(NULL);
    for(;;){
        assert(clock_ms(NULL)-begin<5000);
        int rc=cp_radio_ipc_step(p);
        if(cp_radio_ipc_phase(p)==CP_RADIO_WAIT_TCP){
            assert(phone_writes==2&&phone_pos==sizeof(phone)&&bt_bytes>40);
            ac.on_sta_authorized(ac.user,wifi_mac);pending=1;
        }
        if(rc<0)break;
        tick();
    }
    assert(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&!WEXITSTATUS(status));
    assert(got==2&&!ap_live&&!bt_live);
    cp_radio_ipc_stop(p);
    /* A disconnected client before credentials: terminate without exposing. */
    p=new_ipc(f,ctl,&guard);close(ctl[1]);
    assert(cp_radio_ipc_step(p)==-1);closed(f);cp_radio_ipc_stop(p);
    /* Wrong protocol version, oversized DATA, and unexpected ACK. */
    for(i=0;i<4;i++){
        unsigned char header[]={RADIO_IPC_VERSION,RADIO_IPC_DATA,0,1};
        p=new_ipc(f,ctl,&guard);
        bc.on_rfcomm_ready(bc.user,&stream,"01:00:00:00:00:00");read_config(ctl[1],p);
        if(i==0)header[0]=9;
        if(i==1){header[2]=3;header[3]=0;}
        if(i==2){header[1]=RADIO_IPC_ACK;header[3]=0;}
        if(i==3){header[1]=RADIO_IPC_CONFIRM;header[3]=0;}
        assert(write(ctl[1],header,2)==2);assert(cp_radio_ipc_step(p)>=0);
        assert(write(ctl[1],header+2,2)==2);assert(cp_radio_ipc_step(p)==-1);
        closed(f);close(ctl[1]);cp_radio_ipc_stop(p);
    }
    /* Cancel an open exchange. */
    p=new_ipc(f,ctl,&guard);guard=0;assert(cp_radio_ipc_step(p)==-1);
    closed(f);close(ctl[1]);cp_radio_ipc_stop(p);
    puts("radio IPC: separate AA process, real session/bridge, malformed frames and cancellation OK");
    return 0;
}
#endif

#endif /* CP_RADIO_DAEMON_TEST */
