#ifndef CIC_RADIO_MMAN_H
#define CIC_RADIO_MMAN_H
#include <stddef.h>
#define MAP_SHARED 1
#define PROT_READ 0x100
#define PROT_WRITE 0x200
#define MAP_FAILED ((void *)-1)
int shm_open(const char *,int,unsigned);
int shm_unlink(const char *);
void *mmap(void *,size_t,int,int,int,long);
int munmap(void *,size_t);
#endif
