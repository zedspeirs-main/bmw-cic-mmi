/* Host regression: QNX getpeername on a socket with an already closed
 * peer can report ENOTCONN rather than its old address. Only exercise
 * this behavior on the system-entropy scenarios, which use a dummy fd. */
#include <sys/socket.h>
#include <errno.h>
#include <stdlib.h>
int __real_getpeername(int,struct sockaddr *,socklen_t *);
int __wrap_getpeername(int fd,struct sockaddr *a,socklen_t *n)
{
    char byte;
    if(getenv("CIC_TEST_SYSTEM_ENTROPY")&&recv(fd,&byte,1,MSG_PEEK|MSG_DONTWAIT)==0){
        errno=ENOTCONN;
        return -1;
    }
    return __real_getpeername(fd,a,n);
}
