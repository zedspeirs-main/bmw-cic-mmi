#ifndef BT_PAIRING_H
#define BT_PAIRING_H
#include <stdint.h>
#include <stddef.h>
#include "bt/bt_hci_usb.h"
/* Separate one-shot BR/EDR Numeric Comparison enrollment. The worker
 * serves public AA SDP during enrollment, but no RFCOMM projection/AP.
 * State/command callback owned by one worker. */
enum bt_pair_phase { BT_PAIR_IDLE, BT_PAIR_WAIT_PHONE, BT_PAIR_CONNECTING,
    BT_PAIR_NEGOTIATING, BT_PAIR_CONFIRM, BT_PAIR_AUTHORIZING, BT_PAIR_READY, BT_PAIR_FAILED };
struct bt_pair_challenge { uint8_t peer[6]; uint32_t number; }; /* MSB first, six decimal digits */
struct bt_pair_bond { uint8_t peer[6], key[16], type; };
typedef int (*bt_pair_cmd)(void *,uint16_t,const uint8_t *,unsigned);
struct bt_pairing {
    enum bt_pair_phase phase;
    uint32_t start, window, confirm_start, number;
    uint8_t peer_le[6], key[16], key_type;
    uint16_t handle;
    int connected, local_io, remote_io, confirmed, ssp, auth, encrypted, key_seen;
    bt_pair_cmd send;
    void *user;
};
int bt_pair_begin(struct bt_pairing *,bt_pair_cmd,void *,uint32_t now,unsigned window_ms);
void bt_pair_event(struct bt_pairing *,const uint8_t *evt,size_t len,uint32_t now);
void bt_pair_tick(struct bt_pairing *,uint32_t now);
int bt_pair_get_challenge(const struct bt_pairing *,struct bt_pair_challenge *);
int bt_pair_decide(struct bt_pairing *,const struct bt_pair_challenge *,int approve,uint32_t now);
int bt_pair_get_bond(const struct bt_pairing *,struct bt_pair_bond *);
void bt_pair_cancel(struct bt_pairing *);
void bt_pair_clear(void *,size_t);
/* Controller startup, bounded event loop, explicit local approval, teardown.
 * decide: >0 matching locally verified comparison, 0 wait, <0 refuse.
 * Called only during a pending challenge, must not block. cancel >0 stops.
 * No keys persisted here. usb remains owned by caller. */
int bt_pair_run(struct bt_hci_usb *,const char *name,const char *fw_dir,
    unsigned window_ms,int (*decide)(void *,const struct bt_pair_challenge *),
    int (*cancel)(void *),void *,struct bt_pair_bond *);
/* Optional display name, independent of successful authentication. */
#define BT_PAIR_NAME_SIZE 33
int bt_pair_run_named(struct bt_hci_usb *,const char *,const char *,unsigned,
    int (*)(void *,const struct bt_pair_challenge *),int (*)(void *),void *,
    struct bt_pair_bond *,char display[BT_PAIR_NAME_SIZE]);
#endif
