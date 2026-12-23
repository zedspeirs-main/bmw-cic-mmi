/* Generic provider-side TCP stream. Never mix OS sockets and lwIP sockets in
 * this translation unit: their fd namespaces and sockaddr layouts differ. */
#include "cp_projection_listener.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "lwip/netif.h"
#include "lwip/sockets.h"
#include "lwip/tcpip.h"

struct cp_projection_listener {
    int fd;
    struct ifreq iface;
    struct sockaddr_in local;
    uint8_t client_ip[4];
    cp_projection_authorize_fn authorize;
    void *user;
};
struct cp_projection_conn { int fd; };

static int private_prefix(const uint8_t ip[4])
{
    return ip[0] == 10 || (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31) ||
           (ip[0] == 192 && ip[1] == 168);
}
static int nonblocking(int fd)
{
    int on = 1;
    return lwip_ioctl(fd, FIONBIO, &on);
}
static int pin_interface(int fd, const struct ifreq *iface)
{
    return lwip_setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, iface, sizeof *iface);
}

struct cp_projection_listener *cp_projection_listener_open(struct netif *n,
                const uint8_t client_ip[4], unsigned port, cp_projection_authorize_fn authorize, void *user)
{
    struct cp_projection_listener *l;
    uint8_t server[4];
    int ok;
    if (!n || !client_ip || !port || port > 65535 || !authorize)
        return NULL;
    l = calloc(1, sizeof *l);
    if (!l) return NULL;
    l->fd = -1;
    LOCK_TCPIP_CORE();
    server[0] = ip4_addr1(netif_ip4_addr(n));
    server[1] = ip4_addr2(netif_ip4_addr(n));
    server[2] = ip4_addr3(netif_ip4_addr(n));
    server[3] = ip4_addr4(netif_ip4_addr(n));
    ok = netif_is_up(n) && netif_is_link_up(n) &&
         netif_get_by_index(netif_get_index(n)) == n &&
         netif_index_to_name(netif_get_index(n), l->iface.ifr_name) != NULL &&
         ip4_addr1(netif_ip4_netmask(n)) == 255 && ip4_addr2(netif_ip4_netmask(n)) == 255 &&
         ip4_addr3(netif_ip4_netmask(n)) == 255 && ip4_addr4(netif_ip4_netmask(n)) == 0;
    UNLOCK_TCPIP_CORE();
    if (!ok || !private_prefix(server) || server[3] != 1 ||
        memcmp(server, client_ip, 3) || client_ip[3] != 2)
        goto fail;
    l->local.sin_len = sizeof l->local;
    l->local.sin_family = AF_INET;
    l->local.sin_port = lwip_htons((uint16_t)port);
    /* Bytes in network order; no host endian conversion needed. */
    memcpy(&l->local.sin_addr.s_addr, server, 4);
    memcpy(l->client_ip, client_ip, 4);
    l->authorize = authorize; l->user = user;
    l->fd = lwip_socket(AF_INET, SOCK_STREAM, 0);
    if (l->fd < 0 || pin_interface(l->fd, &l->iface) != 0 ||
        nonblocking(l->fd) != 0 ||
        lwip_bind(l->fd, (struct sockaddr *)&l->local, sizeof l->local) != 0 ||
        lwip_listen(l->fd, 1) != 0)
        goto fail;
    return l;
fail:
    cp_projection_listener_close(l);
    return NULL;
}

int cp_projection_listener_accept(struct cp_projection_listener *l, struct cp_projection_conn **out)
{
    struct sockaddr_in peer, local;
    socklen_t len = sizeof peer, local_len = sizeof local;
    struct cp_projection_conn *c;
    int fd, on = 1;
    if (!out) return -1;
    *out = NULL;
    if (!l || l->fd < 0) return -1;
    memset(&peer, 0, sizeof peer);
    memset(&local, 0, sizeof local);
    fd = lwip_accept(l->fd, (struct sockaddr *)&peer, &len);
    if (fd < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) return 0;
        return -1;
    }
    if (len < sizeof peer || peer.sin_family != AF_INET ||
        memcmp(&peer.sin_addr.s_addr, l->client_ip, 4) != 0 ||
        lwip_getsockname(fd, (struct sockaddr *)&local, &local_len) != 0 ||
        local_len < sizeof local || local.sin_family != AF_INET ||
        local.sin_port != l->local.sin_port || local.sin_addr.s_addr != l->local.sin_addr.s_addr ||
        l->authorize(l->user, l->client_ip) <= 0) {
        lwip_close(fd);
        return -2;
    }
    if (pin_interface(fd, &l->iface) != 0 || nonblocking(fd) != 0 ||
        lwip_setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on) != 0) {
        lwip_close(fd);
        return -1;
    }
    c = malloc(sizeof *c);
    if (!c) { lwip_close(fd); return -1; }
    c->fd = fd;
    /* One shot: no other TCP session can replace the accepted stream. */
    if (lwip_close(l->fd) != 0) {
        free(c); lwip_close(fd); return -1;
    }
    l->fd = -1;
    *out = c;
    return 1;
}

void cp_projection_listener_close(struct cp_projection_listener *l)
{
    if (!l) return;
    if (l->fd >= 0) lwip_close(l->fd);
    free(l);
}

static int projection_read(void *opaque, unsigned char *buf, unsigned n)
{
    struct cp_projection_conn *c = opaque;
    int rc = (int)lwip_recv(c->fd, buf, n, MSG_DONTWAIT);
    if (rc > 0) return rc;
    if (rc < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
    return -1;
}
static int projection_write(void *opaque, const unsigned char *buf, unsigned n)
{
    struct cp_projection_conn *c = opaque;
    int rc = (int)lwip_send(c->fd, buf, n, MSG_DONTWAIT);
    if (rc > 0) return rc;
    if (rc < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
    return -1;
}
int cp_projection_conn_io(struct cp_projection_conn *c, struct cp_byte_io *io)
{
    if (!c || !io || c->fd < 0) return -1;
    io->user = c; io->read = projection_read; io->write = projection_write;
    return 0;
}
void cp_projection_conn_close(struct cp_projection_conn *c)
{
    if (!c) return;
    lwip_close(c->fd);
    free(c);
}
