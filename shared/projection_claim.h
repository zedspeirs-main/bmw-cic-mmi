#ifndef MMI_PROJECTION_CLAIM_H
#define MMI_PROJECTION_CLAIM_H
/* Atomic admission gate shared by independently loaded DSOs, including
 * within one HmiMain process. POSIX fcntl locks alone cannot do this.
 * The object is RAM-backed, not on the CIC HDD. Never remove an existing
 * claim on startup: after abnormal exit the safe recovery is a CIC reboot.
 * This gates backend sessions, not HMI display/audio route ownership. */
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define MMI_PROJECTION_CLAIM_NAME "/cicmmi_projection_owner_v1"
enum mmi_claim_result { MMI_CLAIM_OK=0, MMI_CLAIM_BUSY=1, MMI_CLAIM_ERROR=-1 };

static inline int mmi_claim_acquire(const char *name, int *owner)
{
    int fd;
    if (!name || !owner || *owner != -1) return MMI_CLAIM_ERROR;
    fd=shm_open(name,O_RDWR|O_CREAT|O_EXCL,0600);
    if(fd<0) return errno==EEXIST ? MMI_CLAIM_BUSY : MMI_CLAIM_ERROR;
    /* Only the creator may unlink. Do not retry an uncertain release. */
    if(fcntl(fd,F_SETFD,FD_CLOEXEC)<0){
        shm_unlink(name);
        close(fd);
        return MMI_CLAIM_ERROR;
    }
    *owner=fd;
    return MMI_CLAIM_OK;
}
static inline int mmi_claim_release(const char *name, int *owner)
{
    int fd;
    if(!name || !owner || *owner<0) return MMI_CLAIM_ERROR;
    fd=*owner;
    *owner=-1; /* consume the ownership token even on failure */
    if(shm_unlink(name)<0){
        close(fd);
        return MMI_CLAIM_ERROR;
    }
    close(fd);
    return MMI_CLAIM_OK;
}
#endif
