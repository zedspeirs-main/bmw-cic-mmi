#ifndef CIC_RADIO_SEED_H
#define CIC_RADIO_SEED_H
#include <stddef.h>
/* Provision once with 32 bytes from a trusted host CSPRNG. A request
 * succeeds only after the next state is written, fsynced and closed.
 * Never restore a backup of this state or clone it to another CIC. */
int radio_seed_generate(const char *path,unsigned char *out,size_t len);
#endif
