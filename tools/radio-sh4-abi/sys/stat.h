#ifndef CIC_RADIO_STAT_H
#define CIC_RADIO_STAT_H
#include <stdint.h>
#include <stddef.h>
/* 64-bit file-offset ABI on little-endian Neutrino SH4. Use the explicit
 * stat64 entry points so the complete inode is checked, not just 32 bits. */
struct stat {
    uint64_t st_ino;
    int64_t st_size;
    uint32_t st_dev, st_rdev;
    int32_t st_uid, st_gid;
    uint32_t st_mtime, st_atime, st_ctime, st_mode, st_nlink;
    uint32_t st_blocksize;
    int32_t st_nblocks;
    uint32_t st_blksize;
    int64_t st_blocks;
};
#define S_ISREG(m) (((m)&0170000u)==0100000u)
#define S_ISDIR(m) (((m)&0170000u)==0040000u)
#define S_ISCHR(m) (((m)&0170000u)==0020000u)
#define S_ISFIFO(m) (((m)&0170000u)==0010000u)
#define S_ISSOCK(m) (((m)&0170000u)==0140000u)
int mkdir(const char *,unsigned int);
int stat(const char *,struct stat *) __asm__("stat64");
int lstat(const char *,struct stat *) __asm__("lstat64");
int fstat(int,struct stat *) __asm__("fstat64");
int fchmod(int,unsigned);
typedef char stat_size_check[sizeof(struct stat)==72?1:-1];
typedef char stat_mode_check[offsetof(struct stat,st_mode)==44?1:-1];
typedef char stat_nlink_check[offsetof(struct stat,st_nlink)==48?1:-1];
#endif
