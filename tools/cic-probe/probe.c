/* Standalone, read-only CIC capability probe. No USB/HMI/flash access.
 * The SDK-free target declarations intentionally avoid Linux system headers. */
#ifdef CIC_PROBE_HOST
#include <unistd.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <sys/socket.h>
#include <time.h>
#define C_CLOCK CLOCK_MONOTONIC
#define C_AF AF_UNIX
#define C_STREAM SOCK_STREAM
#define C_NOW RTLD_NOW
#else
typedef unsigned int size_t;
typedef int ssize_t;
extern ssize_t write(int,const void *,size_t);
extern ssize_t read(int,void *,size_t);
extern int open(const char *,int,...);
extern int close(int);
extern void *dlopen(const char *,int);
extern void *dlsym(void *,const char *);
struct timespec { long tv_sec,tv_nsec; };
#define C_CLOCK 2 /* existing CIC AAPlugin ABI */
#define C_AF 1    /* AF_UNIX probe; confirm on target */
#define C_STREAM 1
#define C_NOW 2  /* existing CIC AAPlugin ABI */
#define O_RDONLY 0
#endif
static void out(const char *s)
{size_t n=0;while(s[n])n++;while(n){ssize_t k=write(1,s,n);if(k<=0)return;s+=k;n-=(size_t)k;}}
static void report(const char *name,int ok)
{out(name);out(ok?"=YES\n":"=NO\n");}
static void symbols(void *handle,const char *const *names)
{while(*names){report(*names,handle&&dlsym(handle,*names));++names;}}
int main(void)
{
    static const char *const libc_names[]={"spawn","waitpid","poll","fcntl","pipe",
        "pthread_sigmask","sigpending","sigtimedwait","clock_gettime","getpeername",0};
    static const char *const sock_names[]={"socketpair","getsockopt","setsockopt",
        "getpeername","send","recv",0};
    static const char *const usb_names[]={"usbd_connect","usbd_attach","usbd_io","usbd_disconnect",0};
    void *lib,*sock=0,*usb;
    int fd,pair[2],roundtrip=0,pipe_ok=0;
    int (*pipe_fn)(int *);
    unsigned char sent=0x5a,got=0;
    struct timespec a,b;
    int (*pair_fn)(int,int,int,int *);
    int (*clock_fn)(int,struct timespec *);
    unsigned (*alarm_fn)(unsigned);
    out("CIC-RADIO-PROBE-v2\n");
    lib=dlopen(0,C_NOW);
    report("libc_handle",lib!=0);
    if(!lib)return 2;
    alarm_fn=(unsigned (*)(unsigned))dlsym(lib,"alarm");
    /* Bound the lifetime of this standalone probe, not HmiMain. */
    if(!alarm_fn){out("alarm=NO\n");return 2;}
    alarm_fn(8);
    symbols(lib,libc_names);
    pipe_fn=(int (*)(int *))dlsym(lib,"pipe");
    if(pipe_fn&&!pipe_fn(pair)){
        if(write(pair[1],&sent,1)==1&&read(pair[0],&got,1)==1&&got==sent)pipe_ok=1;
        close(pair[0]);close(pair[1]);
    }
    report("pipe_roundtrip",pipe_ok);
    got=0;
    clock_fn=(int (*)(int,struct timespec *))dlsym(lib,"clock_gettime");
    report("monotonic_clock",clock_fn&&!clock_fn(C_CLOCK,&a)&&!clock_fn(C_CLOCK,&b)&&
        a.tv_nsec>=0&&a.tv_nsec<1000000000L&&b.tv_nsec>=0&&b.tv_nsec<1000000000L&&
        (b.tv_sec>a.tv_sec||(b.tv_sec==a.tv_sec&&b.tv_nsec>=a.tv_nsec)));
    fd=open("/dev/urandom",O_RDONLY);
    report("urandom_open",fd>=0);if(fd>=0)close(fd);
    fd=open("/dev/random",O_RDONLY);
    report("random_open",fd>=0);if(fd>=0)close(fd);
#ifdef CIC_PROBE_HOST
    sock=lib;
#else
    sock=dlopen("libsocket.so.2",C_NOW);
    if(sock)out("socket_library=libsocket.so.2\n");
    else if((sock=dlopen("libsocket.so.3",C_NOW)))out("socket_library=libsocket.so.3\n");
    else if((sock=dlopen("libsocket.so",C_NOW)))out("socket_library=libsocket.so\n");
    else out("socket_library=NONE\n");
#endif
    symbols(sock,sock_names);
    if(sock){
        pair_fn=(int (*)(int,int,int,int *))dlsym(sock,"socketpair");
        if(pair_fn&&!pair_fn(C_AF,C_STREAM,0,pair)){
            if(write(pair[0],&sent,1)==1&&read(pair[1],&got,1)==1&&got==sent)
                roundtrip=1;
            close(pair[0]);close(pair[1]);
        }
    }
    report("local_socket_roundtrip",roundtrip);
    report("local_radio_ipc_minimum",pipe_ok&&roundtrip);
    /* Only resolve symbols: no USB attach, radio access or firmware load. */
    usb=dlopen("libusbdi.so.2",C_NOW);
    report("libusbdi",usb!=0);symbols(usb,usb_names);
    out("END\n");alarm_fn(0);
    return 0; /* capability failures are reported, not hidden */
}
