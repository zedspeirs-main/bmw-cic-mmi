/* Standalone radio-only network core. No NCM or memory-mapped CIC timing. */
#include "cp_net.h"
#include "lwip/sys.h"
#include "lwip/tcpip.h"
#include "lwip/priv/tcp_priv.h"
#include "lwip/inet_chksum.h"
#include <pthread.h>

int cp_net_quick_ack = CP_NET_ACK_TRANSFER;
static pthread_once_t init_once = PTHREAD_ONCE_INIT;
static int init_status = -1;
static void ready(void *arg) { sys_sem_signal((sys_sem_t *)arg); }
static void start(void)
{
    sys_sem_t sem;
    if (sys_sem_new(&sem,0) != ERR_OK) return;
    tcpip_init(ready,&sem);
    sys_arch_sem_wait(&sem,0);
    sys_sem_free(&sem);
    init_status = 0;
}
int cp_net_init(void)
{
    if (pthread_once(&init_once,start)) return -1;
    return init_status;
}
void cp_net_ack_hook(struct tcp_pcb *pcb)
{
    /* Ethernet path already flushes delayed ACKs after batch input.
     * Do not apply NCM-specific counters or transfer flags here. */
    if (cp_net_quick_ack == CP_NET_ACK_EACH) tcp_set_flags(pcb,TF_ACK_DELAY);
}
u16_t lwip_standard_chksum(const void *p,int n);
u16_t cp_lwip_chksum(const void *p,int n)
{
    return lwip_standard_chksum(p,n);
}
