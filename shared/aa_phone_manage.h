#ifndef AA_PHONE_MANAGE_H
#define AA_PHONE_MANAGE_H
/* Versioned, padding-free ABI. Snapshot: count, mode, selected MAC (6),
 * followed by eight MACs. Never returns link keys. */
#define AA_PHONE_MAX 8
#define AA_PHONE_SIZE 56
#define AA_PHONE_NAME_SIZE 33
#define AA_PHONE_SELECT 1
#define AA_PHONE_AUTO 2
#define AA_PHONE_FORGET 3
#define AA_PHONE_RESET 4 /* explicit all-AA-bonds reset; no address */
#define AA_PHONE_ERROR -1
#define AA_PHONE_BUSY -2
#define AA_PHONE_SELECTED -3
#define AA_PHONE_BONDS AAP_DIR "/radio/bonds211"
#define AA_PHONE_LOCK AAP_DIR "/radio/owner.lock"
#define AA_PHONE_LAUNCH AAP_DIR "/radio/libcicaa.launch32.so"
#define AA_PHONE_HELPER AAP_DIR "/radio/cic_radio_pair_ui32"
#define AA_PHONE_PROVIDER AAP_DIR "/radio/cic_radio_provider32"
#define AA_PHONE_SUPERVISOR AAP_DIR "/radio/cic_radio_supervisor32"
#endif

