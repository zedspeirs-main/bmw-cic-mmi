#ifndef CIC_RADIO_SIGNAL_H
#define CIC_RADIO_SIGNAL_H
#include <stdint.h>
typedef struct { uint32_t bits[2]; } sigset_t;
#define SIG_SETMASK 2
int sigfillset(sigset_t *);
int pthread_sigmask(int,const sigset_t *,sigset_t *);
typedef int sig_atomic_t;
typedef void (*cic_signal_handler)(int);
struct sigaction {cic_signal_handler sa_handler;int sa_flags;sigset_t sa_mask;};
#define SIGINT 2
#define SIGKILL 9
#define SIGPIPE 13
#define SIGTERM 15
#define SIGCHLD 18
#define SIG_UNBLOCK 1
#define SIG_DFL ((cic_signal_handler)0)
#define SIG_IGN ((cic_signal_handler)1)
#define SIG_ERR ((cic_signal_handler)-1)
int sigemptyset(sigset_t *);
int sigaddset(sigset_t *,int);
int sigaction(int,const struct sigaction *,struct sigaction *);
int sigprocmask(int,const sigset_t *,sigset_t *);
cic_signal_handler signal(int,cic_signal_handler);
int kill(int,int);
typedef char sigaction_size_check[sizeof(struct sigaction)==16?1:-1];
#define SIG_BLOCK 0
struct cic_siginfo;
int sigpending(sigset_t *);
int sigismember(const sigset_t *,int);
struct timespec;
int sigtimedwait(const sigset_t *,struct cic_siginfo *,const struct timespec *);
#endif
