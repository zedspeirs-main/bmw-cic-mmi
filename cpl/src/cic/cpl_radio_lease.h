#ifndef CPL_RADIO_LEASE_H
#define CPL_RADIO_LEASE_H
/* Cooperative interlock with the Android Auto 0.2.x supervisor/provider.
 * Standalone CarPlay may run if the AA radio directory has never been installed.
 * Do not create/remove the AA directory or lock file: its installer owns it.
 * Do not install either plugin while a projection session is running.
 * POSIX record locks protect against the independent AA child processes,
 * not another thread in this process or older non-cooperating software. */
#include <errno.h>
#include <stdio.h>
#include "../../../shared/radio_owner_lock.h"

#define CPL_AA_RADIO_DIR "/mnt/hbdebug/aap/radio"
enum cpl_radio_lease_result {
    CPL_RADIO_LEASE_REFUSED = -1,
    CPL_RADIO_LEASE_STANDALONE = 0,
    CPL_RADIO_LEASE_HELD = 1
};

static inline int cpl_radio_lease_acquire(const char *dir, int *lease)
{
    struct stat s;
    char path[512];
    int n, fd;
    if (!dir || !lease || *lease != -1) return CPL_RADIO_LEASE_REFUSED;
    if (lstat(dir, &s))
        return errno == ENOENT ? CPL_RADIO_LEASE_STANDALONE : CPL_RADIO_LEASE_REFUSED;
    if (!S_ISDIR(s.st_mode) || s.st_uid != geteuid() || (s.st_mode & 077))
        return CPL_RADIO_LEASE_REFUSED;
    n = snprintf(path, sizeof(path), "%s/owner.lock", dir);
    if (n < 0 || (size_t)n >= sizeof(path)) return CPL_RADIO_LEASE_REFUSED;
    fd = radio_lock_open_range(path, 0, 2);
    if (fd < 0) return CPL_RADIO_LEASE_REFUSED;
    *lease = fd;
    return CPL_RADIO_LEASE_HELD;
}

static inline void cpl_radio_lease_release(int *lease)
{
    if (lease && *lease >= 0) {
        close(*lease);
        *lease = -1;
    }
}
#endif
