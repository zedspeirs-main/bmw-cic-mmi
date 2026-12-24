#ifndef CIC_AA_RESUME_H
#define CIC_AA_RESUME_H

/* HMI-thread-owned policy; aggregate, no static constructor.
 * Explicit focus (parameter 4) and visibility (parameter 23) are separate.
 * Unknown/duplicate notifications never toggle display demand. */
struct AaResume {
    int desired, interrupted, hidden, armed, returning, cancelled, native_blocked;
    void begin() {
        desired = 1; interrupted = hidden = armed = returning = cancelled = native_blocked = 0;
    }
    void cancel() {
        desired = 0; interrupted = hidden = armed = returning = native_blocked = 0; cancelled = 1;
    }
    void display_started() {
        if (desired && !cancelled) { armed = 1; returning = 0; }
    }
    bool pause() {
        if (!armed || cancelled || !desired) return false;
        desired = 0; interrupted = 1; returning = 0; return true;
    }
    bool resume() {
        if (!armed || cancelled || hidden || native_blocked || !interrupted) return false;
        desired = 1; interrupted = 0; returning = 1; return true;
    }
    bool focus(int gained) {
        if (!armed || cancelled || gained < 0) return false;
        return gained ? resume() : pause();
    }
    bool visibility(int visible) {
        if (!armed || cancelled || visible < 0) return false;
        if (!visible) { hidden = 1; return pause(); }
        int was_hidden = hidden; hidden = 0;
        return was_hidden ? resume() : false;
    }
    bool effective() const { return desired && !cancelled && !native_blocked; }
    void native_hold() { native_blocked = 1; pause(); }
    void native_end(bool same_app) {
        native_blocked = 0;
        /* A verified return to the original application can land on its
         * Connect page rather than TerminalUI. This is the one exception
         * to the explicit hidden flag; never use a timeout alone. */
        if (same_app && interrupted && !cancelled) { hidden = 0; resume(); }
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
    /* An explicit Connect may retry a failed native start, but cannot
       discard an outstanding start/stop while the worker is still busy. */
    bool manual_retry(int busy, int displayed) {
        if (displayed) return true;
        if (busy) return false;
        requested = attempts = confirmed = 0; return true;
    }
};
#endif
