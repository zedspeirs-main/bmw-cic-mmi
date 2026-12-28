#ifndef BMWS_MENU_ABI_CANDIDATE_H
#define BMWS_MENU_ABI_CANDIDATE_H
/* Minimal independent ABI description; NOT a QNX SDK header.
 * Wire layout inferred from public OpenQNX procfs/devctl/dirent descriptions.
 * Not verified against a CIC; this build's entry point is read-only. */
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>
#define EOK 0
#define SIGHUP 1
#define PROT_WRITE 0x200u
#define PROT_NOCACHE 0x800u
#define MAP_PHYS 0x10000u
#define DCMD_PROC_MAPINFO 0x40300802
#define DCMD_PROC_MAPDEBUG_BASE 0x40100803
typedef struct {
    uint64_t vaddr, size;
    uint32_t flags;
    unsigned char opaque[28];
} procfs_mapinfo;
typedef struct { uint64_t vaddr; char path[8]; } procfs_debuginfo;
typedef char bmws_map_size[(sizeof(procfs_mapinfo)==48)?1:-1];
typedef char bmws_debug_size[(sizeof(procfs_debuginfo)==16)?1:-1];
typedef char bmws_debug_offset[(offsetof(procfs_debuginfo,path)==8)?1:-1];
typedef struct bmws_dir DIR;
struct dirent {
    unsigned char opaque[16];
    uint16_t reclen, namelen;
    char d_name[1];
};
typedef char bmws_dir_name_offset[(offsetof(struct dirent,d_name)==20)?1:-1];
DIR *opendir(const char *);
struct dirent *readdir(DIR *);
int closedir(DIR *);
int devctl(int,int,void *,size_t,int *);
int fflush(FILE *);
int fscanf(FILE *,const char *,...);
FILE *popen(const char *,const char *);
int pclose(FILE *);
size_t strcspn(const char *,const char *);
int rename(const char *,const char *);
void sync(void);
int usleep(unsigned);
#endif
