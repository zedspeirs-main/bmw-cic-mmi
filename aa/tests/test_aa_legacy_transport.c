#include <assert.h>
#include "../src/libcicaa/aa_legacy_transport.h"
int main(void)
{
    unsigned phase, transport;
    assert(aa_legacy_transport_state(0)==0);
    assert(aa_legacy_transport_state(MMI_EVIDENCE(MMI_CP,MMI_WIFI,MMI_SESSION))==0);
    assert(aa_legacy_transport_state(MMI_EVIDENCE(MMI_AA,MMI_UNKNOWN,MMI_IDLE))==0);
    for (transport=MMI_UNKNOWN;transport<=MMI_WIFI;++transport) {
        for (phase=MMI_WAITING;phase<=MMI_VIDEO;++phase) {
            int expected = phase>=MMI_SESSION ?
                (transport==MMI_USB?3:transport==MMI_WIFI?4:0) :
                (transport==MMI_USB?1:transport==MMI_WIFI?2:5);
            assert(aa_legacy_transport_state(MMI_EVIDENCE(MMI_AA,transport,phase))==expected);
        }
        assert(aa_legacy_transport_state(MMI_EVIDENCE(MMI_AA,transport,MMI_CLOSING))==0);
    }
    return 0;
}
