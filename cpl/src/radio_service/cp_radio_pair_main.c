/* Explicit local terminal device management and enrollment; separate from radio/HMI runtime. */
#include "bt_pairing.h"
#include "bt_pair_store.h"
#include "cic/usb_rtl8821cu_qnx.h"
#include "radio_owner_lock.h"
#include "radio_diag.h"
#include <signal.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#include <termios.h>
#include <fcntl.h>
#include <sys/socket.h>
#include "radio_pair_ui.h"
static volatile sig_atomic_t stopped;
static void stop(int s){(void)s;stopped=1;}
static int ui_mode,ui_fd=3,ui_shown,ui_approved;
static int cancelled(void *u){
    (void)u;
    if(stopped)return 1;
    if(ui_mode){
        struct pollfd p={ui_fd,POLLIN,0};int r=poll(&p,1,0);char c;
        if(r<0&&errno!=EINTR)return 1;
        if(r>0&&(p.revents&(POLLHUP|POLLERR|POLLNVAL)))return 1;
        if(r>0&&(p.revents&POLLIN)&&(!ui_shown||ui_approved)){
            /* No command is legal outside the approval window, EOF cancels. */
            r=(int)recv(ui_fd,&c,1,0);
            if(r>=0||(errno!=EAGAIN&&errno!=EWOULDBLOCK&&errno!=EINTR))return 1;
        }
    }
    return 0;
}
static int usb_cancel(void){return cancelled(NULL);}
struct ui_approval {char frame[PAIR_FRAME],reply[PAIR_FRAME];unsigned used;};
static struct ui_approval ui_state;
static int decide_ui(const struct bt_pair_challenge *c)
{
    struct ui_approval *a=&ui_state;int n;
    if(c->number>999999)return -1;
    if(!ui_shown){
        pair_frame_make(a->frame,'C',c->number);
        /* Small private stream, nonblocking; partial send fails closed. */
        n=(int)send(ui_fd,a->frame,sizeof a->frame,0);
        if(n!=(int)sizeof a->frame)return -1;
        ui_shown=1;
    }
    if(ui_approved)return -1;
    n=(int)recv(ui_fd,a->reply+a->used,sizeof a->reply-a->used,0);
    if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))return 0;
    if(n<=0)return -1;
    a->used+=(unsigned)n;if(a->used<sizeof a->reply)return 0;
    if(!pair_frame_valid(a->reply,'Y')||memcmp(a->frame+1,a->reply+1,7))return -1;
    ui_approved=1;return 1;
}
struct approval {int shown;unsigned used;char text[8];};
static int decide(void *u,const struct bt_pair_challenge *c)
{
    if(ui_mode)return decide_ui(c);
    struct approval *a=u;
    struct pollfd p={STDIN_FILENO,POLLIN,0};int rc;char ch;
    if(!a->shown){
        if(tcflush(STDIN_FILENO,TCIFLUSH))return -1;
        if(radio_diag(2,"Phone %02X:%02X:%02X:%02X:%02X:%02X; compare %06u on the phone.\n",
            c->peer[0],c->peer[1],c->peer[2],c->peer[3],c->peer[4],c->peer[5],(unsigned)c->number)||
           radio_diag(2,"Type the six matching digits and press Enter, or anything else to reject: "))return -1;
        a->shown=1;
    }
    rc=poll(&p,1,0);
    if(rc==0||(rc<0&&errno==EINTR))return 0;
    if(rc<0||!(p.revents&POLLIN)||read(STDIN_FILENO,&ch,1)!=1)return -1;
    if(ch=='\n'){
        char expected[8];
        snprintf(expected,sizeof(expected),"%06u",(unsigned)c->number);
        return a->used==6&&!memcmp(a->text,expected,6)?1:-1;
    }
    if(ch<'0'||ch>'9'||a->used>=6)return -1;
    a->text[a->used++]=ch;return 0;
}
static int64_t now_ms(void)
{
    struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return -1;
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
/* Trusted local terminal management, with the same lock as enrollment and
 * provider. No USB access; never return a Bluetooth link key. */
static int manage(int argc,char **argv)
{
    uint8_t peers[BT_PAIR_MAX_SAVED][6],selected[6],peer[6];
    int lock=-1,n,mode,i,rc=1;
    const char *op=argv[1],*dir;
    int list=!strcmp(op,"--list"),automatic=!strcmp(op,"--auto"),
        select=!strcmp(op,"--select"),forget=!strcmp(op,"--forget"),reset=!strcmp(op,"--reset-all");
    if((!list&&!automatic&&!select&&!forget&&!reset)||
       argc!=((select||forget||reset)?5:4)||argv[2][0]!='/'||argv[3][0]!='/')return 2;
    if(reset&&strcmp(argv[4],"CONFIRM"))return 2;
    dir=argv[3];
    if((select||forget)&&bt_pair_store_parse_peer(argv[4],peer))return 2;
    lock=radio_lock_open_range(argv[2],0,2);
    if(lock<0){radio_diag(2,"Radio busy; disconnect before managing phones.\n");return 1;}
    if(list){
        n=bt_pair_store_peers(dir,peers);mode=bt_pair_store_preference(dir,selected);
        if(n<0||mode<0)goto done;
        if(radio_diag(1,"MODE=%s\nCOUNT=%d\n",mode?"SELECTED":"AUTO",n))goto done;
        for(i=0;i<n;i++){
            const uint8_t *p=peers[i];
            if(radio_diag(1,"PHONE=%02X:%02X:%02X:%02X:%02X:%02X%s\n",
                  p[0],p[1],p[2],p[3],p[4],p[5],
                  mode&&!memcmp(p,selected,6)?" SELECTED":""))goto done;
        }
    }else if(automatic){
        if(bt_pair_store_set_preference(dir,NULL))goto done;
    }else if(select){
        if(bt_pair_store_set_preference(dir,peer))goto done;
    }else if(reset){
        if(bt_pair_store_reset(dir))goto done;
    }else{
        int result=bt_pair_store_forget(dir,peer);
        if(result)goto done;
    }
    rc=0;
done:
    close(lock);
    if(rc)radio_diag(2,"Phone management failed. Recheck saved-phone state.\n");
    return rc;
}
/* Owner-lock protected, bounded diagnostic. Never write peer IDs, link
 * keys, names or comparison codes. Failure to log cannot fail enrollment. */
static void pair_result(const char *dir,const char *stage,int err,int count)
{
    char path[512],tmp[512],line[128];struct stat st;int fd,n,off=0;
    snprintf(path,sizeof path,"%s/pair-result.txt",dir);
    if(!lstat(path,&st)){
        if(!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&077)||st.st_nlink!=1)return;
    }else if(errno!=ENOENT)return;
    snprintf(tmp,sizeof tmp,"%s/.pair-result-XXXXXX",dir);
    n=snprintf(line,sizeof line,"PAIR_STAGE=%s\nPAIR_ERRNO=%d\nPAIR_COUNT=%d\n",stage,err,count);
    if(n<=0||n>=(int)sizeof line)return;
    fd=mkstemp(tmp);if(fd<0)return;
    if(fchmod(fd,0600))goto done;
    while(off<n){ssize_t w=write(fd,line+off,n-off);if(w<0&&errno==EINTR)continue;if(w<=0)goto done;off+=(int)w;}
    if(fsync(fd))goto done;
    if(close(fd)){fd=-1;goto done;}fd=-1;
    (void)rename(tmp,path);
done:
    if(fd>=0)close(fd);
    unlink(tmp);
}
int main(int argc,char **argv)
{
    struct cp_rtl_qnx *usb=NULL;struct rtl_usb *wifi=NULL;struct bt_hci_usb *bt=NULL;
    struct approval approval={0};struct bt_pair_bond bond;char display[BT_PAIR_NAME_SIZE]={0};
    struct sigaction action;int lock=-1,rc=1,count=-1,err=0;int64_t now;
    const char *stage="STORE_PRECHECK";
    struct stat s;
    memset(&action,0,sizeof(action));memset(&bond,0,sizeof(bond));
    if(argc>=2&&(!strcmp(argv[1],"--list")||!strcmp(argv[1],"--auto")||
          !strcmp(argv[1],"--select")||!strcmp(argv[1],"--forget")||!strcmp(argv[1],"--reset-all"))){
        if(!isatty(STDIN_FILENO)||!isatty(STDERR_FILENO))return 2;
        return manage(argc,argv);
    }
    if(argc==6&&!strcmp(argv[1],"--hmi")){
        struct sockaddr_storage p;socklen_t len=sizeof p,tn=sizeof(int);int type,flags;
        if(getpeername(ui_fd,(struct sockaddr *)&p,&len)||len<2||len>sizeof p||
           p.ss_family!=AF_UNIX||
           getsockopt(ui_fd,SOL_SOCKET,SO_TYPE,&type,&tn)||tn!=sizeof type||type!=SOCK_STREAM||
           (flags=fcntl(ui_fd,F_GETFL,0))<0||fcntl(ui_fd,F_SETFL,flags|O_NONBLOCK)||
           signal(SIGPIPE,SIG_IGN)==SIG_ERR)return 2;
        ui_mode=1;argc--;argv++;
    }
    if(argc!=5||(!ui_mode&&(!isatty(STDIN_FILENO)||!isatty(STDERR_FILENO)))||argv[1][0]!='/'||argv[2][0]!='/'||argv[3][0]!='/'||
       !argv[4][0]||strlen(argv[4])>31||strlen(argv[3])>255||
       lstat(argv[3],&s)||!S_ISDIR(s.st_mode)||s.st_uid!=geteuid()||(s.st_mode&077)){
        radio_diag(2,"usage (local terminal, private bond directory): cic-radio-pair LOCK_FILE FW_DIR BOND_DIR NAME\n");return 2;
    }
    action.sa_handler=stop;sigemptyset(&action.sa_mask);
    if(sigaction(SIGTERM,&action,NULL)||sigaction(SIGINT,&action,NULL))goto done;
    lock=radio_lock_open_range(argv[1],0,2);if(lock<0)goto done;
    count=bt_pair_store_count(argv[3]);
    if(count<0){err=errno;goto done;}
    stage="USB_OPEN";
    pair_result(argv[3],"STARTED",0,count);
    now=now_ms();if(now<0||cancelled(NULL))goto done;
    usb=cp_rtl_qnx_open(now+10000,usb_cancel,&wifi,&bt);
    if(!usb||!bt||cancelled(NULL)){err=errno;goto done;}
    if(!ui_mode&&radio_diag(2,"Open Bluetooth settings on the intended phone and select %s. Pairing window: 60 seconds.\n",argv[4]))goto done;
    stage="AUTHENTICATE";
    if(bt_pair_run_named(bt,argv[4],argv[2],60000,decide,cancelled,&approval,&bond,display)||cancelled(NULL)){err=errno;goto done;}
    stage="STORE_WRITE";
    if(bt_pair_store_enroll(argv[3],&bond)){err=errno;goto done;}
    stage="STORE_VERIFY";
    {
        uint8_t saved[6];
        count=bt_pair_store_count(argv[3]);
        if(count<1||bt_pair_store_peer(argv[3],saved)||memcmp(saved,bond.peer,6)){err=errno;goto done;}
    }
    if(display[0])(void)bt_pair_store_set_name(argv[3],bond.peer,display);
    if(!ui_mode)radio_diag(1,"Enrolled Bluetooth peer %02X:%02X:%02X:%02X:%02X:%02X\n",
        bond.peer[0],bond.peer[1],bond.peer[2],bond.peer[3],bond.peer[4],bond.peer[5]);
    stage="SAVED";rc=0;
done:
    if(usb)cp_rtl_qnx_close(usb);
    if(lock>=0){pair_result(argv[3],stage,err,count);close(lock);}
    bt_pair_clear(&bond,sizeof(bond));bt_pair_clear(&approval,sizeof(approval));
    if(ui_mode)close(ui_fd);
    if(rc)radio_diag(2,"Pairing not enrolled.\n");
    return rc;
}

