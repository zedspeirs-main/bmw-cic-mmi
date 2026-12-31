#ifndef MMI_PROJECTION_PROBE_WINDOW_H
#define MMI_PROJECTION_PROBE_WINDOW_H
/* Optional alternating wireless discovery for MATCHED native backends.
 * The current projection owner alone may create/remove the RAM marker.
 * It is a scheduling hint, never a proof of phone identity or ownership.
 * No credentials, persistent timestamps, or hardware state are shared. */
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#define MMI_CP_WINDOW_NAME "/cicmmi_cp_probe_window_v1"
#define MMI_CP_IDLE_PROBE_MS 25000UL
#define MMI_CP_OFFER_MS 35000UL
#define MMI_CP_PEER_GRACE_MS 90000UL
static inline int mmi_window_present(const char *name)
{
    int fd=shm_open(name,O_RDONLY,0);
    if(fd<0)return 0;
    close(fd);return 1;
}
static inline int mmi_window_open(const char *name)
{
    int fd=shm_open(name,O_RDWR|O_CREAT|O_EXCL,0600);
    if(fd<0)return 0; /* unknown or stale state: do not promise a handoff */
    close(fd);return 1;
}
static inline int mmi_window_close(const char *name)
{
    if(shm_unlink(name)==0)return 1;
    return errno==ENOENT;
}
static inline int mmi_probe_dir(const char *path,int private_dir)
{
    struct stat s;
    return !lstat(path,&s)&&S_ISDIR(s.st_mode)&&s.st_uid==geteuid()&&
           !(s.st_mode&(private_dir?077:022));
}
static inline int mmi_probe_marker(const char *dir,const char *name,int wanted,int nonempty)
{
    struct stat s;char path[512];
    int n=snprintf(path,sizeof path,"%s/%s",dir,name);
    if(n<0||(size_t)n>=sizeof path)return 0;
    if(lstat(path,&s))return !wanted&&errno==ENOENT;
    return wanted&&S_ISREG(s.st_mode)&&s.st_uid==geteuid()&&s.st_nlink==1&&
           !(s.st_mode&022)&&(!nonempty||s.st_size>0);
}
/* dual_auto.on is intentionally not created by the 0.3.0 installer.
 * Future matched install must explicitly provision it. Both user auto
 * preferences and established enrollments are necessary, not sufficient. */
static inline int mmi_dual_probe_enabled(const char *aa,const char *cp,const char *state)
{
    return mmi_probe_dir(aa,1)&&mmi_probe_dir(cp,0)&&mmi_probe_dir(state,0)&&
        mmi_probe_marker(aa,"dual_auto.on",1,0)&&
        mmi_probe_marker(aa,"backend21.on",1,0)&&
        mmi_probe_marker(aa,"ready211.on",1,0)&&
        mmi_probe_marker(aa,"autoconnect.off",0,0)&&
        mmi_probe_marker(cp,"autostart.off",0,0)&&
        mmi_probe_marker(state,"bt_bonds.txt",1,1);
}
/* Call under the session lock. A tentative RFCOMM/STA event gets a bounded
 * negotiation grace, not permanent ownership. Repeated link events cannot
 * extend it indefinitely. Confirmed AirPlay sessions are never revoked here.
 * A callback arriving after closure must not enqueue a stream. */
struct mmi_idle_probe {
    unsigned long since, peer_since;
    int enabled,peer,closed;
};
static inline void mmi_idle_probe_begin(struct mmi_idle_probe *p,int enabled,unsigned long now)
{p->since=now;p->peer_since=0;p->enabled=enabled;p->peer=p->closed=0;}
static inline int mmi_idle_probe_peer(struct mmi_idle_probe *p,unsigned long now)
{
    if(p->closed)return 0;
    if(!p->peer){p->peer=1;p->peer_since=now;}
    return 1;
}
static inline int mmi_idle_probe_unclaimed(const struct mmi_idle_probe *p,
                                             unsigned long now,int phone_seen)
{
    return !phone_seen && (!p->peer ||
        (unsigned long)(now-p->peer_since)>=MMI_CP_PEER_GRACE_MS);
}
static inline int mmi_idle_probe_expire(struct mmi_idle_probe *p,unsigned long now,int phone_seen)
{
    if(!p->enabled||p->closed||!mmi_idle_probe_unclaimed(p,now,phone_seen)||
       (unsigned long)(now-p->since)<MMI_CP_IDLE_PROBE_MS)return 0;
    p->closed=1;return 1;
}
/* Preference changed while the listener was active. Same peer protection
 * as the timed handoff; close the admission gate before returning success. */
static inline int mmi_idle_probe_revoke(struct mmi_idle_probe *p,unsigned long now,int phone_seen)
{
    if(p->closed||!mmi_idle_probe_unclaimed(p,now,phone_seen))return 0;
    p->closed=1;return 1;
}
#endif
