#ifndef PROJECTION_HOST_WIRE_H
#define PROJECTION_HOST_WIRE_H
#include <stddef.h>
int host_wire_pair(int fd[2]);
int host_local_pair(int fd[2]);
int host_gate_pair(int fd[2]);
int host_wire_send(int fd,const void *p,size_t n);
int host_wire_receive(int fd,void *p,size_t n);
int host_gate_send(int fd);
int host_gate_receive(int fd);
int host_fork(void);
int host_wait(int pid);
void host_close(int fd);
void host_exit(int code);
void host_exec_aa(const char *program,int fd);
#endif
