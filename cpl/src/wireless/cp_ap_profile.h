#ifndef CP_AP_PROFILE_H
#define CP_AP_PROFILE_H
#include <stddef.h>
#include <stdint.h>

/* Generic isolated WPA2 AP configuration, implemented in the radio provider.
 * RNG must provide cryptographically secure bytes, return 0 on success,
 * nonzero on failure; no weak fallback. Callback may run on the RX thread. */
typedef int (*cp_ap_random_fn)(void *user, uint8_t *out, size_t len);
struct cp_ap_profile {
    const char *ssid;        /* printable ASCII, 1..32 bytes */
    uint8_t subnet[3];       /* private IPv4 /24 prefix; AP .1, client .2 */
    uint8_t channel;         /* 36,40,44,48, or 0 for 36; 20 MHz only */
};
struct cp_ap_plan {
    char ssid[33];
    char passphrase[25];    /* generated per session, 120 random bits */
    uint8_t server_ip[4], client_ip[4], netmask[4], channel;
};
/* Returns 0 on success, -1 on invalid config or entropy failure. */
int cp_ap_plan_make(struct cp_ap_plan *, const struct cp_ap_profile *,
                    cp_ap_random_fn, void *user);
void cp_ap_secure_clear(void *ptr, size_t len);
#endif
