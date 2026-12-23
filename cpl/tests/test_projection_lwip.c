/* Integration test with the pinned lwIP stack on both sides of a synthetic
 * Ethernet link over host AF_UNIX datagrams. AA transport runs in a separate
 * exec'ed process. No physical Wi-Fi, Bluetooth, crypto or GAL protocol. */
#include "cp_projection_listener.h"
#include "cp_local_byte_io.h"
#include "projection_host_wire.h"
#include "cp_log.h"
#include "lwip/netif.h"
#include "lwip/tcpip.h"
#include "lwip/sockets.h"
#include "lwip/etharp.h"
#include "netif/ethernet.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define IN_BYTES 40001
#define OUT_BYTES 33003
#define TEST_PORT 5288

#include "net/cp_net.h"
struct wire {struct netif n;int fd,stop;pthread_t rx;};
static uint32_t now_ms(void)
{
    struct timespec t;assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return (uint32_t)t.tv_sec*1000u+(uint32_t)(t.tv_nsec/1000000);
}
static void pause_ms(void){struct timespec t={0,1000000};nanosleep(&t,NULL);}
static err_t wire_output(struct netif *n,struct pbuf *p)
{
    struct wire *w=n->state;unsigned char frame[1600];assert(p->tot_len<=sizeof frame);
    pbuf_copy_partial(p,frame,p->tot_len,0);
    return host_wire_send(w->fd,frame,p->tot_len)==0?ERR_OK:ERR_IF;
}
static err_t setup(struct netif *n)
{
    n->name[0]='w';n->name[1]='l';
    n->mtu=1500;n->hwaddr_len=6;n->flags=NETIF_FLAG_BROADCAST|NETIF_FLAG_ETHARP|NETIF_FLAG_ETHERNET;
    n->output=etharp_output;n->linkoutput=wire_output;return ERR_OK;
}
static void *rx_worker(void *arg)
{
    struct wire *w=arg;unsigned char frame[1600];
    while(!__atomic_load_n(&w->stop,__ATOMIC_RELAXED)){
        int n=host_wire_receive(w->fd,frame,sizeof frame);
        if(n<0)break;
        if(!n)continue;
        struct pbuf *p=pbuf_alloc(PBUF_RAW,(u16_t)n,PBUF_POOL);
        if(!p)continue;
        if(pbuf_take(p,frame,(u16_t)n)!=ERR_OK){pbuf_free(p);continue;}
        LOCK_TCPIP_CORE();
        if(w->n.input(p,&w->n)!=ERR_OK)pbuf_free(p);
        UNLOCK_TCPIP_CORE();
    }
    return NULL;
}
static void start_wire(struct wire *w,int fd,unsigned host)
{
    ip4_addr_t ip,mask,gw;
    memset(w,0,sizeof *w);w->fd=fd;
    IP4_ADDR(&ip,192,168,50,host);IP4_ADDR(&mask,255,255,255,0);IP4_ADDR(&gw,0,0,0,0);
    assert(cp_net_init()==0);
    assert(cp_net_init()==0);
    LOCK_TCPIP_CORE();
    assert(netif_add(&w->n,&ip,&mask,&gw,w,setup,ethernet_input));
    w->n.hwaddr[0]=2;w->n.hwaddr[5]=(uint8_t)host;
    netif_set_up(&w->n);netif_set_link_up(&w->n);
    /* AP listener must not need a default route. */
    if(host==2)netif_set_default(&w->n);
    UNLOCK_TCPIP_CORE();
    assert(!pthread_create(&w->rx,NULL,rx_worker,w));
}
static void stop_wire(struct wire *w)
{
    __atomic_store_n(&w->stop,1,__ATOMIC_RELAXED);
    pthread_join(w->rx,NULL);
    LOCK_TCPIP_CORE();netif_set_down(&w->n);netif_remove(&w->n);UNLOCK_TCPIP_CORE();
    host_close(w->fd);
}
static int phone_connect(void)
{
    struct sockaddr_in addr;memset(&addr,0,sizeof addr);addr.sin_len=sizeof addr;
    addr.sin_family=AF_INET;addr.sin_port=lwip_htons(TEST_PORT);
    assert(lwip_inet_pton(AF_INET,"192.168.50.1",&addr.sin_addr)==1);
    int fd=lwip_socket(AF_INET,SOCK_STREAM,0);assert(fd>=0);
    struct timeval t={10,0};
    assert(!lwip_setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof t));
    assert(!lwip_setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof t));
    assert(!lwip_connect(fd,(struct sockaddr *)&addr,sizeof addr));return fd;
}
static void phone(int fd,int gate)
{
    struct wire w;start_wire(&w,fd,2);assert(!host_gate_receive(gate));host_close(gate);
    unsigned char buf[4096];int s=phone_connect(),off=0,i,n,rc;
    /* First connection is refused by provider policy, even with correct IPv4. */
    rc=(int)lwip_recv(s,buf,1,0);assert(rc==0 || (rc<0 && errno==ECONNRESET));lwip_close(s);
    s=phone_connect();
    while(off<IN_BYTES){
        n=IN_BYTES-off;if(n>(int)sizeof buf)n=sizeof buf;
        for(i=0;i<n;i++)buf[i]=(unsigned char)((off+i)*13u+5u);
        rc=(int)lwip_send(s,buf,n,0);assert(rc>0);off+=rc;
    }
    off=0;
    while(off<OUT_BYTES){
        n=OUT_BYTES-off;if(n>(int)sizeof buf)n=sizeof buf;
        rc=(int)lwip_recv(s,buf,n,0);assert(rc>0);
        for(i=0;i<rc;i++)assert(buf[i]==(unsigned char)((off+i)*7u+19u));
        off+=rc;
    }
    lwip_close(s);stop_wire(&w);host_exit(0);
}
static int approved;
static int authorize(void *unused,const uint8_t ip[4])
{(void)unused;return approved&&ip[0]==192&&ip[3]==2;}
static int guard(void *unused){(void)unused;return approved;}
int main(int argc,char **argv)
{
    int wire[2],local[2],gate[2],pid_aa,pid_phone,r,rejected=0;
    struct wire w;struct cp_projection_listener *listener;
    struct cp_projection_conn *conn=NULL;struct cp_byte_io lan,ipc;
    struct cp_local_byte_io ls;struct cp_byte_bridge *bridge;
    const uint8_t client[4]={192,168,50,2},wrong[4]={192,168,50,3};
    assert(argc==2);cp_log_threshold=CP_LOG_OFF;
    assert(!host_wire_pair(wire)&&!host_local_pair(local)&&!host_gate_pair(gate));
    pid_aa=host_fork();assert(pid_aa>=0);
    if(!pid_aa){
        host_close(wire[0]);host_close(wire[1]);host_close(local[0]);host_close(gate[0]);host_close(gate[1]);
        host_exec_aa(argv[1],local[1]);
    }
    host_close(local[1]);
    pid_phone=host_fork();assert(pid_phone>=0);
    if(!pid_phone){
        host_close(wire[0]);host_close(local[0]);host_close(gate[1]);phone(wire[1],gate[0]);
    }
    host_close(wire[1]);host_close(gate[0]);
    start_wire(&w,wire[0],1);
    assert(!cp_projection_listener_open(&w.n,wrong,TEST_PORT,authorize,NULL));
    listener=cp_projection_listener_open(&w.n,client,TEST_PORT,authorize,NULL);assert(listener);
    assert(!host_gate_send(gate[1]));host_close(gate[1]);
    uint32_t start=now_ms();
    while(!conn&&(uint32_t)(now_ms()-start)<12000){
        r=cp_projection_listener_accept(listener,&conn);assert(r>=0||r==-2);
        if(r==-2){assert(!rejected);rejected=1;approved=1;}
        if(!conn)pause_ms();
    }
    assert(conn&&rejected);
    struct cp_projection_conn *other=NULL;
    assert(cp_projection_listener_accept(listener,&other)==-1&&!other);
    assert(!cp_projection_conn_io(conn,&lan)&&!cp_local_byte_io_attach(&ls,local[0],&ipc));
    bridge=malloc(sizeof *bridge);assert(bridge);
    start=now_ms();assert(!cp_byte_bridge_init(bridge,&lan,&ipc,guard,NULL,12000,5000,start));
    do{
        assert((uint32_t)(now_ms()-start)<15000);
        r=cp_byte_bridge_step(bridge,now_ms());if(!r)pause_ms();
    }while(r>=0);
    assert(bridge->error==CP_BRIDGE_IO);
    cp_byte_bridge_clear(bridge);free(bridge);
    cp_projection_conn_close(conn);cp_projection_listener_close(listener);
    host_close(local[0]);
    assert(!host_wait(pid_phone)&&!host_wait(pid_aa));
    stop_wire(&w);
    puts("Pinned lwIP TCP + local IPC + independent aa_transport: 40001 / 33003 bytes verified");
    return 0;
}
