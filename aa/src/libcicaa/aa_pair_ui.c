/* Pairing launcher: serialized calls from HMI, nonblocking status and bounded send.
 * On cancellation close the inherited stream; no signal to unrelated PIDs. */
#include "aa_tcp.h"
#include "radio_pair_ui.h"
#include "aap_paths.h"
#ifdef CICAA_PHONE_MANAGER
#include "aa_phone_manage.h"
#endif
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#if defined(__QNX__) || defined(__QNXNTO__)
#include <spawn.h>
#elif !defined(CICAA_HOST_TEST)
#error Target spawn ABI not verified
#endif
static int fd=-1,state=PAIR_IDLE,used;
static pid_t child=-1;
static char frame[PAIR_FRAME];
static struct aa_tcp tcp;
static aa_transport_t stream;
static int64_t deadline;
static int64_t ms(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static void drop(void){if(fd>=0){close(fd);fd=-1;}}
static void stop_pair(void){drop();state=child>0?PAIR_CLOSING:PAIR_FAILED;}
static int secure(const char *path)
{
    struct stat s;
    return !lstat(path,&s)&&S_ISREG(s.st_mode)&&s.st_uid==geteuid()&&!(s.st_mode&022)&&!access(path,X_OK);
}
static pid_t launch(char *const a[],int sock)
{
#if defined(__QNX__) || defined(__QNXNTO__)
    struct inheritance inh;int map[4]={0,1,2,sock};
    memset(&inh,0,sizeof inh);inh.flags=SPAWN_SETSIGMASK|SPAWN_SETSIGDEF;
    sigemptyset(&inh.sigmask);sigemptyset(&inh.sigdefault);
    sigaddset(&inh.sigdefault,SIGTERM);sigaddset(&inh.sigdefault,SIGINT);sigaddset(&inh.sigdefault,SIGCHLD);
    return spawn(a[0],4,map,&inh,a,NULL);
#else
    /* Host regression only. */
    pid_t p=fork();
    if(!p){if(dup2(sock,3)<0)_exit(127);execv(a[0],a);_exit(127);}
    return p;
#endif
}
int cicaa_pair_begin(void)
{
#ifdef CICAA_PHONE_MANAGER
    char *args[]={AA_PHONE_HELPER,"--hmi",AA_PHONE_LOCK,AAP_DIR "/radio/firmware",AA_PHONE_BONDS,"BMW-CIC-MMI",NULL};
#else
    char *args[]={AAP_DIR "/radio/cic_radio_pair_ui","--hmi",AAP_DIR "/radio/owner.lock",AAP_DIR "/radio/firmware",AAP_DIR "/radio/bonds","BMW-CIC-MMI",NULL};
#endif
    int p[2];int64_t now=ms();
    if(child>0||now<0||!secure(args[0])||access(AAP_DIR "/radio/backend21.on",F_OK))return -1;
    if(fcntl(0,F_GETFD)<0||fcntl(1,F_GETFD)<0||fcntl(2,F_GETFD)<0)return -1;
    if(socketpair(AF_UNIX,SOCK_STREAM,0,p))return -1;
    if(p[0]<3||p[1]<3||fcntl(p[0],F_SETFD,FD_CLOEXEC)||fcntl(p[1],F_SETFD,FD_CLOEXEC)||
       aa_tcp_attach(&tcp,p[0],50,&stream)){close(p[0]);close(p[1]);return -1;}
    child=launch(args,p[1]);close(p[1]);
    if(child<=0){close(p[0]);child=-1;return -1;}
    fd=p[0];state=PAIR_WAIT;used=0;memset(frame,0,sizeof frame);deadline=now+100000;return 0;
}
int cicaa_pair_cancel(void){if(child>0)stop_pair();return 0;}
int cicaa_pair_poll(char code[7])
{
    int st,n;pid_t p;int64_t now;
    if(code)memset(code,0,7);
    if(child<=0)return state;
    now=ms();if(now<0||now>=deadline)stop_pair();
    if(fd>=0&&state==PAIR_WAIT){
        n=stream.recv(stream.ctx,(unsigned char*)frame+used,PAIR_FRAME-used,0);
        if(n<0)stop_pair();
        else if(n>0){used+=n;if(used==PAIR_FRAME){
            if(!pair_frame_valid(frame,'C'))stop_pair();else state=PAIR_CODE;
        }}
    }
    p=waitpid(child,&st,WNOHANG);
    if(p==child){
        int ok=state==PAIR_APPROVED&&WIFEXITED(st)&&WEXITSTATUS(st)==0;
        drop();child=-1;state=ok?PAIR_DONE:PAIR_FAILED;
    }else if(p<0&&errno!=EINTR){drop();child=-1;state=PAIR_FAILED;}
    if(code&&state==PAIR_CODE)memcpy(code,frame+1,6);
    return state;
}
int cicaa_pair_confirm(const char *code)
{
    char current[7],reply[PAIR_FRAME];
    if(!code||cicaa_pair_poll(current)!=PAIR_CODE||memcmp(code,current,7))return -1;
    memcpy(reply,frame,sizeof reply);reply[0]='Y';
    if(stream.send(stream.ctx,(unsigned char*)reply,sizeof reply)!=(int)sizeof reply){stop_pair();return -1;}
    state=PAIR_APPROVED;return 0;
}
