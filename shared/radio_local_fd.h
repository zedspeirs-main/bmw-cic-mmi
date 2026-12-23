#ifndef RADIO_LOCAL_FD_H
#define RADIO_LOCAL_FD_H
#include <sys/socket.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <string.h>
/* On embedded QNX installations pipe() may require a separate resource manager.
 * Prefer connected private UNIX streams for silent watchdogs. EOF, data, or
 * errors revoke ownership; an external legacy read-only pipe is still accepted. */
static inline int radio_local_stream(int fd)
{
    struct sockaddr_storage p; socklen_t n=sizeof p,tn=sizeof(int); int type;
    memset(&p,0,sizeof p);
    return getpeername(fd,(struct sockaddr *)&p,&n)==0&&n>=2&&n<=sizeof p&&
        p.ss_family==AF_UNIX&&getsockopt(fd,SOL_SOCKET,SO_TYPE,&type,&tn)==0&&
        tn==sizeof(type)&&type==SOCK_STREAM;
}
static inline int radio_read_pipe(int fd)
{
    struct stat s;int flags;
    return fstat(fd,&s)==0&&S_ISFIFO(s.st_mode)&&
        (flags=fcntl(fd,F_GETFL,0))>=0&&(flags&O_ACCMODE)==O_RDONLY;
}
static inline int radio_local_input(int fd)
{return radio_local_stream(fd)||radio_read_pipe(fd);}
#endif
