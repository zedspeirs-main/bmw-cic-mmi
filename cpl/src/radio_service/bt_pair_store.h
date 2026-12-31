#ifndef BT_PAIR_STORE_H
#define BT_PAIR_STORE_H
#include "bt_pairing.h"
#define BT_PAIR_MAX_SAVED 8
/* Owner-private canonical bond file. All writers must hold radio lock.
 * First enrollment remains no-replace; explicit enrollment adds or refreshes
 * one authenticated phone atomically without deleting others. */
int bt_pair_store_new(const char *,const struct bt_pair_bond *);
int bt_pair_store_enroll(const char *,const struct bt_pair_bond *);
int bt_pair_store_peers(const char *,uint8_t peers[BT_PAIR_MAX_SAVED][6]);
int bt_pair_store_count(const char *); /* zero missing, negative invalid */
int bt_pair_store_peer(const char *,uint8_t peer[6]); /* most recently enrolled */
/* Preference and device management; exact authenticated address, no key output.
 * All operations which change state require exclusive radio ownership. */
int bt_pair_store_parse_peer(const char *,uint8_t peer[6]);
int bt_pair_store_preference(const char *,uint8_t peer[6]); /* 0 auto, 1 selected, -1 bad */
int bt_pair_store_target(const char *,uint8_t peer[6]); /* same, but auto yields first saved */
int bt_pair_store_set_preference(const char *,const uint8_t peer[6]); /* NULL = auto */
int bt_pair_store_forget(const char *,const uint8_t peer[6]); /* selected/stale metadata cleared automatically */
/* Explicit AA reset: exact private bond/selector files only; may recover
 * malformed contents. Never follows symlinks or recursively clears a dir. */
int bt_pair_store_reset(const char *);
int bt_pair_store_name(const char *,const uint8_t peer[6],char name[BT_PAIR_NAME_SIZE]);
int bt_pair_store_set_name(const char *,const uint8_t peer[6],const char *name);
#endif

