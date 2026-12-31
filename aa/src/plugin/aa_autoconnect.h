#ifndef AA_AUTOCONNECT_H
#define AA_AUTOCONNECT_H
/* Paired native radio is explicitly provisioned and defaults to automatic.
 * The older compatibility gate is retained for unpaired native installs.
 * Wired-only legacy installations retain their opt-in preference. */
static inline bool aa_auto_enabled(bool paired, bool off, bool legacy) {
    return paired ? !off : legacy;
}
static inline bool aa_auto_admitted(bool native_enabled, bool paired,
        bool compat, bool compat_opt_in, bool enabled, bool handoff) {
    if (native_enabled && compat && !paired && !compat_opt_in) return false;
    return enabled || (paired && handoff);
}
/* Aux worker owns this schedule; HMI callback always rechecks admission.
 * A rejected/busy executor is not an attempted connection. */
struct AaAutoSchedule {
    unsigned long boot, last_check, last_start;
    bool boot_ready, started;
    void reset(unsigned long now) { boot=last_check=last_start=now; boot_ready=started=false; }
    bool due(unsigned long now) {
        if (!boot_ready) {
            if (now-boot<2000UL) return false;
            boot_ready=true;
        }
        if (now-last_check<250UL) return false;
        if (started && now-last_start<2000UL) return false;
        last_check=now;
        return true;
    }
    void queued(unsigned long now) { last_start=now; started=true; }
};
#endif
