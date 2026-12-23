#include "cp_ap_profile.h"
#include <string.h>

void cp_ap_secure_clear(void *ptr, size_t len)
{
    volatile unsigned char *p = ptr;
    while (len--) *p++ = 0;
}

int cp_ap_plan_make(struct cp_ap_plan *out, const struct cp_ap_profile *p,
                    cp_ap_random_fn random, void *user)
{
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    uint8_t bytes[24];
    unsigned n, i;
    if (!out) return -1;
    cp_ap_secure_clear(out, sizeof *out);
    if (!p || !p->ssid || !random) return -1;
    for (n = 0; n < 33 && p->ssid[n]; ++n) {
        unsigned char c = (unsigned char)p->ssid[n];
        if (c < 32 || c > 126) return -1;
    }
    if (!n || n > 32) return -1;
    if (!(p->subnet[0] == 10 ||
          (p->subnet[0] == 172 && p->subnet[1] >= 16 && p->subnet[1] <= 31) ||
          (p->subnet[0] == 192 && p->subnet[1] == 168)))
        return -1;
    if (p->channel && p->channel != 36 && p->channel != 40 &&
        p->channel != 44 && p->channel != 48)
        return -1;
    if (random(user, bytes, sizeof bytes) != 0) {
        cp_ap_secure_clear(bytes, sizeof bytes);
        return -1;
    }
    memcpy(out->ssid, p->ssid, n);
    for (i = 0; i < sizeof bytes; ++i)
        out->passphrase[i] = alphabet[bytes[i] & 31u];
    cp_ap_secure_clear(bytes, sizeof bytes);
    memcpy(out->server_ip, p->subnet, 3);
    memcpy(out->client_ip, p->subnet, 3);
    out->server_ip[3] = 1;
    out->client_ip[3] = 2;
    memset(out->netmask, 255, 3);
    out->channel = p->channel ? p->channel : 36;
    return 0;
}
