/* Private loader process. No USB attach, HMI or network traffic. */
#include <stddef.h>
#include "sys/socket.h"
extern void *dlopen(const char *,int);
extern void *dlsym(void *,const char *);
extern unsigned alarm(unsigned);
extern char *dlerror(void);
static void out(const char *s){if(!s)return;unsigned n=0;while(s[n])n++;write(1,s,n);}
static void *load(const char *name){
    void *h=dlopen(name,2);
    if(!h){out("LOAD_FAIL=");out(name);out("\n");out(dlerror());out("\n");}
    return h;
}
int main(int argc,char **argv){
    static const char *const names[]={"cicaa_start","cicaa_busy","cicaa_status","cicaa_result","cicaa_input","cicaa_projection","cicaa_project","cicaa_mic_hold","cicaa_speech_want","cicaa_start_auto","cicaa_auto_handoff_pending","cicaa_cancel_wireless_pending","cicaa_pair_begin","cicaa_pair_poll","cicaa_pair_confirm","cicaa_pair_cancel",0};
    alarm(20);
    if(argc!=2)return 2;
    void *h=load(argv[1]);if(!h)return 3;
    for(unsigned i=0;names[i];i++)if(!dlsym(h,names[i])){out("MISSING=");out(names[i]);out("\n");return 4;}
    out("BACKEND_DLOPEN=PASS\n");
    void *s=load("libsocket.so.2");if(!s)return 5;
    int (*pair)(int,int,int,int*)=dlsym(s,"socketpair");
    int (*peer)(int,struct sockaddr*,socklen_t*)=dlsym(s,"getpeername");
    int (*opt)(int,int,int,void*,socklen_t*)=dlsym(s,"getsockopt");
    ssize_t (*tx)(int,const void*,size_t,int)=dlsym(s,"send");
    ssize_t (*rx)(int,void*,size_t,int)=dlsym(s,"recv");
    int f[2],type=0;char b=0;socklen_t n=sizeof type;
    struct sockaddr_storage a;socklen_t l=sizeof a;
    if(!pair||!peer||!opt||!tx||!rx||pair(AF_UNIX,SOCK_STREAM,0,f))return 6;
    if(opt(f[0],SOL_SOCKET,SO_TYPE,&type,&n)||n!=sizeof type||type!=SOCK_STREAM||
        peer(f[0],(struct sockaddr*)&a,&l)||l<2||l>sizeof a||a.ss_family!=AF_UNIX||
        tx(f[0],"X",1,0)!=1||rx(f[1],&b,1,0)!=1||b!='X')return 7;
    close(f[0]);close(f[1]);
    out("SOCKET_ABI=PASS\n");
    void *u=load("libusbdi.so.2");if(!u)return 8;
    if(!dlsym(u,"usbd_setup_interrupt")){out("RADIO_USB_IMPORT=FAIL\n");return 9;}
    out("RADIO_USB_IMPORT=PASS\nLOADER_RESULT=PASS\n");
    return 0;
}
