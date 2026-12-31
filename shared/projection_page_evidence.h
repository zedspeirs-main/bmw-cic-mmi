#ifndef MMI_PROJECTION_PAGE_EVIDENCE_H
#define MMI_PROJECTION_PAGE_EVIDENCE_H
/* Shared CIC TerminalUI evidence. No proprietary address or event guessing.
 * An explicit hidden page blocks focus/key-based return until a visibility
 * event or a separately verified native return clears it. */
static inline bool mmi_page_value(int value) { return value==0 || value==1; }
static inline bool mmi_page_focus_return(int value, int hidden) {
    return value==1 && !hidden;
}
static inline bool mmi_page_key_press(const unsigned* v, unsigned valid) {
    if (!v || !(valid & (1u<<11))) return false;
    unsigned key=v[11]&0xffffu;
    if (key==13 || key==14) return true;
    return (key==2 || (key>=8 && key<=12)) && (valid & (1u<<12)) && v[12];
}
/* Worker admission: a pending stop cannot be overwritten by a start/show/hide.
 * Report rejection to the poller rather than acknowledging a lost command. */
static inline bool mmi_display_command_allowed(int pending, int requested) {
    return pending!=4 || requested==0 || requested==4;
}
#endif
