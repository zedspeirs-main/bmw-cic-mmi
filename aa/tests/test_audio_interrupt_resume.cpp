#include "../src/plugin/aa_audio_interrupt.h"
#include "../src/plugin/aa_resume.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <climits>

static void row(unsigned char* p,unsigned char id) {
    std::memset(p,0,16); p[0]=id; p[12]=1;
}
int main() {
    unsigned char rows[64];
    row(rows,0x31); row(rows+16,0x42); row(rows+32,0x42); row(rows+48,0x12);
    unsigned short ids[4]; unsigned n=9;
    assert(aa_irt_ids(rows,64,ids,4,&n) && n==3);
    assert(!aa_irt_ids(rows,63,ids,4,&n) && !n);
    assert(!aa_irt_ids(rows,64,ids,1,&n) && !n);
    assert(!aa_irt_ids(rows,64,0,4,&n));
    assert(!aa_irt_ids(rows,64,ids,4,0));
    rows[12]=0; assert(!aa_irt_ids(rows,64,ids,4,&n));
    rows[12]=1; assert(aa_irt_ids(rows,64,ids,4,&n));
    unsigned int aligned[6]={0}; unsigned char* live=(unsigned char*)aligned;
    live[0]=0x31; live[8]=0x12; live[16]=0xc4;
    assert(aa_foreign_irt(live,3,ids,n,1)==0);
    assert(aa_foreign_irt(live,3,ids,n,0)==1);
    live[16]=0x42; assert(aa_foreign_irt(live,3,ids,n,1)==1);
    assert(aa_foreign_irt(live,129,ids,n,1)==-1);
    assert(aa_foreign_irt(0,1,ids,n,1)==-1);
    assert(aa_foreign_irt(live+1,1,ids,n,1)==-1);
    assert(aa_foreign_irt(0,0,ids,n,1)==0);
    AaAudioInterrupt g; g.reset();
    assert(g.observe(-1,0)==-1 && !g.active);
    assert(g.observe(1,10)==1 && g.active);
    assert(g.observe(0,20)==-1);
    assert(g.observe(-1,600)==-1 && g.active);
    assert(g.observe(0,700)==-1);
    assert(g.observe(0,1199)==-1);
    assert(g.observe(0,1200)==0 && !g.active);
    assert(g.observe(1,ULONG_MAX-200)==1);
    assert(g.observe(0,ULONG_MAX-100)==-1);
    assert(g.observe(0,399)==0);
    AaResume r;
    r.begin(); r.audio_hold(); assert(!r.effective()); r.audio_end(); assert(r.effective());
    r.display_started(); r.audio_hold(); assert(r.effective());
    assert(r.focus(0)); assert(!r.effective()); assert(!r.focus(1));
    r.audio_end(); assert(r.effective() && r.returning);
    r.display_started(); r.audio_hold(); assert(r.visibility(0));
    assert(!r.visibility(1)); r.audio_end(); assert(r.effective());
    r.display_started(); r.audio_hold(); assert(r.focus(0));
    assert(!r.focus(1)); assert(!r.focus(0)); r.audio_end();
    assert(!r.effective()); assert(r.focus(1));
    // Visibility-only return while an OEM call still owns the audio:
    // remember the evidence but do not resume until the native owner ends.
    r.display_started(); r.audio_hold(); assert(r.focus(0));
    assert(!r.visibility(1)); assert(!r.effective()); r.audio_end();
    assert(r.effective() && r.returning);
    r.display_started(); r.audio_hold(); assert(r.focus(0));
    assert(!r.visibility(1)); assert(!r.focus(0)); r.audio_end();
    assert(!r.effective()); assert(r.visibility(1));
    r.display_started(); r.audio_hold(); assert(r.focus(0)); r.audio_end();
    assert(!r.effective()); // no return evidence
    r.begin(); r.display_started(); r.audio_hold(); r.native_hold();
    r.native_end(true); assert(!r.effective()); r.audio_end(); assert(r.effective());
    r.display_started(); r.native_hold(); r.audio_hold(); r.audio_end();
    assert(!r.effective()); r.native_end(true); assert(r.effective());
    r.display_started(); r.audio_hold(); r.native_hold(); r.native_end(false);
    r.audio_end(); assert(!r.effective());
    r.begin(); r.display_started(); r.audio_hold(); r.focus(0); r.focus(1);
    r.cancel(); r.audio_end(); assert(!r.effective());
    r.begin(); r.display_started(); r.audio_hold(); r.focus(0);
    r.manual_request(0); assert(r.audio_blocked && !r.effective());
    r.audio_end(); assert(r.effective() && r.returning);
    r.display_started(); r.native_hold(); r.manual_request(0);
    assert(r.native_blocked && !r.effective());
    r.native_end(true); assert(r.effective());
    r.display_started(); r.audio_hold(); r.manual_request(1); assert(r.effective());
    r.audio_end(); assert(r.effective());
    std::puts("AA IRT parsing, foreign speech, debounce, wrap, focus/visibility, parking overlap and cancellation PASS");
}
