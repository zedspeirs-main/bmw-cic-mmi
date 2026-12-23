#ifndef AA_WL_BOOTSTRAP_H
#define AA_WL_BOOTSTRAP_H
#include <stdint.h>

/* Experimental legacy Android Auto Wi-Fi handoff over a paired RFCOMM
 * stream. No pairing, socket creation, AP or transport ownership here. */
#define AA_WL_SERVICE_UUID "4de17a00-52cb-11e6-bdf4-0800200c9a66"
#define AA_WL_MAX_PAYLOAD 512
enum aa_wl_phase {
    AA_WL_IDLE, AA_WL_WAIT_INFO, AA_WL_WAIT_START, AA_WL_WAIT_CONNECT,
    AA_WL_READY, AA_WL_FAILED
};
enum aa_wl_error {
    AA_WL_OK, AA_WL_CONFIG, AA_WL_UNAUTHORIZED, AA_WL_TIMEOUT,
    AA_WL_IO, AA_WL_FRAME, AA_WL_PHONE_REJECTED, AA_WL_SEQUENCE
};
struct aa_wl_config {
    const char *ipv4;          /* AP's private IPv4 address, not the phone's */
    unsigned port;             /* already listening projection endpoint */
    const char *ssid;          /* printable ASCII, 1..32 bytes */
    const char *passphrase;    /* WPA2 PSK, printable ASCII, 8..63 bytes */
    unsigned char bssid[6];    /* actual AP MAC address, network byte order */
    int peer_authorized;       /* confirmed by caller; never inferred from data */
    int ap_ready;              /* secured AP and projection listener ready */
    unsigned timeout_ms;       /* total bootstrap deadline, 1..120000 */
};
/* Callback returns the exact byte count on success, or <0 on failure; a short send is fatal. */
typedef int (*aa_wl_send_fn)(void *, const unsigned char *, unsigned);
struct aa_wl_bootstrap {
    enum aa_wl_phase phase;
    enum aa_wl_error error;
    uint32_t started_ms, timeout_ms;
    aa_wl_send_fn send;
    void *user;
    unsigned char rx[4 + AA_WL_MAX_PAYLOAD];
    unsigned used, expected, repeats;
    unsigned char credentials[4 + AA_WL_MAX_PAYLOAD];
    unsigned credentials_len;
};
/* Zero-initialize or clear context before first use. now_ms is monotonic
 * milliseconds modulo 2^32. No IO outside the caller's send callback.
 * Return -1 on fatal, 0 while pending, 1 only after both phone status
 * confirmations. AA_WL_READY is NOT proof of a real TCP or GAL session. */
int aa_wl_begin(struct aa_wl_bootstrap *, const struct aa_wl_config *,
                aa_wl_send_fn, void *, uint32_t now_ms);
int aa_wl_feed(struct aa_wl_bootstrap *, const unsigned char *, unsigned,
               uint32_t now_ms);
int aa_wl_tick(struct aa_wl_bootstrap *, uint32_t now_ms);
void aa_wl_clear(struct aa_wl_bootstrap *);
#endif
