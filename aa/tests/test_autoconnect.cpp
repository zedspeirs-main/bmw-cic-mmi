#include "../src/plugin/aa_autoconnect.h"
#include "../src/plugin/aa_legacy_transport_status.h"
#define AAP_DIR "/mnt/hbdebug/aap"
#include "../src/plugin/aa_radio_profile.h"
#include <cassert>
#include <climits>
#include <cstring>
#include <cstdio>

int main() {
    unsigned cases=0;
    for(unsigned flags=0;flags<128;++flags) {
        bool native=flags&1,paired=flags&2,compat=flags&4,gate=flags&8,
             off=flags&16,legacy=flags&32,handoff=flags&64;
        bool enabled=aa_auto_enabled(paired,off,legacy);
        assert(enabled==(paired?!off:legacy));
        bool expected=!(native&&compat&&!paired&&!gate) && (enabled||(paired&&handoff));
        assert(aa_auto_admitted(native,paired,compat,gate,enabled,handoff)==expected);
        ++cases;
    }
    AaAutoSchedule r; r.reset(100);
    assert(!r.due(2099)); assert(r.due(2100)); // first start
    assert(!r.due(2349)); assert(r.due(2350)); // rejected executor retry
    r.queued(2350); assert(!r.due(4349)); assert(r.due(4350));
    r.queued(4350); assert(!r.due(4351)); assert(r.due(6350));
    r.reset(ULONG_MAX-1000); assert(!r.due(998)); assert(r.due(999));
    r.queued(999); assert(!r.due(2998)); assert(r.due(2999));
    assert(!std::strcmp(aa_214_human_result("Wireless bootstrap failed (4) G=0/0"),"Wireless connection failed"));
    assert(!std::strcmp(aa_214_human_result("Wireless cleanup failed"),"Wireless cleanup failed"));
    assert(!std::strcmp(aa_214_human_result(""),""));
    assert(!aa_214_transport_status(0)); assert(!aa_214_transport_status(6));
    assert(!aa_214_transport_status(-1));
    assert(!std::strcmp(aa_214_transport_status(1),"Connecting USB"));
    assert(!std::strcmp(aa_214_transport_status(2),"Connecting wireless"));
    assert(!std::strcmp(aa_214_transport_status(3),"Connected USB"));
    assert(!std::strcmp(aa_214_transport_status(4),"Connected wireless"));
    assert(!std::strcmp(aa_214_transport_status(5),"Selecting connection"));
    assert(!std::strcmp(AAP_RADIO_READY,AAP_DIR "/radio/ready211.on"));
    assert(!std::strcmp(AAP_RADIO_LAUNCH,AAP_DIR "/radio/libcicaa.launch214.so"));
    assert(!std::strcmp(AAP_RADIO_PROVIDER,AAP_DIR "/radio/cic_radio_provider212"));
    assert(!std::strcmp(AAP_RADIO_SUPERVISOR,AAP_DIR "/radio/cic_radio_supervisor212"));
    assert(!std::strcmp(AAP_RADIO_BONDS,AAP_DIR "/radio/bonds211"));
    std::printf("AA autoconnect: %u policy cases, scheduling, wrap, 0.2.14 profile and status PASS\n",cases);
}
