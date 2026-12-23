#ifndef AA_USB_H
#define AA_USB_H
#include "aa_core.h"
/* 0 = accessory bulk transport ready in *t; <0 = failure (see log) */
int aa_usb_open(aa_log_fn lg, aa_status_fn st, int wait_s, aa_transport_t *t);
void aa_usb_close(void);
#ifdef CICAA_EXPERIMENTAL_RADIO
/* Passive inventory; same sole worker as aa_usb_open/close, never attach.
 * Begin waits for enumeration. Snapshot returns AA_DEVICE_* bit flags,
 * or AA_DEVICE_UNKNOWN on overflow/no connection. Close with aa_usb_close.
 */
int aa_usb_inventory_begin(aa_log_fn lg);
int aa_usb_inventory_snapshot(void);
#endif
#endif
