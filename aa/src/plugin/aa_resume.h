#ifndef CIC_AA_RESUME_H
#define CIC_AA_RESUME_H
#include "../../../shared/projection_page_evidence.h"

/* HMI-thread-owned policy; aggregate, no static constructor.
 * Explicit focus (parameter 4) and visibility (parameter 23) are separate.
 * Unknown/duplicate notifications never toggle display demand. */
struct AaResume {
    int desired, interrupted, hidden, armed, returning, cancelled, native_blocked, audio_blocked, audio_return;
    void begin() {
        desired = 1; interrupted = hidden = armed = returning = cancelled = native_blocked = audio_blocked = audio_return = 0;
    }
    void cancel() {
        desired = 0; interrupted = hidden = armed = returning = native_blocked = audio_blocked = audio_return = 0; cancelled = 1;
    }
    /* Manual Connect is demand, not permission to override an active native
     * audio/parking owner. Preserve the observed interruption across clicks. */
    void manual_request(int displayed) {
        if (native_blocked) return;
        desired = 1; interrupted = hidden = cancelled = audio_return = 0;
        armed = displayed != 0;
        returning = !displayed;
    }
    void display_started() {
        if (desired && !cancelled) { armed = 1; returning = 0; }
    }
    bool pause() {
        if (!armed || cancelled || !desired) return false;
        desired = 0; interrupted = 1; returning = 0; return true;
    }
    bool resume() {
        if (!armed || cancelled || hidden || native_blocked || audio_blocked || !interrupted) return false;
        desired = 1; interrupted = 0; returning = 1; return true;
    }
    bool focus(int gained) {
        if (!armed || cancelled || !mmi_page_value(gained)) return false;
        if (!gained) { audio_return = 0; return pause(); }
        if (audio_blocked && interrupted && mmi_page_focus_return(gained,hidden) && !native_blocked) audio_return = 1;
        return resume();
    }
    bool visibility(int visible) {
        if (!armed || cancelled || !mmi_page_value(visible)) return false;
        if (!visible) { hidden = 1; audio_return = 0; return pause(); }
        /* A transient native popup can suspend TerminalUI focus without
         * sending visibility=0. Its later explicit visibility=1 is still
         * positive page evidence, even when hidden was never set.
         * resume() requires a preceding interruption and rejects parking,
         * audio ownership and Disconnect. A duplicate on a running page
         * therefore does nothing. */
        hidden = 0;
        if (audio_blocked && interrupted && !native_blocked) audio_return = 1;
        return resume();
    }
    /* Let an already visible projection remain visible during a sound-only
     * interruption, but defer new/returning display requests. */
    bool effective() const {
        return desired && !cancelled && !native_blocked && (!audio_blocked || (armed && !returning));
    }
    void audio_hold() { audio_blocked = 1; audio_return = 0; }
    void audio_end() {
        audio_blocked = 0;
        if(audio_return) resume();
        audio_return = 0;
    }
    void native_hold() { native_blocked = 1; audio_return = 0; pause(); }
    void native_end(bool same_app) {
        native_blocked = 0;
        /* A verified return to the original application can land on its
         * Connect page rather than TerminalUI. This is the one exception
         * to the explicit hidden flag; never use a timeout alone. */
        if (same_app && interrupted && !cancelled) {
            hidden = 0;
            if(audio_blocked) audio_return = 1;
            else resume();
        }
    }
    bool key() { return resume(); } // genuine key on the visible TerminalUI
};

/* Poll-thread-only request latch. A request rejected while the old display
 * is closing must be reconsidered on the next poll, not lost forever. */
struct AaDisplayDemand {
    int requested, attempts, confirmed;
    // Only retry a start that never displayed, after its worker has fully closed.
    bool retry_failed(int idle, int shown) {
        if (shown) confirmed = 1;
        if (!requested || confirmed || !idle || attempts >= 3) return false;
        requested = 0; return true;
    }
    int command(int want, int ready) const {
        if (!want && requested) return 4;
        if (want && !requested && ready) return 1;
        return 0;
    }
    void accepted(int cmd) { if (cmd == 1) { requested = 1; ++attempts; confirmed = 0; } else if (cmd == 4) { requested = attempts = confirmed = 0; } }
    /* The HMI can start a native parking/audio teardown between two AA
     * polls, without the poller ever issuing command 4. Invalidate its
     * previously accepted start exactly once for each such stop. The caller
     * still needs positive demand, a ready stream and an idle worker before
     * queuing another start. Do not retry generic player failures this way. */
    bool observe_native_stop(unsigned generation, unsigned& seen) {
        if (generation == seen) return false;
        seen = generation;
        requested = attempts = confirmed = 0;
        return true;
    }
    /* An explicit Connect may retry a failed native start, but cannot
       discard an outstanding start/stop while the worker is still busy. */
    bool manual_retry(int busy, int displayed) {
        if (displayed) return true;
        if (busy) return false;
        requested = attempts = confirmed = 0; return true;
    }
};
#endif

