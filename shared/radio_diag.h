#ifndef CIC_RADIO_DIAG_H
#define CIC_RADIO_DIAG_H
#include <unistd.h>
#include <stdio.h>
#include <stdarg.h>
#include <errno.h>
/* Used only by standalone processes. No change to HMI or libc FILE objects. */
static inline int radio_diag(int fd,const char *fmt,...)
{
    char line[512];va_list ap;int n;size_t sent=0;
    ssize_t rc;
    va_start(ap,fmt);n=vsnprintf(line,sizeof line,fmt,ap);va_end(ap);
    if(n<0||(size_t)n>=sizeof line)return -1;
    while(sent<(size_t)n){
        rc=write(fd,line+sent,(size_t)n-sent);
        if(rc<0&&errno==EINTR)continue;
        if(rc<=0)return -1;
        sent+=(size_t)rc;
    }
    return 0;
}
#endif
