#include "../src/plugin/cpl_page_demand.h"
#include <cassert>
#include <cstdio>
int main() {
    CplPageDemand p; p.reset();
    assert(p.event(-1,false,true,true,true,false)==0);
    assert(p.event(2,false,true,true,true,false)==0);
    assert(p.event(0,false,true,true,true,false)==-1);
    // Positive event before async hide -> return based on UI intent, not physical video.
    assert(p.event(1,false,true,true,false,true)==1);
    assert(p.event(1,false,true,true,true,false)==0);
    assert(p.event(0,true,true,true,true,false)==-1 && p.hidden);
    assert(p.event(1,false,true,true,false,true)==0);
    assert(p.event(1,true,true,true,false,true)==1 && !p.hidden);
    unsigned v[16]={0};
    v[11]=8; v[12]=1;
    assert(!p.key(v,0,true,true,false));
    assert(!p.key(v,1u<<11,true,true,false));
    assert(p.key(v,(1u<<11)|(1u<<12),true,true,false));
    v[11]=14; assert(p.key(v,1u<<11,true,true,false));
    v[11]=42; assert(!p.key(v,(1u<<11)|(1u<<12),true,true,false));
    assert(!p.key(v,1u<<11,false,true,false));
    assert(p.event(1,true,false,true,false,true)==0);
    assert(p.event(0,true,true,false,true,false)==0); // initial unarmed
    assert(!mmi_display_command_allowed(4,1));
    assert(!mmi_display_command_allowed(4,5));
    assert(!mmi_display_command_allowed(4,6));
    assert(mmi_display_command_allowed(4,4));
    assert(mmi_display_command_allowed(4,0));
    CplDisplayDemand d; d.reset();
    assert(!d.command(true,false,false));
    assert(d.command(true,true,false)==1);
    assert(d.command(true,true,false)==1); // rejection must not latch
    d.accepted(1); assert(!d.command(true,true,false));
    assert(d.command(false,true,true)==5);
    assert(d.command(false,true,true)==5); // retry if rejected
    d.accepted(5); assert(d.command(true,true,true)==6);
    assert(d.command(true,true,true)==6); // retry if rejected
    d.accepted(6); assert(d.awaiting_show);
    assert(d.closed(true) && d.command(true,true,true)==1);
    d.accepted(1); d.accepted(5); d.accepted(6); d.confirm_show();
    assert(!d.closed(true)); // confirmed foreground failure is not blindly retried
    assert(d.command(false,true,false)==4);
    d.accepted(4); assert(d.command(true,true,false)==1);
    std::puts("CarPlay page evidence, quick return, explicit disconnect, rejected jobs and hidden-close recovery PASS");
}
