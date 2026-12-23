#ifndef CIC_RADIO_FCNTL_H
#define CIC_RADIO_FCNTL_H
#include <stdint.h>
#include <stddef.h>
#define O_RDONLY 0
#define O_RDWR 2
#define O_ACCMODE 3
#define O_NONBLOCK 0200
#define O_CREAT 0400
#define O_EXCL 02000
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define F_SETLK 106
#define F_GETLK 114
#define F_WRLCK 2
#define F_UNLCK 3
#define FD_CLOEXEC 1
#define SEEK_SET 0
struct flock {
    int16_t l_type,l_whence;
    int32_t reserved;
    int64_t l_start,l_len;
    int32_t l_pid;
    uint32_t node;
};
typedef char flock_size_check[sizeof(struct flock)==32?1:-1];
typedef char flock_start_check[offsetof(struct flock,l_start)==8?1:-1];
typedef char flock_pid_check[offsetof(struct flock,l_pid)==24?1:-1];
int open(const char *,int,...);
int fcntl(int,int,...);
#define O_WRONLY 1
#define O_APPEND 0010
#define O_TRUNC 01000
#endif
