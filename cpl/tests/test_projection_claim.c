#define _POSIX_C_SOURCE 200809L
#include "../../shared/projection_claim.h"
#include "../../shared/projection_status.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>

static char name[80];
static pthread_barrier_t barrier;
static int result[2], held[2]={-1,-1};
static void *attempt(void *arg)
{
    int i=*(int*)arg;
    pthread_barrier_wait(&barrier);
    result[i]=mmi_claim_acquire(name,&held[i]);
    return 0;
}
int main(void)
{
    int a=-1,b=-1,status,i,ids[]={0,1};
    pthread_t threads[2];
    pid_t pid;
    snprintf(name,sizeof name,"/cicmmi_claim_test_%ld",(long)getpid());
    for(i=0;i<100;i++){
        assert(!pthread_barrier_init(&barrier,0,2));
        assert(!pthread_create(&threads[0],0,attempt,&ids[0]));
        assert(!pthread_create(&threads[1],0,attempt,&ids[1]));
        assert(!pthread_join(threads[0],0));
        assert(!pthread_join(threads[1],0));
        assert((result[0]==MMI_CLAIM_OK && result[1]==MMI_CLAIM_BUSY) ||
               (result[1]==MMI_CLAIM_OK && result[0]==MMI_CLAIM_BUSY));
        assert(mmi_claim_release(name,&held[result[0]==MMI_CLAIM_OK?0:1])==MMI_CLAIM_OK);
        assert(!pthread_barrier_destroy(&barrier));
    }
    assert(mmi_claim_acquire(name,&a)==MMI_CLAIM_OK);
    assert(mmi_claim_acquire(name,&b)==MMI_CLAIM_BUSY);
    assert(mmi_claim_release(name,&b)==MMI_CLAIM_ERROR);
    pid=fork();assert(pid>=0);
    if(!pid){int c=-1;_exit(mmi_claim_acquire(name,&c)==MMI_CLAIM_BUSY?0:1);}
    assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && WEXITSTATUS(status)==0);
    assert(mmi_claim_release(name,&a)==MMI_CLAIM_OK);
    pid=fork();assert(pid>=0);
    if(!pid){int c=-1;_exit(mmi_claim_acquire(name,&c)==MMI_CLAIM_OK?0:1);}
    assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && WEXITSTATUS(status)==0);
    assert(mmi_claim_acquire(name,&b)==MMI_CLAIM_BUSY); /* abandoned, never steal */
    assert(!shm_unlink(name)); /* test harness only; production never steals */
    assert(mmi_claim_acquire(name,&b)==MMI_CLAIM_OK);
    assert(mmi_claim_release(name,&b)==MMI_CLAIM_OK);
    assert(!mmi_status_short(0,MMI_AA,1));
    assert(!mmi_status_short(MMI_EVIDENCE(MMI_CP,MMI_WIFI,MMI_VIDEO),MMI_AA,1));
    assert(!mmi_status_short(MMI_EVIDENCE(MMI_AA,MMI_UNKNOWN,MMI_IDLE),MMI_AA,1));
    assert(!strcmp(mmi_status_short(MMI_EVIDENCE(MMI_AA,MMI_USB,MMI_SESSION),MMI_AA,1),"Kapcsolódva: USB"));
    assert(!strcmp(mmi_status_short(MMI_EVIDENCE(MMI_CP,MMI_WIFI,MMI_VIDEO),MMI_CP,1),"Kapcsolódva: Wi-Fi"));
    assert(!strcmp(mmi_status_short(MMI_EVIDENCE(MMI_CP,MMI_WIFI,MMI_WAITING),MMI_CP,0),"Wi-Fi: waiting..."));
    puts("projection claim: 100 simultaneous starts, cross-process, abandoned owner, status PASS");
    return 0;
}
