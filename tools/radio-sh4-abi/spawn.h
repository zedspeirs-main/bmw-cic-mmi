#ifndef CIC_RADIO_SPAWN_H
#define CIC_RADIO_SPAWN_H
#include <signal.h>
#include <unistd.h>
#include <stddef.h>
/* Neutrino 32-bit inheritance ABI. Only signal flags and masks are
 * populated; the unused scheduling parameter storage is zeroed. */
#define SPAWN_SETSIGMASK 2
#define SPAWN_SETSIGDEF 4
struct inheritance {
    unsigned long flags;
    pid_t pgroup;
    sigset_t sigmask,sigdefault,sigignore;
    unsigned long stack_max;
    int policy;
    uint32_t nd,runmask;
    int32_t sched_param_storage[10];
};
typedef char spawn_size_check[sizeof(struct inheritance)==88?1:-1];
typedef char spawn_sigmask_check[offsetof(struct inheritance,sigmask)==8?1:-1];
pid_t spawn(const char *,int,const int *,const struct inheritance *,char *const [],char *const []);
#endif
