#include "../src/plugin/aa_resume.h"
#include "../src/plugin/aa_native_overlay.h"
#include <cassert>
#include <cstdio>
#include <climits>

static void apply(AaResume& r, int event)
{
    if(event==AA_OVERLAY_ENTER) r.native_hold();
    if(event==AA_OVERLAY_RETURN || event==AA_OVERLAY_LEAVE) r.native_end(event==AA_OVERLAY_RETURN);
}
static void sample(AaResume& r,AaNativeOverlay& o,int app,bool showing,unsigned long ms,int expected)
{
    int ev=o.observe(app,showing,ms); assert(ev==expected); apply(r,ev);
}
int main()
{
    AaResume r; AaNativeOverlay o;
    // PDC/reverse, repeated focus and hidden messages, return to Connect page.
    for(int parking=11;parking<=13;++parking) {
        r.begin(); r.display_started(); o.reset();
        sample(r,o,7,true,1000,AA_OVERLAY_NONE);
        assert(r.focus(0)); assert(!r.effective());
        sample(r,o,parking,false,1100,AA_OVERLAY_ENTER);
        assert(r.native_blocked && !r.effective());
        assert(!r.focus(1)); assert(!r.visibility(0)); assert(!r.key());
        sample(r,o,7,false,1200,AA_OVERLAY_NONE);
        sample(r,o,-1,false,1800,AA_OVERLAY_NONE); // unknown is not confirmation
        sample(r,o,7,false,1900,AA_OVERLAY_NONE);
        sample(r,o,7,false,2399,AA_OVERLAY_NONE);
        sample(r,o,7,false,2400,AA_OVERLAY_RETURN);
        assert(r.effective() && !r.hidden && !r.native_blocked);
        assert(o.take_close_retry()); assert(!o.take_close_retry());
    }
    // Change to a different application during parking: never force AA back.
    r.begin(); r.display_started(); o.reset();
    sample(r,o,7,true,100,AA_OVERLAY_NONE);
    sample(r,o,12,true,200,AA_OVERLAY_ENTER);
    sample(r,o,9,false,300,AA_OVERLAY_NONE);
    sample(r,o,9,false,800,AA_OVERLAY_LEAVE);
    assert(!r.effective() && !r.native_blocked); assert(!o.take_close_retry());
    // Stale focus loss from a deliberate visit to another page.
    r.begin(); r.display_started(); o.reset();
    sample(r,o,7,true,100,AA_OVERLAY_NONE);
    assert(r.focus(0));
    sample(r,o,12,false,1500,AA_OVERLAY_ENTER);
    sample(r,o,7,false,1600,AA_OVERLAY_NONE);
    sample(r,o,7,false,2100,AA_OVERLAY_LEAVE);
    assert(!r.effective());
    // Disconnect cancels the return, even if a stale positive event exists.
    r.begin(); r.display_started(); o.reset();
    sample(r,o,7,true,100,AA_OVERLAY_NONE);
    sample(r,o,11,true,200,AA_OVERLAY_ENTER);
    r.cancel(); o.reset();
    assert(!r.focus(1) && !r.visibility(1) && !r.key() && !r.effective());
    // Connection began while native parking view was already open.
    r.begin(); o.reset();
    sample(r,o,11,false,100,AA_OVERLAY_ENTER);
    assert(!r.effective());
    sample(r,o,7,false,200,AA_OVERLAY_NONE);
    sample(r,o,7,false,700,AA_OVERLAY_LEAVE);
    assert(r.effective()); // initial requested display was not canceled
    // A native app reappearance resets the clear interval.
    r.begin(); r.display_started(); o.reset();
    sample(r,o,7,true,100,AA_OVERLAY_NONE);
    sample(r,o,13,true,200,AA_OVERLAY_ENTER);
    sample(r,o,7,false,300,AA_OVERLAY_NONE);
    sample(r,o,13,false,700,AA_OVERLAY_NONE);
    sample(r,o,7,false,800,AA_OVERLAY_NONE);
    sample(r,o,7,false,1300,AA_OVERLAY_RETURN);
    assert(r.effective());
    // A second parking event before the pending display has restarted.
    sample(r,o,12,false,1400,AA_OVERLAY_ENTER);
    assert(!r.effective());
    sample(r,o,7,false,1500,AA_OVERLAY_NONE);
    sample(r,o,7,false,2000,AA_OVERLAY_RETURN);
    assert(r.effective());
    // Unsynchronized app changes while display ownership is stale cannot
    // replace the captured origin.
    r.begin(); r.display_started(); o.reset();
    sample(r,o,7,true,100,AA_OVERLAY_NONE);
    sample(r,o,9,true,200,AA_OVERLAY_NONE);
    sample(r,o,12,true,300,AA_OVERLAY_ENTER);
    sample(r,o,9,false,400,AA_OVERLAY_NONE);
    sample(r,o,9,false,900,AA_OVERLAY_LEAVE);
    assert(!r.effective());
    // A native video layer may outlive the app switch; no return yet.
    r.begin(); r.display_started(); o.reset();
    sample(r,o,7,true,100,AA_OVERLAY_NONE);
    sample(r,o,11,true,200,AA_OVERLAY_ENTER);
    assert(o.observe(7,false,300,true)==AA_OVERLAY_NONE);
    assert(o.observe(7,false,900,true)==AA_OVERLAY_NONE && o.active);
    sample(r,o,7,false,1000,AA_OVERLAY_NONE);
    sample(r,o,7,false,1499,AA_OVERLAY_NONE);
    sample(r,o,7,false,1500,AA_OVERLAY_RETURN);
    assert(r.effective());
    // Generic native focus/visibility events (no assumptions on app IDs).
    r.begin(); r.display_started();
    assert(r.visibility(0)); assert(!r.focus(1)); assert(!r.effective());
    assert(r.visibility(1)); assert(r.effective()); assert(!r.focus(-1));
    // A native popup may return via visibility only, after focus loss
    // without an intervening visibility=0. No timeout or app ID guess.
    r.begin(); r.display_started();
    assert(r.focus(0)); assert(!r.hidden && !r.effective());
    assert(!r.visibility(-1)); assert(!r.effective());
    assert(r.visibility(1)); assert(r.effective() && r.returning);
    assert(!r.visibility(1)); // duplicate must not restart
    r.display_started(); assert(!r.visibility(1));
    // Known parking still blocks even a positive visibility callback.
    r.native_hold(); assert(!r.visibility(1)); assert(!r.effective());
    r.native_end(true); assert(r.effective());
    r.display_started(); assert(r.focus(0)); r.cancel();
    assert(!r.visibility(1) && !r.effective());
    // Clock wrap, important on SH4's 32-bit unsigned long.
    r.begin(); r.display_started(); o.reset();
    sample(r,o,7,true,ULONG_MAX-1000,AA_OVERLAY_NONE);
    sample(r,o,11,true,ULONG_MAX-600,AA_OVERLAY_ENTER);
    sample(r,o,7,false,ULONG_MAX-100,AA_OVERLAY_NONE);
    sample(r,o,7,false,399,AA_OVERLAY_RETURN);
    assert(r.effective());
    // Display start latch allows manual/confirmed native return after close.
    AaDisplayDemand d={0,0,0};
    assert(d.command(1,1)==1); d.accepted(1);
    assert(!d.manual_retry(1,0)); assert(d.command(0,0)==4);
    d.accepted(4); assert(d.manual_retry(0,0)); assert(d.command(1,1)==1);
    // A native stop/return can happen between two poll samples. The
    // old start was confirmed and the poll never issued command 4.
    AaDisplayDemand rapid={0,0,0};
    unsigned observed=0;
    rapid.accepted(1);
    assert(!rapid.retry_failed(0,1) && rapid.confirmed);
    r.begin(); r.display_started(); r.native_hold();
    assert(!r.effective());
    r.native_end(true); assert(r.effective());
    // Positive demand alone cannot clear the old confirmed start while
    // the worker still owns the previous display.
    assert(rapid.manual_retry(1,1));
    assert(rapid.command(1,1)==0);
    // The independently observed native teardown invalidates this latch.
    assert(rapid.observe_native_stop(1,observed));
    assert(!rapid.requested && !rapid.confirmed && !rapid.attempts);
    assert(rapid.command(0,1)==0); // native owner still blocks demand
    assert(rapid.command(1,0)==0); // no ready video
    assert(rapid.command(1,1)==1); // caller still checks worker ownership
    rapid.accepted(1);
    assert(!rapid.observe_native_stop(1,observed)); // duplicate: preserve budget
    assert(rapid.requested && rapid.attempts==1);
    observed=~0u;
    assert(rapid.observe_native_stop(0,observed)); // generation wraps
    // Generic player failure without a native stop is not a new return.
    rapid.accepted(1);
    assert(!rapid.retry_failed(1,1) && rapid.confirmed);
    assert(!rapid.observe_native_stop(0,observed));
    assert(rapid.command(1,1)==0);
    std::puts("AA native overlay: PDC 11/12/13, delayed return, unknown, different app, disconnect, initial start, wrap, focus, rapid native teardown/return and display latch PASS");
}

