/*
 * Generic raw-Ethernet lwIP network interface for the wireless SoftAP
 * (dual-stack IPv4 + IPv6 link-local, with batched RX delivery and optional
 * TCP ACK flushing mirroring cp_net.c).
 */
#ifndef CP_NET_ETH_H
#define CP_NET_ETH_H

#include <stddef.h>
#include <stdint.h>

struct netif;
struct cp_net_eth;

/* Called by lwIP linkoutput (under the core lock, so implementations should
 * queue to a writer thread rather than blocking on USB I/O). Returns 0 on OK. */
typedef int (*cp_net_eth_tx_fn)(void *user, const uint8_t *frame, size_t len);

struct cp_net_eth_cfg {
    uint8_t mac[6];
    uint8_t ipv4[4];    /* e.g. {192, 168, 50, 1} */
    uint8_t netmask[4]; /* e.g. {255, 255, 255, 0} */
    uint16_t mtu;       /* 0 -> 1500 */
    cp_net_eth_tx_fn tx;
    void *tx_user;
    int no_default_route; /* opt-in: do not replace the lwIP default netif */
};

struct cp_net_eth *cp_net_eth_start(const struct cp_net_eth_cfg *cfg);
void cp_net_eth_stop(struct cp_net_eth *e);

/* Hands one received 802.3 Ethernet frame (without FCS) into lwIP.
 * Safe to call from the Wi-Fi RX thread; acquires the lwIP core lock. */
void cp_net_eth_rx(struct cp_net_eth *e, const uint8_t *frame, size_t len);

/* Batched RX for aggregated USB transfers: copies frames into pool pbufs, then
 * delivers the whole batch under one core lock and flushes delayed TCP ACKs. */
void cp_net_eth_rx_batch(struct cp_net_eth *e, const uint8_t *const *frames, const size_t *lens,
                         size_t count);

/* What went through the netif. The TCP ones come from the headers of the frames themselves (per connection, the next
 * sequence number expected), not from lwIP: nothing changes in lwIP or on the wired netif. */
struct cp_net_eth_counters {
    unsigned long rx_frames, rx_dropped, tx_frames, tx_failed;
    unsigned long rx_tcp;        /* TCP segments with data (or SYN/FIN) from the phone */
    unsigned long rx_tcp_ahead;  /* of those, starting past the next byte expected: one before it is missing */
    unsigned long rx_tcp_behind; /* of those, starting before it: the phone sent it again (a gap filled, or a duplicate) */
    unsigned long tx_tcp;        /* TCP segments with data (or SYN/FIN) to the phone */
    unsigned long tx_tcp_again;  /* of those, starting before the highest byte sent: our retransmissions */
};
void cp_net_eth_counters(const struct cp_net_eth *e, struct cp_net_eth_counters *out);

struct netif *cp_net_eth_netif(struct cp_net_eth *e);
void cp_net_eth_ipv6(const struct cp_net_eth *e, uint8_t out[16]);
const char *cp_net_eth_ipv6_text(const struct cp_net_eth *e);
const char *cp_net_eth_ipv4_text(const struct cp_net_eth *e);

#endif
