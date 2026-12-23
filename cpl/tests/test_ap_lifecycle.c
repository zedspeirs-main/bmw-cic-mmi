/* Host lifecycle test: real controller and MLME, fake USB/radio, network and
 * cryptographic backend. This does not test RF, lwIP or WPA2 cryptography. */
#include "wireless/cp_wireless.h"
#include "wireless/ap_mlme.h"
#include "net/cp_dhcpd.h"
#include "net/cp_net_eth.h"
#include "net/cp_ctrl.h"
#include "bt/bt_stack.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "cp_log.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

struct netif {int dummy;};
struct cp_net_eth {struct netif iface;};
struct cp_dhcpd {struct cp_dhcpd_state state;};
static struct cp_net_eth net;
static struct cp_dhcpd dhcp;
static int hardware, net_live, dhcp_live, fail_at, entropy_calls;
static int unplugged;
enum { F_NONE,F_ENTROPY,F_CAM,F_NET,F_DHCP,F_BSSID };
static int random_bytes(void *u,uint8_t *b,size_t n)
{
    (void)u;
    ++entropy_calls;
    if(fail_at==F_ENTROPY && entropy_calls==2) return -1;
    memset(b,entropy_calls,n); return 0;
}
static int reg_read(struct rtl_usb *u,uint16_t a,uint8_t n,uint32_t *v)
{(void)u;(void)a;(void)n;*v=0;return 0;}
static int reg_write(struct rtl_usb *u,uint16_t a,uint8_t n,uint32_t v)
{(void)u;(void)a;(void)n;(void)v;return 0;}
static int bulk_out(struct rtl_usb *u,int e,const uint8_t *b,size_t n)
{(void)u;(void)e;(void)b;(void)n;return 0;}
static int bulk_in(struct rtl_usb *u,uint8_t *b,size_t n,int ms)
{
    (void)u;(void)b;(void)n;(void)ms;
    struct timespec t={0,1000000}; nanosleep(&t,NULL);
    return __atomic_load_n(&unplugged,__ATOMIC_RELAXED)?-1:0;
}
static struct rtl_usb usb={.reg_read=reg_read,.reg_write=reg_write,.bulk_out=bulk_out,.bulk_in=bulk_in};
int rtl8821c_init_dir(struct rtl8821c_dev *d,struct rtl_usb *u,const char *fw)
{
    assert(fw && !hardware); hardware=1; d->usb=u;
    if(fail_at!=F_BSSID) {d->efuse.mac[0]=2;d->efuse.mac[5]=7;} return 0;
}
void rtl8821c_deinit(struct rtl8821c_dev *d) {assert(hardware);hardware=0;d->usb=NULL;}
int rtl8821c_start_ap(struct rtl8821c_dev *d,const uint8_t b[6],uint8_t ch,uint8_t bw)
{assert(b[0]==2&&ch==36&&bw==20);d->ap_running=1;return 0;}
int rtl8821c_set_beacon(struct rtl8821c_dev *d,const uint8_t *b,size_t n,uint8_t t)
{(void)d;(void)b;(void)t;assert(n>24);return 0;}
int rtl8821c_update_beacon(struct rtl8821c_dev *d,const uint8_t *b,size_t n,uint8_t t)
{return rtl8821c_set_beacon(d,b,n,t);}
int rtl8821c_cam_set_key(struct rtl8821c_dev *d,uint8_t i,uint8_t k,int g,const uint8_t a[6],const uint8_t key[16])
{(void)d;(void)i;(void)k;(void)g;(void)a;(void)key;return fail_at==F_CAM?-1:0;}
int rtl8821c_cam_clear_key(struct rtl8821c_dev *d,uint8_t i){(void)d;(void)i;return 0;}
int rtl8821c_sta_ra_init(struct rtl8821c_dev *d,uint8_t m,uint8_t b,int v,int s)
{(void)d;(void)m;(void)b;(void)v;(void)s;return 0;}
int rtl8821c_sta_media_status(struct rtl8821c_dev *d,uint8_t m,int c){(void)d;(void)m;(void)c;return 0;}
int rtl8821c_send_rssi_monitor(struct rtl8821c_dev *d,uint8_t m,uint8_t r){(void)d;(void)m;(void)r;return 0;}
int rtl8821c_tx_frame(struct rtl8821c_dev *d,const struct rtl8821c_tx_meta *m,const uint8_t *f,size_t n)
{(void)d;(void)m;(void)f;(void)n;return 0;}
void rtl8821c_log_state(struct rtl8821c_dev *d){(void)d;}
void rtl8821c_log_tx_queues(struct rtl8821c_dev *d,const char *why){(void)d;(void)why;}
int rtl8821c_parse_rx_desc(const uint8_t *b,size_t n,struct rtl8821c_rx_info *i,size_t *p,size_t *o)
{(void)b;(void)n;(void)i;(void)p;(void)o;return -1;}
void rtl8821c_handle_c2h(struct rtl8821c_dev *d,const uint8_t *b,size_t n){(void)d;(void)b;(void)n;}

struct cp_net_eth *cp_net_eth_start(const struct cp_net_eth_cfg *c)
{
    assert(c->ipv4[0]==10&&c->ipv4[3]==1&&c->no_default_route&&c->netmask[3]==0);
    if(fail_at==F_NET)return NULL;
    assert(!net_live);net_live=1;return &net;
}
void cp_net_eth_stop(struct cp_net_eth *e){assert(e==&net&&net_live&&!dhcp_live);net_live=0;}
void cp_net_eth_rx(struct cp_net_eth *e,const uint8_t *b,size_t n){(void)e;(void)b;(void)n;}
void cp_net_eth_counters(const struct cp_net_eth *e,struct cp_net_eth_counters *c){(void)e;memset(c,0,sizeof *c);}
struct netif *cp_net_eth_netif(struct cp_net_eth *e){return &e->iface;}
const char *cp_net_eth_ipv4_text(const struct cp_net_eth *e){(void)e;return "10.77.8.1";}
const char *cp_net_eth_ipv6_text(const struct cp_net_eth *e){(void)e;return "fe80::1";}
void cp_net_eth_ipv6(const struct cp_net_eth *e,uint8_t b[16]){(void)e;memset(b,0,16);}
struct cp_dhcpd *cp_dhcpd_start(struct netif *n,const struct cp_dhcpd_cfg *c)
{
    assert(n==&net.iface&&net_live&&c->require_peer&&c->server_ip[0]==10&&c->client_ip[3]==2);
    if(fail_at==F_DHCP)return NULL;
    assert(!dhcp_live);dhcp_live=1;memset(&dhcp,0,sizeof dhcp);return &dhcp;
}
void cp_dhcpd_stop(struct cp_dhcpd *d){assert(d==&dhcp&&dhcp_live);dhcp_live=0;}
void cp_dhcpd_set_peer(struct cp_dhcpd *d,const uint8_t p[6]){(void)d;(void)p;}
int cp_dhcpd_leased(const struct cp_dhcpd *d){(void)d;return 0;}

#define UNEXPECTED() assert(!"CarPlay-specific or legacy RNG function called")
struct cp_mdns *cp_mdns_start(struct netif *n,const struct cp_mdns_cfg *c){(void)n;(void)c;UNEXPECTED();return NULL;}
void cp_mdns_announce(struct cp_mdns *m){(void)m;UNEXPECTED();}
void cp_mdns_browse_ctrl(struct cp_mdns *m){(void)m;UNEXPECTED();}
void cp_mdns_stop(struct cp_mdns *m){(void)m;UNEXPECTED();}
struct cp_ctrl *cp_ctrl_start(const struct cp_ctrl_cfg *c){(void)c;UNEXPECTED();return NULL;}
void cp_ctrl_joined(struct cp_ctrl *c){(void)c;UNEXPECTED();}
void cp_ctrl_left(struct cp_ctrl *c){(void)c;UNEXPECTED();}
void cp_ctrl_found(struct cp_ctrl *c,const struct cp_mdns_ctrl *m){(void)c;(void)m;UNEXPECTED();}
void cp_ctrl_stop(struct cp_ctrl *c){(void)c;UNEXPECTED();}
struct bt_stack *bt_stack_start(struct bt_hci_usb *u,const struct bt_stack_cfg *c){(void)u;(void)c;UNEXPECTED();return NULL;}
void bt_stack_stop(struct bt_stack *b){(void)b;UNEXPECTED();}
const char *bt_stack_mac(const struct bt_stack *b){(void)b;UNEXPECTED();return "";}
int bt_stack_page_bonded(struct bt_stack *b,int force){(void)b;(void)force;UNEXPECTED();return -1;}
void bt_stack_drop_link(struct bt_stack *b){(void)b;UNEXPECTED();}
void bt_stack_mark_manual_disconnect(struct bt_stack *b,const char *m){(void)b;(void)m;UNEXPECTED();}
void bt_stack_clear_manual_disconnect(struct bt_stack *b){(void)b;UNEXPECTED();}
void mbedtls_entropy_init(mbedtls_entropy_context *c){(void)c;}
void mbedtls_entropy_free(mbedtls_entropy_context *c){(void)c;}
int mbedtls_entropy_func(void *c,unsigned char *b,size_t n){(void)c;(void)b;(void)n;UNEXPECTED();return -1;}
void mbedtls_ctr_drbg_init(mbedtls_ctr_drbg_context *c){(void)c;}
void mbedtls_ctr_drbg_free(mbedtls_ctr_drbg_context *c){(void)c;}
int mbedtls_ctr_drbg_random(void *c,unsigned char *b,size_t n){(void)c;(void)b;(void)n;UNEXPECTED();return -1;}
int mbedtls_ctr_drbg_seed(mbedtls_ctr_drbg_context *c,int (*f)(void *,unsigned char *,size_t),void *u,const unsigned char *b,size_t n)
{(void)c;(void)f;(void)u;(void)b;(void)n;UNEXPECTED();return -1;}

/* Crypto fakes, exclusively for controller/MLME lifecycle testing. */
int ap_wpa2_pbkdf2_pmk(const char *p,const char *s,uint8_t b[32])
{assert(strlen(p)==24&&s[0]);memset(b,0xab,32);return 0;}
void ap_wpa2_init(struct ap_wpa2 *w,const uint8_t b[6],const uint8_t p[32],const uint8_t g[16])
{memcpy(w->bssid,b,6);memcpy(w->pmk,p,32);memcpy(w->gtk,g,16);w->gtk_key_idx=1;}
void ap_wpa2_reset(struct ap_wpa2 *w){w->state=WPA2_IDLE;}
size_t ap_wpa2_build_rsn_ie(uint8_t b[24]){b[0]=48;b[1]=0;return 2;}
static unsigned m1_count;
static int fake_auth_now, fail_ptk;
size_t ap_wpa2_start(struct ap_wpa2 *w,const uint8_t a[6],const uint8_t n[32],uint8_t *o,size_t cap)
{(void)w;(void)a;(void)n;(void)o;(void)cap;++m1_count;return 0;}
int ap_wpa2_handle_eapol(struct ap_wpa2 *w,const uint8_t *b,size_t n,uint8_t *o,size_t cap,int *a)
{(void)w;(void)b;(void)n;(void)o;(void)cap;*a=fake_auth_now;return 0;}

static int nonce_fail(void *u,uint8_t *b,size_t n){(void)u;(void)b;(void)n;return -1;}
static int nonce_ok(void *u,uint8_t *b,size_t n){(void)u;memset(b,7,n);return 0;}
static int cam_ok(void *u,uint8_t i,uint8_t k,int g,const uint8_t a[6],const uint8_t key[16])
{(void)u;(void)k;(void)g;(void)a;(void)key;return i==4&&fail_ptk?-1:0;}
static void test_nonce(void)
{
    struct ap_mlme ap;
    struct ap_mlme_cfg c={.bssid={2,0,0,0,0,7},.ssid="CIC",.channel=36,.bw_mhz=20};
    struct ap_mlme_ops ops={.cam_set_key=cam_ok,.rand_bytes_checked=nonce_fail};
    assert(!ap_mlme_init_checked(&ap,&c,&ops));
    uint8_t f[28]={0};
    memcpy(f+4,c.bssid,6); const uint8_t sta[]={2,1,2,3,4,5};
    memcpy(f+10,sta,6); memcpy(f+16,c.bssid,6);
    ap_mlme_rx_80211(&ap,f,sizeof f,NULL,100);
    assert(!ap.sta_assoc && !m1_count);
    ap.ops.rand_bytes_checked=nonce_ok;
    ap_mlme_rx_80211(&ap,f,sizeof f,NULL,101);
    assert(ap.sta_assoc && m1_count==1);
    /* Fake cryptographic success, but hardware PTK install fails. */
    uint8_t eapol[32]={0x08,0x01};
    memcpy(eapol+4,c.bssid,6); memcpy(eapol+10,sta,6); memcpy(eapol+16,c.bssid,6);
    const uint8_t llc[]={0xaa,0xaa,3,0,0,0,0x88,0x8e};
    memcpy(eapol+24,llc,sizeof llc);
    fake_auth_now=1; fail_ptk=1;
    ap_mlme_rx_80211(&ap,eapol,sizeof eapol,NULL,102);
    assert(!ap.sta_assoc && !ap.sta_authorized);
    fake_auth_now=fail_ptk=0;
    ap_mlme_free(&ap);
}

int main(void)
{
    cp_log_threshold=CP_LOG_OFF;
    struct cp_wireless_ap_cfg c={.profile={"BMW-CIC-AA",{10,77,8},0},.fw_dir="/test/fw",.random=random_bytes};
    for(fail_at=F_ENTROPY;fail_at<=F_BSSID;++fail_at) {
        entropy_calls=0;
        assert(!cp_wireless_start_ap(&usb,&c));
        assert(!hardware&&!net_live&&!dhcp_live);
    }
    fail_at=F_NONE;entropy_calls=0;
    struct cp_wireless *w=cp_wireless_start_ap(&usb,&c);
    assert(w&&hardware&&net_live&&dhcp_live&&entropy_calls==2);
    assert(!strcmp(cp_wireless_ssid(w),"BMW-CIC-AA")&&strlen(cp_wireless_passphrase(w))==24);
    assert(cp_wireless_ap_netif(w)==&net.iface&&cp_wireless_ap_alive(w));
    __atomic_store_n(&unplugged,1,__ATOMIC_RELAXED);
    for(unsigned i=0;i<1000&&cp_wireless_ap_alive(w);++i){struct timespec t={0,1000000};nanosleep(&t,NULL);}
    assert(!cp_wireless_ap_alive(w)&&!cp_wireless_ap_netif(w));
    cp_wireless_stop(w); assert(!hardware&&!net_live&&!dhcp_live);
    test_nonce();
    puts("AP-only lifecycle, rollback, unplug and checked nonce tests passed");
    return 0;
}
