#ifndef CP_RADIO_SESSION_H
#define CP_RADIO_SESSION_H
#include "wireless/cp_wireless.h"
#include "bt/bt_stack.h"

struct cp_radio_session;
enum cp_radio_phase {
    CP_RADIO_WAIT_BT, CP_RADIO_BOOTSTRAP, CP_RADIO_WAIT_TCP,
    CP_RADIO_PROJECTING, CP_RADIO_ENDED
};
enum cp_radio_failure {
    CP_RADIO_NONE, CP_RADIO_TIMEOUT, CP_RADIO_REVOKED,
    CP_RADIO_AP_LOST, CP_RADIO_IO, CP_RADIO_CANCELLED
};
struct cp_radio_cfg {
    struct cp_wireless_ap_cfg ap; /* only profile, fw_dir, random, user used */
    struct bt_stack_cfg bt;       /* only local_name, fw_dir, state_dir used */
    struct bt_sdp_service service;
    uint8_t bt_peer[6], wifi_peer[6]; /* strict mode: independently pre-approved */
    int saved_bt; /* all explicitly enrolled peers, one authenticated session */
    int ephemeral_wifi; /* opt-in: bind first WPA2-authenticated fresh-PSK holder; not identity proof */
    unsigned port, admission_ms, idle_ms, stall_ms;
};
struct cp_radio_handoff {
    char ipv4[16], ssid[33], passphrase[64];
    uint8_t bssid[6];
    unsigned port;
};
/* One worker owns all public operations. Radio callbacks are synchronized.
 * Exclusively borrowed USBs; projection_fd is preconnected trusted AF_UNIX.
 * Ownership of fd transfers only on successful start (attach may change socket
 * flags even on failure). Caller must not use it
 * thereafter. Stop before closing USBs. Each session is single-use.
 * now_ms is monotonic, modulo 2^32; step periodically even before handoff.
 * No vehicle controls, phone pairing, IPC server, or AA protocol here. */
struct cp_radio_session *cp_radio_start(struct rtl_usb *, struct bt_hci_usb *,
                 const struct cp_radio_cfg *, int projection_fd, uint32_t now_ms);
/* On first authenticated RFCOMM notification: copy credentials once and
 * transition to BOOTSTRAP. 0 not ready; -1 invalid/terminal. The caller must
 * erase the snapshot after sending via its trusted bootstrap process. */
int cp_radio_take_handoff(struct cp_radio_session *, struct cp_radio_handoff *, uint32_t);
/* Provider-side bounded RFCOMM IO; only during BOOTSTRAP. Read waits at
 * most 50 ms; write uses the stack's own bounded credit waits. Never use
 * these from callbacks or another worker, and step again after each call. */
int cp_radio_bootstrap_read(struct cp_radio_session *, uint8_t *, unsigned, uint32_t);
int cp_radio_bootstrap_write(struct cp_radio_session *, const uint8_t *, unsigned, uint32_t);
/* Only a trusted local bootstrap controller may confirm actual protocol
 * success; cannot be called from radio callbacks or remote TCP input. */
int cp_radio_confirm(struct cp_radio_session *, uint32_t);
int cp_radio_step(struct cp_radio_session *, uint32_t);
enum cp_radio_phase cp_radio_phase(const struct cp_radio_session *);
enum cp_radio_failure cp_radio_failure(const struct cp_radio_session *);
/* Stop/cancel and free; caller must already have erased handoff credentials. */
void cp_radio_stop(struct cp_radio_session *);
#endif
