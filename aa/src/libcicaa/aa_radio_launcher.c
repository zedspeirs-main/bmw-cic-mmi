#include "aa_radio_launcher.h"
#include "radio_local_fd.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#if defined(__QNX__) || defined(__QNXNTO__)
#include <spawn.h>
#elif !defined(CICAA_HOST_TEST)
#error Target spawn descriptor ABI not verified
#endif

static void close_fd(int *fd){if(*fd>=0){close(*fd);*fd=-1;}}
static int cloexec(int fd){return fcntl(fd,F_SETFD,FD_CLOEXEC);}
static int secure_executable(const char *p)
{
    struct stat s;
    return p[0]=='/'&&!stat(p,&s)&&S_ISREG(s.st_mode)&&
           (s.st_uid==0||s.st_uid==geteuid())&&!(s.st_mode&022)&&!access(p,X_OK);
}
int aa_radio_launch_config_init(struct aa_radio_launch_config *c,const char *const a[AA_RADIO_ARG_COUNT])
{
    int i;
    if(!c||!a)return -1;
    memset(c,0,sizeof(*c));
    for(i=0;i<AA_RADIO_ARG_COUNT;i++){
        size_t n;if(!a[i]||!(n=strlen(a[i]))||n>=AA_RADIO_ARG_LEN)return -1;
        memcpy(c->args[i],a[i],n+1);
    }
    if(!secure_executable(c->args[0])||!secure_executable(c->args[1])||
       c->args[2][0]!='/'||c->args[8][0]!='/'||c->args[9][0]!='/')return -1;
    return 0;
}
static int make_pair(int p[2])
{
    if(socketpair(AF_UNIX,SOCK_STREAM,0,p))return -1;
    if(p[0]<3||p[1]<3||cloexec(p[0])||cloexec(p[1])){
        close_fd(&p[0]);close_fd(&p[1]);return -1;
    }
    return 0;
}
static pid_t spawn_mapped(char *const a[],int map[8])
{
#if defined(__QNX__) || defined(__QNXNTO__)
    struct inheritance inh;
    memset(&inh,0,sizeof(inh));
    inh.flags=SPAWN_SETSIGMASK|SPAWN_SETSIGDEF;
    sigemptyset(&inh.sigmask);sigemptyset(&inh.sigdefault);
    sigaddset(&inh.sigdefault,SIGTERM);sigaddset(&inh.sigdefault,SIGINT);
    sigaddset(&inh.sigdefault,SIGCHLD);
    /* QNX 6.3 spawn: nonzero fd_count maps only these eight descriptors. */
    return spawn(a[0],8,map,&inh,a,NULL);
#else
    /* Host regression only; do not fork a multithreaded production HMI. */
    int i,dup[5]={-1,-1,-1,-1,-1};pid_t pid=-1;
    long max=sysconf(_SC_OPEN_MAX);
    if(max<16||max>1048576)return -1;
    for(i=0;i<5;i++){
        dup[i]=fcntl(map[3+i],F_DUPFD,8);
        if(dup[i]<0||cloexec(dup[i]))goto done;
    }
    pid=fork();
    if(pid==0){
        for(i=0;i<5;i++)if(dup2(dup[i],3+i)<0)_exit(127);
        for(i=8;i<max;i++)close(i);
        execv(a[0],a);_exit(127);
    }
done:
    for(i=0;i<5;i++)close_fd(&dup[i]);
    return pid;
#endif
}
int aa_radio_launch_open(struct aa_radio_launch *l,const struct aa_radio_launch_config *c,
                         int source,int out[3])
{
    int p[4][2]={{-1,-1},{-1,-1},{-1,-1},{-1,-1}},map[8],i,j,rc=-1;
    int system_entropy=source==-1;
    char *a[18],*const fixed[]={"--hmi","3","4","5","6","7"};
    l->pid=-1;l->watchdog=-1;l->failure_stage=1;l->failure_errno=0;
    for(i=0;i<3;i++)out[i]=-1;
    /* Keep the same eight-fd target mapping even in system mode.
     * A private empty stream is a placeholder, never an entropy source. */
    if(system_entropy){
        int placeholder[2];
        if(make_pair(placeholder))goto done;
        source=placeholder[0];close(placeholder[1]);
    }
    l->failure_stage=2;
    /* The internally created system placeholder is already CLOEXEC and
     * has no peer by design. QNX getpeername returns ENOTCONN (257).
     * It must never be treated as an entropy source. External input is
     * still validated exactly as before. */
    if(source<3||(!system_entropy&&(!radio_local_input(source)||cloexec(source))))goto done;
    l->failure_stage=3;
    if(!secure_executable(c->args[0])||!secure_executable(c->args[1]))goto done;
    l->failure_stage=4;
    for(i=0;i<3;i++)if(fcntl(i,F_GETFD)<0)goto done;
    for(i=0;i<4;i++){l->failure_stage=5+i;if(make_pair(p[i]))goto done;}
    a[0]=(char *)c->args[0];a[1]=fixed[0];a[2]=(char *)c->args[1];a[3]=(char *)c->args[2];
    for(i=0;i<5;i++)a[4+i]=fixed[1+i];
    for(i=0;i<8;i++)a[9+i]=(char *)c->args[3+i];
    if(system_entropy)a[4]="system";
    a[17]=NULL;
    map[0]=0;map[1]=1;map[2]=2;map[3]=source;
    for(i=0;i<3;i++)map[4+i]=p[i][1];
    map[7]=p[3][0];
    l->failure_stage=9;
    l->pid=spawn_mapped(a,map);
    if(l->pid<=0)goto done;
    for(i=0;i<3;i++){out[i]=p[i][0];p[i][0]=-1;}
    l->watchdog=p[3][1];p[3][1]=-1;rc=0;l->failure_stage=0;
done:
    if(rc)l->failure_errno=errno;
    if(source>=3)close(source);
    for(i=0;i<4;i++)for(j=0;j<2;j++)close_fd(&p[i][j]);
    return rc;
}
int aa_radio_launch_close(struct aa_radio_launch *l)
{
    struct timespec begin,now,nap={0,10000000};int status;pid_t p;
    close_fd(&l->watchdog);
    if(l->pid<=0)return 0;
    if(clock_gettime(CLOCK_MONOTONIC,&begin))return -1;
    for(;;){
        p=waitpid(l->pid,&status,WNOHANG);
        if(p==l->pid){
            l->pid=-1;
            /* Supervisor exit 3: forced/uncertain provider cleanup. */
            return WIFEXITED(status)&&WEXITSTATUS(status)<=2?0:-1;
        }
        if(p<0&&errno!=EINTR)return -1;
        if(clock_gettime(CLOCK_MONOTONIC,&now)||
           (int64_t)(now.tv_sec-begin.tv_sec)*1000+(now.tv_nsec-begin.tv_nsec)/1000000>=5000)return -1;
        nanosleep(&nap,NULL);
    }
}
