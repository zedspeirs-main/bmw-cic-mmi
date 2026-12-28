#ifndef BMWS_HOST_DEVCTL_H
#define BMWS_HOST_DEVCTL_H
#if defined(__QNXNTO__) || defined(__sh__)
#error "Host syntax fixture only; not QNX declarations"
#endif
#include <stddef.h>
#define EOK 0
int devctl(int fd,int cmd,void *buf,size_t len,int *info);
#endif
