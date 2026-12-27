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
#endif
