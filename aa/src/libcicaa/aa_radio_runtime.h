#ifndef AA_RADIO_RUNTIME_H
#define AA_RADIO_RUNTIME_H
#include "aa_radio_projection.h"
#define AA_RADIO_ENTROPY_BYTES 4096u
/* One AA worker. Distinct inherited private AF_UNIX stream descriptors:
 * control, projection, independently supplied strong TLS entropy. Owns all
 * descriptors on entry; closes them on error. No entropy reuse or fallback. */
struct aa_radio_runtime {
    struct aa_radio_projection projection;
    unsigned char entropy[AA_RADIO_ENTROPY_BYTES];
    unsigned used;
    int ready;
};
int aa_radio_runtime_open(struct aa_radio_runtime *,int control,int projection,int entropy,
    unsigned timeout_ms,int (*guard)(void *),void *,aa_transport_t *,enum aa_wl_error *);
int aa_radio_runtime_entropy(struct aa_radio_runtime *,unsigned char *,size_t,size_t *);
void aa_radio_runtime_close(struct aa_radio_runtime *);
#endif
