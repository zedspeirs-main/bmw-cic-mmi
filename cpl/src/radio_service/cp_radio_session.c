#include "cp_radio_session.h"
#include "cp_projection_listener.h"
#include "cp_local_byte_io.h"
#include "bt_pair_store.h"
#if BT_PAIR_MAX_SAVED != BT_SAVED_SERVICE_MAX
#error Saved peer capacity mismatch
#endif
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>

struct cp_radio_session {
    pthread_mutex_t lock; /* callbacks never acquire a radio lock */
    struct cp_wireless *ap;
    struct bt_stack *bt;
    struct cp_projection_listener *listener;
    struct cp_projection_conn *conn;
    struct cp_local_byte_io local;
    struct cp_byte_io local_io;
    struct cp_byte_bridge bridge;
    struct cp_stream *stream;
    cp_ap_random_fn random;
    void *random_user;
    uint8_t wifi_peer[6], client_ip[4];
    char bt_peer[18];
    char saved_peer[BT_PAIR_MAX_SAVED][18];
    int saved_count;
    int fd, revoked, sta, bt_live, exposed, ephemeral_wifi, wifi_bound;
    unsigned port, admission_ms, idle_ms, stall_ms;
    uint32_t started;
    enum cp_radio_phase phase;
    enum cp_radio_failure failure;
};
static int mac_valid(const uint8_t *m)
{
    unsigned i; int nonzero = 0;
    for (i = 0; i < 6; ++i) nonzero |= m[i];
    return nonzero && !(m[0] & 1);
}
static int random_bytes(void *u, uint8_t *out, size_t n)
{
    struct cp_radio_session *s = u;
    return s->random(s->random_user, out, n);
}
static void sta_up(void *u, const uint8_t mac[6])
{
    struct cp_radio_session *s = u;
    pthread_mutex_lock(&s->lock);
    if (!s->exposed || !s->bt_live || !mac_valid(mac)) s->revoked = 1;
    else if (s->ephemeral_wifi && !s->wifi_bound && !s->revoked) {
        memcpy(s->wifi_peer,mac,6);s->wifi_bound=1;s->sta=1;
    } else if (memcmp(mac,s->wifi_peer,6)) s->revoked=1;
    else if (!s->revoked) s->sta=1;
    pthread_mutex_unlock(&s->lock);
}
static void sta_down(void *u, const uint8_t mac[6], int why)
{
    struct cp_radio_session *s = u;
    (void)why;
    pthread_mutex_lock(&s->lock);
    if (!memcmp(mac, s->wifi_peer, 6) && s->sta) {
        s->sta = 0; s->revoked = 1;
    }
    pthread_mutex_unlock(&s->lock);
}
static int peer_allowed(struct cp_radio_session *s,const char *mac)
{
    int i;
    if(!mac)return 0;
    if(!s->saved_count)return !strcmp(mac,s->bt_peer);
    for(i=0;i<s->saved_count;i++)if(!strcmp(mac,s->saved_peer[i]))return 1;
    return 0;
}
static void bt_up(void *u, struct cp_stream *stream, const char *mac)
{
    struct cp_radio_session *s = u;
    pthread_mutex_lock(&s->lock);
    if (!stream || !stream->read || !stream->write || !mac ||
        !peer_allowed(s,mac) || s->stream) s->revoked = 1;
    else { snprintf(s->bt_peer,sizeof s->bt_peer,"%s",mac); s->stream = stream; s->bt_live = 1; }
    pthread_mutex_unlock(&s->lock);
}
static void bt_down(void *u, const char *mac)
{
    struct cp_radio_session *s = u;
    (void)mac;
    pthread_mutex_lock(&s->lock);
    s->bt_live = 0; s->revoked = 1;
    pthread_mutex_unlock(&s->lock);
}
static int guard(void *u)
{
    struct cp_radio_session *s = u;
    int ok;
    if (!cp_wireless_ap_alive(s->ap)) return 0;
    pthread_mutex_lock(&s->lock);
    ok = !s->revoked && s->bt_live && s->sta &&
        (s->phase == CP_RADIO_WAIT_TCP || s->phase == CP_RADIO_PROJECTING);
    pthread_mutex_unlock(&s->lock);
    return ok;
}
static int authorize(void *u, const uint8_t ip[4])
{
    struct cp_radio_session *s = u;
    return !memcmp(ip,s->client_ip,4) && guard(s);
}
static void release(struct cp_radio_session *s)
{
    cp_byte_bridge_clear(&s->bridge);
    if (s->conn) { cp_projection_conn_close(s->conn); s->conn = NULL; }
    if (s->listener) { cp_projection_listener_close(s->listener); s->listener = NULL; }
    if (s->fd >= 0) { close(s->fd); s->fd = -1; }
    if (s->bt) { bt_stack_stop(s->bt); s->bt = NULL; }
    if (s->ap) { cp_wireless_stop(s->ap); s->ap = NULL; }
    s->stream = NULL;
}
static int end(struct cp_radio_session *s, enum cp_radio_failure why)
{
    s->phase = CP_RADIO_ENDED; s->failure = why;
    release(s);
    return -1;
}
struct cp_radio_session *cp_radio_start(struct rtl_usb *wifi, struct bt_hci_usb *bt,
                     const struct cp_radio_cfg *c, int fd, uint32_t now)
{
    struct cp_radio_session *s;
    struct cp_wireless_ap_cfg ap;
    struct bt_stack_cfg b;
    uint8_t peers[BT_PAIR_MAX_SAVED][6];int count=0,i;
    if (!wifi || !bt || !c || !c->ap.random || !c->bt.local_name ||
        !c->bt.state_dir || (c->ephemeral_wifi!=0&&c->ephemeral_wifi!=1) ||
        (!c->ephemeral_wifi && !mac_valid(c->wifi_peer)) ||
        /* BR/EDR BD_ADDR is not an Ethernet multicast address. */
        !memcmp(c->bt_peer,"\0\0\0\0\0\0",6) ||
        !memcmp(c->bt_peer,"\xff\xff\xff\xff\xff\xff",6) ||
        !bt_sdp_service_valid(&c->service) ||
        !c->port || c->port > 65535 || !c->admission_ms ||
        c->admission_ms > 120000 || !c->idle_ms || c->idle_ms > 3600000 ||
        !c->stall_ms || c->stall_ms > 60000) return NULL;
    if(c->ephemeral_wifi){
        uint8_t selected[6];
        int mode=bt_pair_store_target(c->bt.state_dir,selected);
        if(mode<0||memcmp(selected,c->bt_peer,6)||(mode==1&&c->saved_bt))return NULL;
    }
    if(c->saved_bt){
        if(!c->ephemeral_wifi||(count=bt_pair_store_peers(c->bt.state_dir,peers))<=0)return NULL;
    }
    s = calloc(1,sizeof(*s));
    if (!s) return NULL;
    s->fd = -1;
    if (pthread_mutex_init(&s->lock,NULL)) { free(s); return NULL; }
    if (cp_local_byte_io_attach(&s->local,fd,&s->local_io)) goto fail;
    s->random = c->ap.random; s->random_user = c->ap.user;
    s->port = c->port; s->admission_ms = c->admission_ms;
    s->idle_ms = c->idle_ms; s->stall_ms = c->stall_ms; s->started = now;
    memcpy(s->wifi_peer,c->wifi_peer,6);
    s->ephemeral_wifi=c->ephemeral_wifi; s->wifi_bound=!c->ephemeral_wifi;
    memcpy(s->client_ip,c->ap.profile.subnet,3); s->client_ip[3] = 2;
    snprintf(s->bt_peer,sizeof(s->bt_peer),"%02X:%02X:%02X:%02X:%02X:%02X",
             c->bt_peer[0],c->bt_peer[1],c->bt_peer[2],c->bt_peer[3],c->bt_peer[4],c->bt_peer[5]);
    s->saved_count=count;
    for(i=0;i<count;i++)snprintf(s->saved_peer[i],18,"%02X:%02X:%02X:%02X:%02X:%02X",
        peers[i][0],peers[i][1],peers[i][2],peers[i][3],peers[i][4],peers[i][5]);
    ap = c->ap; ap.user = s; ap.random = random_bytes;
    ap.on_sta_authorized = sta_up; ap.on_sta_disconnected = sta_down;
    s->ap = cp_wireless_start_ap(wifi,&ap);
    if (!s->ap) goto fail;
    s->listener = cp_projection_listener_open(cp_wireless_ap_netif(s->ap),
                    s->client_ip,s->port,authorize,s);
    if (!s->listener) goto fail;
    b = c->bt; b.user = s; b.on_rfcomm_ready = bt_up; b.on_rfcomm_closed = bt_down;
    b.approved_count=(unsigned)count;
    for(i=0;i<count;i++)memcpy(b.approved_peers[i],peers[i],6);
    s->bt = bt_stack_start_service(bt,&b,&c->service,c->bt_peer);
    if (!s->bt) goto fail;
    s->fd = fd;
    return s;
fail:
    release(s); pthread_mutex_destroy(&s->lock); free(s); return NULL;
}
static int check(struct cp_radio_session *s, uint32_t now)
{
    int revoked;
    if (!s || s->phase == CP_RADIO_ENDED) return -1;
    if (!cp_wireless_ap_alive(s->ap)) return end(s,CP_RADIO_AP_LOST);
    pthread_mutex_lock(&s->lock);
    revoked = s->revoked;
    pthread_mutex_unlock(&s->lock);
    if (revoked) return end(s,CP_RADIO_REVOKED);
    if (s->phase != CP_RADIO_PROJECTING && now-s->started >= s->admission_ms)
        return end(s,CP_RADIO_TIMEOUT);
    return 0;
}
int cp_radio_take_handoff(struct cp_radio_session *s, struct cp_radio_handoff *h, uint32_t now)
{
    int ready;
    if (!h || check(s,now) || s->phase != CP_RADIO_WAIT_BT) return -1;
    pthread_mutex_lock(&s->lock);
    ready = !s->revoked && s->bt_live && s->stream;
    if (ready) {
        memset(h,0,sizeof(*h));
        s->exposed = 1;
        s->phase = CP_RADIO_BOOTSTRAP;
    }
    pthread_mutex_unlock(&s->lock);
    if (!ready) return 0;
    snprintf(h->ipv4,sizeof(h->ipv4),"%s",cp_wireless_ipv4(s->ap));
    snprintf(h->ssid,sizeof(h->ssid),"%s",cp_wireless_ssid(s->ap));
    snprintf(h->passphrase,sizeof(h->passphrase),"%s",cp_wireless_passphrase(s->ap));
    memcpy(h->bssid,cp_wireless_bssid(s->ap),6);
    h->port = s->port;
    if (check(s,now)) { cp_ap_secure_clear(h,sizeof(*h)); return -1; }
    return 1;
}
int cp_radio_bootstrap_read(struct cp_radio_session *s, uint8_t *buf, unsigned len, uint32_t now)
{
    int rc;
    if (!buf || !len || len > 516 || check(s,now) || s->phase != CP_RADIO_BOOTSTRAP)
        return -1;
    rc = s->stream->read(s->stream,buf,len,50);
    if (rc < 0 || (unsigned)rc > len) return end(s,CP_RADIO_IO);
    return check(s,now) ? -1 : rc;
}
int cp_radio_bootstrap_write(struct cp_radio_session *s, const uint8_t *buf, unsigned len, uint32_t now)
{
    if (!buf || !len || len > 516 || check(s,now) || s->phase != CP_RADIO_BOOTSTRAP)
        return -1;
    if (s->stream->write(s->stream,buf,len)) return end(s,CP_RADIO_IO);
    return check(s,now) ? -1 : (int)len;
}
int cp_radio_confirm(struct cp_radio_session *s, uint32_t now)
{
    if (check(s,now) || s->phase != CP_RADIO_BOOTSTRAP) return -1;
    s->phase = CP_RADIO_WAIT_TCP;
    return 0;
}
int cp_radio_step(struct cp_radio_session *s, uint32_t now)
{
    int rc;
    struct cp_byte_io remote;
    if (check(s,now)) return -1;
    if (s->phase == CP_RADIO_PROJECTING) {
        rc = cp_byte_bridge_step(&s->bridge,now);
        if (rc < 0) return end(s,s->bridge.error == CP_BRIDGE_REVOKED ?
                    CP_RADIO_REVOKED : (s->bridge.error == CP_BRIDGE_IDLE_TIMEOUT ||
                    s->bridge.error == CP_BRIDGE_STALL) ? CP_RADIO_TIMEOUT : CP_RADIO_IO);
        return rc;
    }
    rc = cp_projection_listener_accept(s->listener,&s->conn);
    if (rc == -2 || rc == 0) return 0;
    if (rc != 1 || !guard(s) || cp_projection_conn_io(s->conn,&remote) ||
        cp_byte_bridge_init(&s->bridge,&remote,&s->local_io,guard,s,
                            s->idle_ms,s->stall_ms,now))
        return end(s,CP_RADIO_IO);
    cp_projection_listener_close(s->listener); s->listener = NULL;
    s->phase = CP_RADIO_PROJECTING;
    return 1;
}
enum cp_radio_phase cp_radio_phase(const struct cp_radio_session *s)
{ return s ? s->phase : CP_RADIO_ENDED; }
enum cp_radio_failure cp_radio_failure(const struct cp_radio_session *s)
{ return s ? s->failure : CP_RADIO_CANCELLED; }
void cp_radio_stop(struct cp_radio_session *s)
{
    if (!s) return;
    if (s->phase != CP_RADIO_ENDED) end(s,CP_RADIO_CANCELLED);
    pthread_mutex_destroy(&s->lock); free(s);
}
