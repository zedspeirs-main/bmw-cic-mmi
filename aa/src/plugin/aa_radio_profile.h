#ifndef AA_RADIO_PROFILE_H
#define AA_RADIO_PROFILE_H
/* Match the tested 0.2.14 installer, not the pre-0.2.12 radio binaries.
 * The launch library itself contains its matching pairing helper path.
 * Deliberately do not migrate or overwrite the old bond store. */
#define AAP_RADIO_ENABLE    AAP_DIR "/radio/backend21.on"
#define AAP_RADIO_READY     AAP_DIR "/radio/ready211.on"
#ifdef AAP_MATCHED_PHONE_MANAGER
#include "../../../shared/aa_phone_manage.h"
#define AAP_RADIO_LAUNCH AA_PHONE_LAUNCH
#define AAP_RADIO_PROVIDER AA_PHONE_PROVIDER
#define AAP_RADIO_SUPERVISOR AA_PHONE_SUPERVISOR
#define AAP_RADIO_BONDS AA_PHONE_BONDS
#else
#define AAP_RADIO_LAUNCH    AAP_DIR "/radio/libcicaa.launch214.so"
#define AAP_RADIO_PROVIDER  AAP_DIR "/radio/cic_radio_provider212"
#define AAP_RADIO_SUPERVISOR AAP_DIR "/radio/cic_radio_supervisor212"
#define AAP_RADIO_BONDS     AAP_DIR "/radio/bonds211"
#endif
#define AAP_RADIO_AUTO_OFF  AAP_DIR "/radio/autoconnect.off"
#define AAP_RADIO_HMI_AUTO  AAP_DIR "/radio/hmi22.auto"
#endif
