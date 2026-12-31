#ifndef CIC_AA_NATIVE_OVERLAY_H
#define CIC_AA_NATIVE_OVERLAY_H
/* Read-only native application observer. The caller supplies verified
 * application IDs; -1 is unavailable, not "camera gone". No proprietary
 * address, overlay guess, display force or timer in this policy. */
enum AaOverlayEvent { AA_OVERLAY_NONE, AA_OVERLAY_ENTER, AA_OVERLAY_RETURN, AA_OVERLAY_LEAVE };
struct AaNativeOverlay {
    int origin, active, candidate, candidate_valid, eligible;
    unsigned long candidate_since, last_intent;
    int intent_valid, close_retry;
    void reset() {
        origin = candidate = -1; active = candidate_valid = eligible = intent_valid = 0;
        candidate_since = last_intent = 0; close_retry = 0;
    }
    bool take_close_retry() {
        if (!close_retry || active) return false;
        close_retry = 0; return true;
    }
    static bool parking(int app) { return app >= 11 && app <= 13; }
    int observe(int app, bool showing, unsigned long now, bool native_layer_busy=false) {
        if (app < 0 || app > 255) { candidate_valid = 0; return AA_OVERLAY_NONE; }
        if (parking(app)) {
            candidate_valid = 0;
            if (active) return AA_OVERLAY_NONE;
            active = 1;
            /* Some firmware emits focus loss before switching app ID.
             * A previous projection intent is relevant only briefly. */
            eligible = origin >= 0 && intent_valid &&
                (showing || (unsigned long)(now-last_intent) <= 1000UL);
            return AA_OVERLAY_ENTER;
        }
        if (active) {
            // App switch alone is not enough while an independently known
            // native layer remains busy (never count our own layer).
            if (native_layer_busy) { candidate_valid=0; return AA_OVERLAY_NONE; }
            if (!candidate_valid || candidate != app) {
                candidate = app; candidate_since = now; candidate_valid = 1;
                return AA_OVERLAY_NONE;
            }
            if ((unsigned long)(now-candidate_since) < 500UL) return AA_OVERLAY_NONE;
            int action = eligible && app == origin ? AA_OVERLAY_RETURN : AA_OVERLAY_LEAVE;
            if (action == AA_OVERLAY_RETURN) {
                /* A second parking event can preempt the in-flight return. */
                active = candidate_valid = eligible = 0;
                candidate = -1; last_intent = now; intent_valid = 1; close_retry = 1;
            } else reset();
            return action;
        }
        if (showing) {
            /* Remember the actual last application that held projection
             * focus. Do not refresh this after focus was lost. */
            if (origin < 0) origin = app;
            if (origin == app) { last_intent = now; intent_valid = 1; }
        }
        return AA_OVERLAY_NONE;
    }
};
#endif
