#include "../src/plugin/aa_resume.h"
#include <assert.h>

static AaResume fresh() { AaResume r = {}; r.begin(); r.display_started(); return r; }

static void duplicate_and_unknown_focus() {
    AaResume r = fresh();
    assert(!r.focus(1) && !r.focus(-1) && r.desired);
    assert(r.focus(0) && !r.desired);
    assert(!r.focus(0) && !r.focus(-1) && !r.desired);
    assert(r.focus(1) && r.desired && r.returning);
    assert(!r.focus(1) && r.desired);
}
static void visibility_with_focus_suppressed() {
    AaResume r = fresh();
    assert(r.visibility(0) && !r.desired && r.hidden);
    assert(!r.focus(1) && !r.desired); // no reopening behind PDC
    assert(!r.key() && !r.desired);
    assert(!r.visibility(0) && !r.desired);
    assert(r.visibility(1) && r.desired && r.returning);
    assert(!r.visibility(1) && r.desired);
}
static void focus_loss_then_visibility() {
    AaResume r = fresh();
    assert(r.focus(0));
    assert(!r.visibility(1)); // duplicate visible, not evidence of return
    assert(!r.desired);
    assert(!r.visibility(0) && r.hidden);
    assert(r.visibility(1) && r.desired);
}
static void deliberate_exit_and_key_fallback() {
    AaResume r = fresh();
    assert(r.focus(0));
    assert(!r.focus(-1) && !r.desired);
    assert(r.key() && r.desired);
    r.cancel();
    assert(!r.focus(1) && !r.visibility(1) && !r.key() && !r.desired);
    r.begin();
    assert(r.desired && !r.armed && !r.returning);
    assert(!r.focus(0)); // TerminalUI not opened yet
    r.display_started();
    assert(r.focus(0) && !r.desired);
}
static void rejected_start_after_quick_return() {
    AaResume r = fresh();
    AaDisplayDemand d = {0, 0, 0};
    assert(d.command(r.desired, 0) == 0);
    assert(d.command(r.desired, 1) == 1); d.accepted(1);
    assert(r.focus(0));
    assert(d.command(r.desired, 1) == 4); d.accepted(4);
    assert(r.focus(1));
    // The old native worker is still closing, so the first start is rejected.
    assert(d.command(r.desired, 1) == 1);
    assert(d.command(r.desired, 1) == 1); // next poll must retry the rejected start
    d.accepted(1);
    assert(d.command(r.desired, 1) == 0);
    r.display_started();
    assert(!r.returning && r.desired);
}
static void retry_rejected_stop_and_no_projection() {
    AaDisplayDemand d = {1, 1, 0};
    assert(d.command(0, 0) == 4);
    assert(d.command(0, 0) == 4); // stop request failed, try again
    d.accepted(4);
    assert(d.command(0, 1) == 0); // phone exited projection
    assert(d.command(1, 0) == 0); // no video configuration yet
}
static void explicit_connect_retries_failed_start() {
    AaDisplayDemand d = {1, 1, 0};
    assert(!d.manual_retry(1, 0) && d.requested); // still starting/closing
    assert(d.manual_retry(1, 1) && d.requested); // already visible
    assert(d.manual_retry(0, 0) && !d.requested); // failed; retry eligible
    assert(d.command(1, 1) == 1);
}
static void queued_start_is_not_displayed() {
    AaDisplayDemand d = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        assert(d.command(1, 1) == 1);
        d.accepted(1);
        assert(!d.retry_failed(0, 0));
        assert(d.retry_failed(1, 0) == (i < 2));
    }
    assert(d.requested && !d.retry_failed(1, 0));
    d.accepted(4);
    assert(d.command(1, 1) == 1);
    d.accepted(1);
    assert(!d.retry_failed(1, 1));
    assert(!d.retry_failed(1, 0)); // never force reopen after actual display
}
int main() {
    queued_start_is_not_displayed();
    duplicate_and_unknown_focus();
    visibility_with_focus_suppressed();
    focus_loss_then_visibility();
    deliberate_exit_and_key_fallback();
    rejected_start_after_quick_return();
    retry_rejected_stop_and_no_projection();
    explicit_connect_retries_failed_start();
}
