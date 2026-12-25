#ifndef AA_LEGACY_TRANSPORT_STATUS_H
#define AA_LEGACY_TRANSPORT_STATUS_H
/* 0.2.14 launch214 transport-state ABI, verified from the shipped HMI
 * switch and matching backend export. Not a projection-evidence bitfield.
 * Keep errors/unknown values visible: state 0 is not a successful link. */
static inline const char* aa_214_transport_status(int state) {
    switch(state) {
    case 1: return "Connecting USB";
    case 2: return "Connecting wireless";
    case 3: return "Connected USB";
    case 4: return "Connected wireless";
    case 5: return "Selecting connection";
    default: return 0;
    }
}
/* Diagnostic codes remain available in the backend log and explicit
 * diagnostics mode; normal UI receives a short real failure description. */
static inline const char* aa_214_human_result(const char* raw) {
    if (!raw) return raw;
    const char* prefix = "Wireless bootstrap failed (";
    unsigned i=0;
    while(prefix[i] && raw[i]==prefix[i]) ++i;
    return prefix[i] ? raw : "Wireless connection failed";
}
#endif
