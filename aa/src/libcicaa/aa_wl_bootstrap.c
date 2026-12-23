/* Original wire-format implementation; distributed under aa/LICENSE.md.
 * Format observations are documented in docs/wireless-aa.md. */
#include "aa_wl_bootstrap.h"

enum { MSG_START = 1, MSG_INFO_REQUEST = 2, MSG_INFO = 3,
       MSG_CONNECT_STATUS = 6, MSG_START_RESPONSE = 7 };

static void wipe(void *p, unsigned n)
{
    volatile unsigned char *b = p;
    while (n--) *b++ = 0;
}
void aa_wl_clear(struct aa_wl_bootstrap *b)
{
    if (b) wipe(b, sizeof *b);
}
static int fail(struct aa_wl_bootstrap *b, enum aa_wl_error code)
{
    wipe(b->credentials, sizeof b->credentials);
    wipe(b->rx, sizeof b->rx);
    b->credentials_len = b->used = b->expected = 0;
    b->phase = AA_WL_FAILED; b->error = code;
    return -1;
}
static unsigned ascii_len(const char *s, unsigned limit)
{
    unsigned n = 0;
    if (!s) return 0;
    while (n <= limit && s[n]) {
        unsigned char c = (unsigned char)s[n++];
        if (c < 32 || c > 126) return 0;
    }
    return n <= limit ? n : 0;
}
static int private_ipv4(const char *s)
{
    unsigned octets[4], i, n, digits;
    if (!s) return 0;
    for (i = 0; i < 4; ++i) {
        n = digits = 0;
        if (*s == '0' && s[1] >= '0' && s[1] <= '9') return 0;
        while (*s >= '0' && *s <= '9') {
            if (++digits > 3) return 0;
            n = n * 10 + (unsigned)(*s++ - '0');
        }
        if (!digits || n > 255) return 0;
        octets[i] = n;
        if (i < 3 && *s++ != '.') return 0;
    }
    return !*s && octets[3] != 0 && octets[3] != 255 &&
           (octets[0] == 10 ||
            (octets[0] == 172 && octets[1] >= 16 && octets[1] <= 31) ||
            (octets[0] == 192 && octets[1] == 168));
}
static int mac_valid(const unsigned char *mac)
{
    unsigned i, nonzero = 0;
    for (i = 0; i < 6; ++i) nonzero |= mac[i];
    return nonzero && !(mac[0] & 1);
}
/* All outbound field sizes fit under AA_WL_MAX_PAYLOAD after validation. */
static void varint(unsigned char *out, unsigned *n, unsigned value)
{
    do {
        unsigned char c = (unsigned char)(value & 127u);
        value >>= 7;
        out[(*n)++] = (unsigned char)(c | (value ? 128u : 0u));
    } while (value);
}
static void field_text(unsigned char *out, unsigned *n, unsigned field,
                       const char *s, unsigned len)
{
    unsigned i;
    varint(out, n, (field << 3) | 2);
    varint(out, n, len);
    for (i = 0; i < len; ++i) out[(*n)++] = (unsigned char)s[i];
}
static void field_num(unsigned char *out, unsigned *n, unsigned field, unsigned value)
{
    varint(out, n, field << 3); varint(out, n, value);
}
static void header(unsigned char *out, unsigned n, unsigned id)
{
    unsigned payload = n - 4;
    out[0] = (unsigned char)(payload >> 8); out[1] = (unsigned char)payload;
    out[2] = (unsigned char)(id >> 8); out[3] = (unsigned char)id;
}
static int send_all(struct aa_wl_bootstrap *b, const unsigned char *p, unsigned n)
{
    return b->send(b->user, p, n) == (int)n ? 0 : fail(b, AA_WL_IO);
}
int aa_wl_begin(struct aa_wl_bootstrap *b, const struct aa_wl_config *c,
                aa_wl_send_fn send, void *user, uint32_t now)
{
    unsigned char start[64];
    char mac[18];
    static const char hex[] = "0123456789ABCDEF";
    unsigned sn, pn, ipn, i, n;
    if (!b) return -1;
    aa_wl_clear(b);
    if (!c || !send || !c->ap_ready || !c->timeout_ms || c->timeout_ms > 120000 ||
        !c->port || c->port > 65535 || !private_ipv4(c->ipv4) ||
        !mac_valid(c->bssid)) return fail(b, AA_WL_CONFIG);
    if (!c->peer_authorized) return fail(b, AA_WL_UNAUTHORIZED);
    sn = ascii_len(c->ssid, 32); pn = ascii_len(c->passphrase, 63);
    ipn = ascii_len(c->ipv4, 15);
    if (!sn || pn < 8 || !ipn) return fail(b, AA_WL_CONFIG);
    b->send = send; b->user = user; b->started_ms = now; b->timeout_ms = c->timeout_ms;
    for (i = 0; i < 6; ++i) {
        mac[3*i] = hex[c->bssid[i] >> 4]; mac[3*i+1] = hex[c->bssid[i] & 15];
        mac[3*i+2] = i == 5 ? 0 : ':';
    }
    n = 4;
    field_text(b->credentials, &n, 1, c->ssid, sn);
    field_text(b->credentials, &n, 2, c->passphrase, pn);
    field_text(b->credentials, &n, 3, mac, 17);
    field_num(b->credentials, &n, 4, 8); /* WPA2_PERSONAL */
    field_num(b->credentials, &n, 5, 1); /* dynamic AP */
    header(b->credentials, n, MSG_INFO); b->credentials_len = n;
    n = 4;
    field_text(start, &n, 1, c->ipv4, ipn);
    field_num(start, &n, 2, c->port);
    header(start, n, MSG_START);
    b->phase = AA_WL_WAIT_INFO;
    return send_all(b, start, n);
}

/* Strict, bounded protobuf reader. The status can be a signed protobuf
 * int32; a sign-extended 10-byte value is accepted as nonzero failure. */
/* Keep only the low 32 bits and an overflow flag. This also handles a
 * sign-extended int32 status without pulling 64-bit shift helpers into SH4. */
static int get_var(const unsigned char *p, unsigned size, unsigned *pos,
                   uint32_t *v, int *high)
{
    unsigned i;
    *v = 0; *high = 0;
    for (i = 0; i < 10 && *pos < size; ++i) {
        unsigned c = p[(*pos)++], bits = c & 127u;
        if (i == 9 && c > 1) return -1;
        if (i < 4) *v |= (uint32_t)bits << (7*i);
        else if (i == 4) { *v |= (uint32_t)(bits & 15u) << 28; if (bits > 15u) *high = 1; }
        else if (bits) *high = 1;
        if (!(c & 128u)) return 0;
    }
    return -1;
}
static int protobuf_status(const unsigned char *p, unsigned n, unsigned wanted,
                           int *status)
{
    unsigned pos = 0, found = 0;
    uint32_t key, val;
    int high;
    while (pos < n) {
        unsigned field, wire, skip;
        if (get_var(p, n, &pos, &key, &high) < 0 || !key || high) return -1;
        field = (unsigned)(key >> 3); wire = (unsigned)(key & 7);
        if (!field) return -1;
        if (field == wanted && (wire != 0 || found)) return -1;
        if (wire == 0) {
            if (get_var(p, n, &pos, &val, &high) < 0) return -1;
            if (field == wanted) { *status = val != 0 || high; found = 1; }
            continue;
        }
        if (wire == 1) skip = 8;
        else if (wire == 5) skip = 4;
        else if (wire == 2) {
            if (get_var(p, n, &pos, &val, &high) < 0 || high || val > n - pos) return -1;
            skip = (unsigned)val;
        } else return -1;
        if (skip > n - pos) return -1;
        pos += skip;
    }
    return found ? 0 : -1;
}
int aa_wl_tick(struct aa_wl_bootstrap *b, uint32_t now)
{
    if (!b || b->phase == AA_WL_FAILED || b->phase == AA_WL_IDLE) return -1;
    if (b->phase == AA_WL_READY) return 1;
    if ((uint32_t)(now - b->started_ms) >= b->timeout_ms) return fail(b, AA_WL_TIMEOUT);
    return 0;
}
static int handle(struct aa_wl_bootstrap *b)
{
    unsigned id = ((unsigned)b->rx[2] << 8) | b->rx[3];
    int status;
    if (id == MSG_INFO_REQUEST &&
        (b->phase == AA_WL_WAIT_INFO || b->phase == AA_WL_WAIT_START)) {
        if (++b->repeats > 3) return fail(b, AA_WL_SEQUENCE);
        if (send_all(b, b->credentials, b->credentials_len) < 0) return -1;
        b->phase = AA_WL_WAIT_START; return 0;
    }
    if (b->phase == AA_WL_WAIT_START && id == MSG_START_RESPONSE) {
        if (protobuf_status(b->rx+4, b->expected-4, 3, &status) < 0) return fail(b, AA_WL_FRAME);
        if (status) return fail(b, AA_WL_PHONE_REJECTED);
        wipe(b->credentials, sizeof b->credentials); b->credentials_len = 0;
        b->phase = AA_WL_WAIT_CONNECT; return 0;
    }
    if (b->phase == AA_WL_WAIT_CONNECT && id == MSG_CONNECT_STATUS) {
        if (protobuf_status(b->rx+4, b->expected-4, 1, &status) < 0) return fail(b, AA_WL_FRAME);
        if (status) return fail(b, AA_WL_PHONE_REJECTED);
        b->phase = AA_WL_READY; return 1;
    }
    return fail(b, AA_WL_SEQUENCE);
}
int aa_wl_feed(struct aa_wl_bootstrap *b, const unsigned char *data,
               unsigned n, uint32_t now)
{
    unsigned i, payload;
    int rc = aa_wl_tick(b, now);
    if (rc) return rc;
    if (!data && n) return fail(b, AA_WL_FRAME);
    for (i = 0; i < n; ++i) {
        b->rx[b->used++] = data[i];
        if (b->used == 4) {
            payload = ((unsigned)b->rx[0] << 8) | b->rx[1];
            if (payload > AA_WL_MAX_PAYLOAD) return fail(b, AA_WL_FRAME);
            b->expected = payload + 4;
        }
        if (b->used == b->expected) {
            rc = handle(b);
            wipe(b->rx, b->used); b->used = b->expected = 0;
            if (rc > 0 && i + 1 < n) return fail(b, AA_WL_SEQUENCE);
            if (rc) return rc;
        }
    }
    return 0;
}
