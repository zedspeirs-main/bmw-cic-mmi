#ifndef CPL_WIRELESS_PREFERENCE_H
#define CPL_WIRELESS_PREFERENCE_H
/* Read-only compatibility with the deployed AA 0.2.14 auto-connect setting.
 * Never read Bluetooth link keys or modify another plugin's state. */
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
#include "cpl_auto_policy.h"
#include "../../../shared/projection_probe_window.h"

static inline int cpl_pref_dir_ok(const struct stat *s, int private_dir)
{
    return S_ISDIR(s->st_mode) && s->st_uid == geteuid() &&
           !(s->st_mode & (private_dir ? 077 : 022));
}
static inline int cpl_pref_file_ok(const char *dir, const char *name, int nonempty)
{
    char path[512];
    struct stat s;
    int n = snprintf(path, sizeof(path), "%s/%s", dir, name);
    if (n < 0 || (size_t)n >= sizeof(path) || lstat(path, &s)) return 0;
    return S_ISREG(s.st_mode) && s.st_uid == geteuid() && s.st_nlink == 1 &&
           !(s.st_mode & 022) && (!nonempty || s.st_size > 0);
}
static inline int cpl_wireless_preference(const char *aa_dir, const char *cp_state)
{
    struct stat s;
    if (!aa_dir || !cp_state) return CPL_WIRELESS_AA;
    if (lstat(aa_dir, &s))
        return errno == ENOENT ? CPL_WIRELESS_STANDALONE : CPL_WIRELESS_AA;
    /* AA manages this private directory. Only an explicit, trusted OFF marker
     * admits CarPlay auto-open; absent, unreadable or ambiguous state is AA-first. */
    if (!cpl_pref_dir_ok(&s, 1) ||
        !cpl_pref_file_ok(aa_dir, "autoconnect.off", 0))
        return CPL_WIRELESS_AA;
    /* A nonempty bond file is an enrollment hint, not proof of phone presence
     * or valid keys; actual CarPlay pairing/session code still authenticates. */
    if (lstat(cp_state, &s) || !cpl_pref_dir_ok(&s, 0) ||
        !cpl_pref_file_ok(cp_state, "bt_bonds.txt", 1))
        return CPL_WIRELESS_AA;
    return CPL_WIRELESS_CARPLAY;
}
/* The ordinary standalone/explicit CP preference remains unchanged.
 * An AA-issued window is accepted only with the matched opt-in marker. */
static inline int cpl_wireless_preference_window(const char *aa,const char *cp,const char *state)
{
    int preference=cpl_wireless_preference(aa,state);
    if(preference==CPL_WIRELESS_AA&&mmi_dual_probe_enabled(aa,cp,state)&&
       mmi_window_present(MMI_CP_WINDOW_NAME))return CPL_WIRELESS_HANDOFF;
    return preference;
}
#endif
