#ifndef RADIO_OWNER_LOCK_H
#define RADIO_OWNER_LOCK_H
/* Neutral POSIX cooperative lock: byte 0 supervisor, byte 1 provider.
 * Never unlink the lock file. Trusted owner-only directory required.
 * Not a hardware/USB lock and not respected by legacy CarPlay. */
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
static int radio_lock_open_range(const char *path, int slot, int length)
{
    struct stat s, named;
    struct flock l={0};
    int flags=O_RDWR|O_CREAT, fd;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
    fd=open(path,flags,0600);
    if(fd<0)return -1;
    if(fstat(fd,&s)||lstat(path,&named)||!S_ISREG(s.st_mode)||!S_ISREG(named.st_mode)||
       s.st_dev!=named.st_dev||s.st_ino!=named.st_ino||s.st_nlink!=1||
       s.st_uid!=geteuid()||(s.st_mode&077)!=0||fcntl(fd,F_SETFD,FD_CLOEXEC)<0)goto bad;
    l.l_type=F_WRLCK;l.l_whence=SEEK_SET;l.l_start=slot;l.l_len=length;l.l_pid=0;
    if(fcntl(fd,F_SETLK,&l)<0)goto bad;
    return fd;
bad:
    close(fd);return -1;
}
static inline int radio_lock_open(const char *path,int slot)
{return radio_lock_open_range(path,slot,1);}
#endif
