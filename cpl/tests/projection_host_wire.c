/* POSIX host utilities; intentionally never includes lwIP headers. */
#include "projection_host_wire.h"
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
int host_wire_pair(int fd[2]){return socketpair(AF_UNIX,SOCK_DGRAM,0,fd);}
int host_local_pair(int fd[2]){return socketpair(AF_UNIX,SOCK_STREAM,0,fd);}
int host_gate_pair(int fd[2]){return pipe(fd);}
int host_wire_send(int fd,const void *p,size_t n)
{return send(fd,p,n,MSG_DONTWAIT|MSG_NOSIGNAL)==(ssize_t)n?0:-1;}
int host_wire_receive(int fd,void *p,size_t n)
{
    struct pollfd poller={fd,POLLIN,0}; int rc=poll(&poller,1,25);
    if(rc==0 || (rc<0&&errno==EINTR))return 0;
    if(rc<0)return -1;
    rc=(int)recv(fd,p,n,0); return rc>0?rc:-1;
}
int host_gate_send(int fd){return write(fd,"x",1)==1?0:-1;}
int host_gate_receive(int fd){char c;return read(fd,&c,1)==1&&c=='x'?0:-1;}
int host_fork(void){return (int)fork();}
int host_wait(int pid)
{
    int st,rc;
    do {rc=(int)waitpid(pid,&st,0);}while(rc<0&&errno==EINTR);
    return rc==pid&&WIFEXITED(st)?WEXITSTATUS(st):-1;
}
void host_close(int fd){close(fd);}
void host_exit(int code){_exit(code);}
void host_exec_aa(const char *p,int fd)
{
    char arg[32];snprintf(arg,sizeof arg,"%d",fd);
    execl(p,p,arg,(char *)0);_exit(127);
}
