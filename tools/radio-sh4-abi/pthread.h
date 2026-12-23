#ifndef CIC_RADIO_PTHREAD_H
#define CIC_RADIO_PTHREAD_H
#include <stdint.h>
#include <time.h>
/* Two-word sync objects and initializer observed in libcicaa.so .data.
 * Only default attributes are used by the SDK-free transport. */
typedef struct { uint32_t a,b; } pthread_mutex_t;
typedef struct { uint32_t a,b; } pthread_cond_t;
typedef struct { uint64_t opaque[8]; } pthread_mutexattr_t;
typedef struct { uint64_t opaque[8]; } pthread_condattr_t;
#define PTHREAD_MUTEX_INITIALIZER {0x80000000u,0xffffffffu}
int pthread_mutex_init(pthread_mutex_t *,const pthread_mutexattr_t *);
int pthread_mutex_destroy(pthread_mutex_t *);
int pthread_mutex_lock(pthread_mutex_t *);
int pthread_mutex_unlock(pthread_mutex_t *);
int pthread_cond_init(pthread_cond_t *,const pthread_condattr_t *);
int pthread_cond_destroy(pthread_cond_t *);
int pthread_cond_broadcast(pthread_cond_t *);
int pthread_cond_timedwait(pthread_cond_t *,pthread_mutex_t *,const struct timespec *);
/* Only libc initializes these opaque attr buffers. They are deliberately
 * oversized and aligned; no fields are read or written by this port. */
typedef struct { uint64_t opaque[16]; } pthread_attr_t;
typedef int pthread_t;
typedef unsigned pthread_key_t;
typedef struct { int once; pthread_mutex_t lock; } pthread_once_t;
#define PTHREAD_ONCE_INIT {0,PTHREAD_MUTEX_INITIALIZER}
#define PTHREAD_MUTEX_RECURSIVE 2
#define PTHREAD_CREATE_DETACHED 1
int pthread_mutexattr_init(pthread_mutexattr_t *);
int pthread_mutexattr_destroy(pthread_mutexattr_t *);
int pthread_mutexattr_settype(pthread_mutexattr_t *,int);
int pthread_condattr_init(pthread_condattr_t *);
int pthread_condattr_destroy(pthread_condattr_t *);
int pthread_condattr_setclock(pthread_condattr_t *,int);
int pthread_cond_wait(pthread_cond_t *,pthread_mutex_t *);
int pthread_cond_signal(pthread_cond_t *);
int pthread_create(pthread_t *,const pthread_attr_t *,void *(*)(void *),void *);
int pthread_join(pthread_t,void **);
int pthread_detach(pthread_t);
pthread_t pthread_self(void);
int pthread_equal(pthread_t,pthread_t);
int pthread_once(pthread_once_t *,void (*)(void));
int pthread_key_create(pthread_key_t *,void (*)(void *));
void *pthread_getspecific(pthread_key_t);
int pthread_setspecific(pthread_key_t,const void *);
int pthread_attr_init(pthread_attr_t *);
int pthread_attr_destroy(pthread_attr_t *);
int pthread_attr_setdetachstate(pthread_attr_t *,int);
int pthread_attr_setstacksize(pthread_attr_t *,__SIZE_TYPE__);
#define PTHREAD_COND_INITIALIZER {0xfffffffbu,0xffffffffu}
#endif
