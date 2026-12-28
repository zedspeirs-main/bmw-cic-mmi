#ifndef BMWS_HOST_PROCFS_H
#define BMWS_HOST_PROCFS_H
#if defined(__QNXNTO__) || defined(__sh__)
#error "Host syntax fixture only; not QNX declarations"
#endif
/* Dummy field names/types just for -fsyntax-only. Never linked or executed. */
#define DCMD_PROC_MAPDEBUG_BASE 1
#define DCMD_PROC_MAPINFO 2
#define PROT_NOCACHE 0x100
#define MAP_PHYS 0x200
typedef struct { unsigned long long vaddr; char path[1]; } procfs_debuginfo;
typedef struct { unsigned long long vaddr,size; unsigned flags; } procfs_mapinfo;
#endif
