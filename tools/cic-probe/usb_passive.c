/* QNX CIC USB enumeration only. No attach, URB, control transfer or I/O to
 * any USB device. ABI offsets observed in the field-proven libcicaa.so. */
#ifdef CIC_USB_HOST_TEST
#include <stddef.h>
#include <stdint.h>
#else
#include "../radio-sh4-abi/stddef.h"
#include "../radio-sh4-abi/stdint.h"
#endif
#include "../../aa/src/libcicaa/aa_connection_policy.h"
typedef struct {uint32_t vid,pid,cls,sub,proto;} ident_t;
typedef struct {uint8_t path,devno;uint16_t generation;ident_t ident;
                uint32_t config,iface,alternate;} instance_t;
typedef struct {uint32_t count;void (*insert)(void *,instance_t *);
                void (*remove)(void *,instance_t *);void (*event)(void *,instance_t *,uint16_t);} funcs_t;
typedef struct {const char *path;uint16_t vusb,vusbd;uint32_t flags;int argc;
                char **argv;uint32_t evtbuf;ident_t *ident;funcs_t *funcs;
                uint16_t wait;uint8_t reserved[14];} connect_t;
#define ASSERT(name,expr) typedef char name[(expr)?1:-1]
#ifdef __sh__
ASSERT(instance_size,sizeof(instance_t)==36);
ASSERT(connect_size,sizeof(connect_t)==48);
ASSERT(funcs_size,sizeof(funcs_t)==16);
ASSERT(generation_offset,__builtin_offsetof(instance_t,generation)==2);
ASSERT(ident_offset,__builtin_offsetof(instance_t,ident)==4);
ASSERT(iface_offset,__builtin_offsetof(instance_t,iface)==28);
ASSERT(ident_ptr_offset,__builtin_offsetof(connect_t,ident)==24);
ASSERT(funcs_ptr_offset,__builtin_offsetof(connect_t,funcs)==28);
ASSERT(wait_offset,__builtin_offsetof(connect_t,wait)==32);
#endif
static instance_t seen[32];
static unsigned count;
static int overflow;
static void inserted(void *c,instance_t *d)
{
    unsigned i;(void)c;
    for(i=0;i<count;i++)if(seen[i].path==d->path&&seen[i].devno==d->devno&&seen[i].generation==d->generation&&
        seen[i].config==d->config&&seen[i].iface==d->iface&&seen[i].alternate==d->alternate)break;
    if(i==32){overflow=1;return;}
    seen[i]=*d;if(i==count)count++;
}
static void removed(void *c,instance_t *d)
{
    unsigned i=0;(void)c;
    while(i<count){
        if(seen[i].path==d->path&&seen[i].devno==d->devno&&seen[i].generation==d->generation)seen[i]=seen[--count];
        else i++;
    }
}
static int classify(void)
{
    unsigned i;int devices=0;
    if(overflow)return AA_DEVICE_UNKNOWN;
    for(i=0;i<count;i++){
        instance_t *d=&seen[i];
        if(aa_is_radio(d->ident.vid,d->ident.pid))devices|=AA_DEVICE_RADIO;
        if(aa_phone_hint(d->ident.vid,d->ident.pid,d->ident.cls,d->iface))devices|=AA_DEVICE_PHONE;
    }
    return devices;
}
#ifdef CIC_USB_HOST_TEST
#include <assert.h>
int main(void)
{
    instance_t radio={1,2,1,{0x0bda,0xc820,0xff,0xff,0xff},1,2,0};
    instance_t phone={1,3,1,{0x18d1,0x2d00,0xff,0,0},1,0,0};
    unsigned i;inserted(0,&radio);inserted(0,&radio);
    assert(count==1&&classify()==AA_DEVICE_RADIO);
    inserted(0,&phone);assert(aa_connection_select(AA_MODE_AUTO,classify())==AA_PATH_USB);
    removed(0,&phone);assert(aa_connection_select(AA_MODE_AUTO,classify())==AA_PATH_WIRELESS);
    for(i=0;i<33;i++){phone.devno=(uint8_t)(i+10);inserted(0,&phone);}
    assert(classify()==AA_DEVICE_UNKNOWN);
    return 0;
}
#else
extern int write(int,const void *,size_t);
extern void *dlopen(const char *,int);
extern void *dlsym(void *,const char *);
static void out(const char *s){size_t n=0;while(s[n])n++;while(n){int k=write(1,s,n);if(k<=0)return;s+=k;n-=(size_t)k;}}
int main(void)
{
    void *lib=dlopen(0,2),*usb,*conn=0;
    unsigned (*alarm_fn)(unsigned),(*sleep_fn)(unsigned);
    int (*connect_fn)(connect_t *,void **),(*disconnect_fn)(void *);
    static ident_t any={~0u,~0u,~0u,~0u,~0u};
    static funcs_t funcs={3,inserted,removed,0};
    static connect_t cfg={0,0x110,0x101,0,0,0,0,&any,&funcs,2,{0}};
    int devices;
    out("CIC-USB-PASSIVE-v1\n");
    if(!lib)return 2;
    alarm_fn=(unsigned (*)(unsigned))dlsym(lib,"alarm");
    sleep_fn=(unsigned (*)(unsigned))dlsym(lib,"sleep");
    if(!alarm_fn||!sleep_fn)return 2;
    alarm_fn(8);
    usb=dlopen("libusbdi.so.2",2);
    if(!usb){out("USB_LIBRARY=FAIL\n");return 2;}
    connect_fn=(int (*)(connect_t *,void **))dlsym(usb,"usbd_connect");
    disconnect_fn=(int (*)(void *))dlsym(usb,"usbd_disconnect");
    if(!connect_fn||!disconnect_fn){out("USB_IMPORTS=FAIL\n");return 2;}
    if(connect_fn(&cfg,&conn)||!conn){out("USB_CONNECT=FAIL\n");return 2;}
    sleep_fn(2);
    /* Library disconnect joins its own event thread; never read table while
       callbacks may be updating it. No device attachment was performed. */
    if(disconnect_fn(conn)){out("USB_DISCONNECT=FAIL\n");return 3;}
    devices=classify();
    if(devices<0){out("USB_INVENTORY=OVERFLOW\n");return 4;}
    out(devices&AA_DEVICE_RADIO?"RADIO_CANDIDATE=YES\n":"RADIO_CANDIDATE=NO\n");
    out(devices&AA_DEVICE_PHONE?"PHONE_CANDIDATE=YES\n":"PHONE_CANDIDATE=NO\n");
    out(aa_connection_select(AA_MODE_AUTO,devices)==AA_PATH_WIRELESS?
        "AUTO_SELECTION=WIRELESS\n":"AUTO_SELECTION=USB\n");
    out("USB_PASSIVE_RESULT=PASS\n");alarm_fn(0);return 0;
}
#endif
