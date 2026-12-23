#include "aa_core.h"
#include "aa_usb.h"
#include "cicaa_radio_api.h"
#include "aa_connection_policy.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
int cicaa_start(void);
int cicaa_busy(void);
const char *cicaa_result(void);
int cicaa_entropy(void *,unsigned char *,size_t,size_t *);
static int wired,opens,closes,sessions,system_entropy;
static int devices,inventory_opens,inventory_closes,usb_active,inventory_active,unplug,hotplug,byes;
int aa_usb_inventory_begin(aa_log_fn lg)
{(void)lg;assert(!usb_active&&!inventory_active);inventory_active=1;++inventory_opens;return 0;}
int aa_usb_inventory_snapshot(void){assert(inventory_active);return devices;}
int cicaa_input(int kind,int code,int val){assert(kind==7&&!code&&!val);++byes;return 0;}
int aa_usb_open(aa_log_fn lg,aa_status_fn st,int wait,aa_transport_t *t)
{(void)lg;(void)st;(void)wait;assert(!inventory_active&&!usb_active);usb_active=1;memset(t,0,sizeof(*t));++opens;return 0;}
void aa_usb_close(void){if(inventory_active){inventory_active=0;++inventory_closes;}else if(usb_active){usb_active=0;++closes;}}
int aa_session(aa_transport_t *t,const aa_pki_t *p,aa_log_fn lg,aa_status_fn st,char *s,size_t n)
{
    unsigned char b[4096];size_t got;unsigned i;
    (void)lg;(void)st;
    assert(p->crt_len==5&&p->key_len==5);
    ++sessions;
    if(!wired){
        assert(cicaa_entropy(0,b,64,&got)==0&&got==64);
        if(!system_entropy)for(i=0;i<64;i++)assert(b[i]==(unsigned char)i);
        assert(cicaa_entropy(0,b,4032,&got)==0&&got==4032);
        if(!system_entropy)for(i=0;i<4032;i++)assert(b[i]==(unsigned char)(i+64));
        assert(cicaa_entropy(0,b,1,&got)!=0&&got==0);
        assert(t->send(t->ctx,(unsigned char *)"\030",1)==1);
        assert(t->recv(t->ctx,b,1,1000)==1&&b[0]==23);
        if(hotplug){
            devices|=AA_DEVICE_PHONE;
            /* Actual projection receive loop runs the real policy guard.
             * Simulated phone does not ACK ByeBye: bounded revoke expected. */
            for(i=0;i<80;i++)if(t->recv(t->ctx,b,1,100)<0)break;
            assert(i<80&&byes==1);
        }
    }
    if(wired&&unplug)devices=AA_DEVICE_RADIO;
    snprintf(s,n,"worker test");return 7;
}
static void wait_done(void)
{
    unsigned i;struct timespec t={0,10000000};
    for(i=0;i<500&&cicaa_busy();i++)nanosleep(&t,0);
    assert(!cicaa_busy());
}
/* Real supervisor and radio service, fake USB/GAL and radio hardware. */
static int launch_test(char **argv)
{
    const char *args[11]={argv[1],argv[2],argv[3],"01:00:00:00:00:00",
        "02:03:04:05:06:07","4de17a0052cb11e6bdf40800200c9a66","5",
        "CIC","/test/fw","/test/bonds","5288"};
    unsigned char pool[8192];int fd[2],other[2],i,j,mode=atoi(argv[4]);
    struct timespec nap={0,10000000};
    if(mode>=6){
        system_entropy=1;
        if(mode==6){
            wired=1;unplug=1;devices=AA_DEVICE_PHONE|AA_DEVICE_RADIO;
            assert(cicaa_start_auto(args,AA_MODE_AUTO)==0);
            wait_done();
            assert(sessions==1&&opens==1&&closes==1&&cicaa_auto_handoff_pending());
            wired=0;unplug=0;
            assert(cicaa_start_auto(args,AA_MODE_AUTO)==0);
            wait_done();
            assert(sessions==2&&opens==1&&closes==1&&!cicaa_auto_handoff_pending());
        }else if(mode==7){
            hotplug=1;devices=AA_DEVICE_RADIO;
            assert(cicaa_start_auto(args,AA_MODE_AUTO)==0);
            wait_done();
            assert(sessions==1&&opens==0&&byes==1&&cicaa_auto_handoff_pending());
            hotplug=0;wired=1;
            assert(cicaa_start_auto(args,AA_MODE_AUTO)==0);
            wait_done();
            assert(sessions==2&&opens==1&&closes==1&&!cicaa_auto_handoff_pending());
        }else if(mode==8){
            devices=AA_DEVICE_PHONE|AA_DEVICE_RADIO;
            assert(cicaa_start_auto(args,AA_MODE_WIRELESS)==0);
            wait_done();
            assert(sessions==1&&opens==0&&!cicaa_auto_handoff_pending());
        }else if(mode==9){
            devices=0;wired=1;assert(cicaa_start_auto(args,AA_MODE_AUTO)==0);
            wait_done();assert(sessions==1&&opens==1&&!cicaa_auto_handoff_pending());
        }else if(mode==10){
            devices=AA_DEVICE_RADIO;wired=1;
            assert(cicaa_start_auto(args,AA_MODE_USB)==0);
            wait_done();assert(sessions==1&&opens==1&&!inventory_opens);
        }else if(mode==11){
            devices=AA_DEVICE_PHONE;assert(cicaa_start_auto(args,AA_MODE_WIRELESS)==0);
            wait_done();assert(!sessions&&!opens&&!cicaa_auto_handoff_pending());
        }else assert(0);
        assert(!usb_active&&!inventory_active&&inventory_opens==inventory_closes);
        puts("automatic transport scenario passed");return 0;
    }
    if(mode==5){
        system_entropy=1;
        assert(cicaa_start_wireless_system(args)==0);
        assert(cicaa_start()==1);
        assert(cicaa_start_wireless_system(args)==1);
        wait_done();
        assert(sessions==1&&strstr(cicaa_result(),"stage 7/7")&&opens==0&&closes==0);
        puts("system entropy: full supervised session passed");
        return 0;
    }
    for(j=0;j<(mode==0?2:1);j++){
        assert(socketpair(AF_UNIX,SOCK_STREAM,0,fd)==0);
        memset(pool,0,4096);pool[0]=42;pool[1]=(unsigned char)(77+j);
        for(i=0;i<4096;i++)pool[4096+i]=(unsigned char)i;
        assert(write(fd[1],pool,mode==1?4100:8192)==(mode==1?4100:8192));close(fd[1]);
        assert(cicaa_start_wireless_provider(args,fd[0])==-1);
        assert(fcntl(fd[0],F_SETFD,FD_CLOEXEC)==0);
        assert(cicaa_start_wireless_provider(args,fd[0])==0);
        assert(cicaa_start()==1);
        assert(socketpair(AF_UNIX,SOCK_STREAM,0,other)==0);
        assert(fcntl(other[0],F_SETFD,FD_CLOEXEC)==0);
        assert(cicaa_start_wireless_provider(args,other[0])==1);
        assert(fcntl(other[0],F_GETFD)>=0);
        close(other[0]);close(other[1]);
        if(mode==2){for(i=0;i<20;i++)nanosleep(&nap,0);assert(cicaa_cancel_wireless_pending()==1);}
        if(mode==4){
            for(i=0;i<200&&access("hung.ready",F_OK);i++)nanosleep(&nap,0);
            assert(access("hung.ready",F_OK)==0);assert(cicaa_cancel_wireless_pending()==1);
        }
        if(mode==3){for(;;)nanosleep(&nap,0);}
        wait_done();
        assert(fcntl(fd[0],F_GETFD)==-1);
        assert(sessions==(mode?0:j+1));
        assert(strstr(cicaa_result(),mode==4?"cleanup uncertain":mode?"failed":"stage 7/7"));
        if(mode==4){
            assert(socketpair(AF_UNIX,SOCK_STREAM,0,other)==0);
            assert(fcntl(other[0],F_SETFD,FD_CLOEXEC)==0);
            assert(cicaa_start_wireless_provider(args,other[0])==-1);
            assert(fcntl(other[0],F_GETFD)>=0);
            close(other[0]);close(other[1]);
        }
    }
    assert(opens==0&&closes==0);
    puts("HMI worker: supervised provider, independent entropy and cleanup verified");
    return 0;
}
int main(int argc,char **argv)
{
    int seed[2],ctl,projection,i,short_seed;unsigned char b[4096];
    if(argc==5)return launch_test(argv);
    assert(argc==4);
    ctl=atoi(argv[1]);projection=atoi(argv[2]);short_seed=atoi(argv[3]);
    wired=1;assert(cicaa_start()==0);wait_done();
    assert(opens==1&&closes==1&&sessions==1);
    wired=0;assert(socketpair(AF_UNIX,SOCK_STREAM,0,seed)==0);
    for(i=0;i<4096;i++)b[i]=(unsigned char)i;
    assert(write(seed[1],b,short_seed==1?10:4096)==(short_seed==1?10:4096));close(seed[1]);
    assert(cicaa_start_wireless_fds(ctl,ctl,seed[0])==-1);
    assert(cicaa_start_wireless_fds(ctl,projection,seed[0])==0);
    if(short_seed==2)assert(cicaa_cancel_wireless_pending()==1);
    else if(!short_seed)assert(cicaa_start()==1);
    wait_done();
    assert(opens==1&&closes==1);
    assert(fcntl(ctl,F_GETFD)==-1&&fcntl(projection,F_GETFD)==-1&&fcntl(seed[0],F_GETFD)==-1);
    assert(sessions==(short_seed?1:2));
    assert(strstr(cicaa_result(),short_seed?"bootstrap failed":"stage 7/7"));
    puts("worker: USB isolation, fd cleanup, entropy and AA entrypoint verified");return 0;
}
