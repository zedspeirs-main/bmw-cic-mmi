/*
 * Minimal single-client DHCPv4 server for the wireless CarPlay SoftAP.
 *
 * Assigns a fixed client IPv4 address (e.g. 192.168.50.2) with subnet mask
 * 255.255.255.0 and NO default router or DNS options so iOS keeps cellular
 * data active while connected to the CarPlay Wi-Fi network.
 *
 * Pure packet logic (cp_dhcpd_process) is exposed separately from the lwIP
 * UDP PCB binding (cp_dhcpd_start/stop) for unit testing.
 */
#ifndef CP_DHCPD_H
#define CP_DHCPD_H

#include <stddef.h>
#include <stdint.h>

struct netif;
struct cp_dhcpd;

struct cp_dhcpd_cfg {
    uint8_t server_ip[4]; /* e.g. {192, 168, 50, 1} */
    uint8_t client_ip[4]; /* e.g. {192, 168, 50, 2} */
    uint8_t netmask[4];   /* e.g. {255, 255, 255, 0} */
    uint32_t lease_sec;   /* 0 -> 86400 */
    int require_peer;     /* opt-in: only the current WPA2-authorized STA */
};

struct cp_dhcpd_state {
    struct cp_dhcpd_cfg cfg;
    uint8_t leased_mac[6];
    int has_lease;
    uint8_t peer_mac[6];
    int has_peer;
};

void cp_dhcpd_state_init(struct cp_dhcpd_state *st, const struct cp_dhcpd_cfg *cfg);

/* Updates the authorized Wi-Fi station and invalidates the previous lease.
 * NULL clears authorization. MAC is the Wi-Fi association MAC (not BT MAC). */
void cp_dhcpd_state_set_peer(struct cp_dhcpd_state *st, const uint8_t peer[6]);
/* Same operation on the live server, acquires lwIP core lock. */
void cp_dhcpd_set_peer(struct cp_dhcpd *d, const uint8_t peer[6]);

/* Processes one BOOTP/DHCP request payload (UDP port 67).
 * Returns reply length (> 0) written into out (capacity >= 576), 0 if ignored.
 * Sets *broadcast to 1 if reply should be sent to 255.255.255.255:68, else 0
 * (unicast to client_ip:68). */
size_t cp_dhcpd_process(struct cp_dhcpd_state *st, const uint8_t *req, size_t req_len,
                        uint8_t *out, size_t out_cap, int *broadcast);

/* Starts the DHCP server on lwIP UDP port 67 bound to netif. Returns NULL on error. */
struct cp_dhcpd *cp_dhcpd_start(struct netif *netif, const struct cp_dhcpd_cfg *cfg);
void cp_dhcpd_stop(struct cp_dhcpd *d);
/* Whether a phone holds the lease (an ACK went out). */
int cp_dhcpd_leased(const struct cp_dhcpd *d);

#endif
