/* Explicit, local terminal enrollment; separate from radio/HMI runtime. */
#include "bt_pairing.h"
#include "bt_pair_store.h"
#include "cic/usb_rtl8821cu_qnx.h"
#include "radio_owner_lock.h"
#include "radio_diag.h"
#include <signal.h>
#include <poll.h>
#include <stdio.h>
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
int main(int argc,char **argv)
{
    struct cp_rtl_qnx *usb=NULL;struct rtl_usb *wifi=NULL;struct bt_hci_usb *bt=NULL;
    struct approval approval={0};struct bt_pair_bond bond;
    struct sigaction action;int lock=-1,rc=1;int64_t now;
    struct stat s;char target[512];
    memset(&action,0,sizeof(action));memset(&bond,0,sizeof(bond));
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
        radio_diag(2,"usage (local terminal, empty private bond directory): cic-radio-pair LOCK_FILE FW_DIR BOND_DIR NAME\n");return 2;
    }
    snprintf(target,sizeof(target),"%s/bt_bonds.txt",argv[3]);
    if(lstat(target,&s)==0||errno!=ENOENT)return 2;
    action.sa_handler=stop;sigemptyset(&action.sa_mask);
    if(sigaction(SIGTERM,&action,NULL)||sigaction(SIGINT,&action,NULL))goto done;
    lock=radio_lock_open_range(argv[1],0,2);if(lock<0)goto done;
    now=now_ms();if(now<0||cancelled(NULL))goto done;
    usb=cp_rtl_qnx_open(now+10000,usb_cancel,&wifi,&bt);
    if(!usb||!bt||cancelled(NULL))goto done;
    if(!ui_mode&&radio_diag(2,"Open Bluetooth settings on the intended phone and select %s. Pairing window: 60 seconds.\n",argv[4]))goto done;
    if(bt_pair_run(bt,argv[4],argv[2],60000,decide,cancelled,&approval,&bond)||cancelled(NULL))goto done;
    if(bt_pair_store_new(argv[3],&bond))goto done;
    if(!ui_mode)radio_diag(1,"Enrolled Bluetooth peer %02X:%02X:%02X:%02X:%02X:%02X\n",
        bond.peer[0],bond.peer[1],bond.peer[2],bond.peer[3],bond.peer[4],bond.peer[5]);
    rc=0;
done:
    if(usb)cp_rtl_qnx_close(usb);
    if(lock>=0)close(lock);
    bt_pair_clear(&bond,sizeof(bond));bt_pair_clear(&approval,sizeof(approval));
    if(ui_mode)close(ui_fd);
    if(rc)radio_diag(2,"Pairing not enrolled.\n");
    return rc;
}
