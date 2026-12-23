#ifndef BT_PAIR_STORE_H
#define BT_PAIR_STORE_H
#include "bt_pairing.h"
/* Atomic first enrollment only. Dedicated preexisting owner-private directory;
 * never overwrite legacy or existing bonds. Writes existing service format. */
int bt_pair_store_new(const char *state_dir,const struct bt_pair_bond *);
/* Reads only a canonical single authenticated bond in an owner-private file. */
int bt_pair_store_peer(const char *state_dir,uint8_t peer[6]);
#endif
