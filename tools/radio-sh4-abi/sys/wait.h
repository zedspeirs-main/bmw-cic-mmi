#ifndef CIC_RADIO_WAIT_H
#define CIC_RADIO_WAIT_H
#include <unistd.h>
#define WNOHANG 0x0040
#define WIFEXITED(s) (((s)&0xff)==0)
#define WEXITSTATUS(s) (((s)>>8)&0xff)
pid_t waitpid(pid_t,int *,int);
#endif
