/* Host fake exercising the actual QNX branch. No real device I/O. */
#define _POSIX_C_SOURCE 200809L
#define __QNX__ 1
#define CIC_SDK_FREE_USB 1
#include "../src/cic/usb_rtl8821cu_qnx.c"
#include <assert.h>

struct usbd_connection { int unused; } connection;
struct usbd_device { usbd_device_instance_t inst; };
struct usbd_pipe { int unused; };
struct usbd_urb { uint32_t flags,len,got; void *buf; };
struct usbd_desc_node { int unused; };
static int setup_error, size_adjust, hold, sends, attaches, mode;
static struct usbd_urb *held;
static struct usbd_pipe *held_pipe;
static void (*held_cb)(struct usbd_urb *,struct usbd_pipe *,void *);
static void *held_arg;
static usbd_device_instance_t wifi={1,2,3,{0xbda,0xc820,255,255,255},1,2,0};
static usbd_device_instance_t btif={1,2,3,{0xbda,0xc820,224,1,1},1,0,0};
static usbd_descriptors_t ep[3] = {
    {.endpoint={7,5,0x81,2,64,0}},
    {.endpoint={7,5,0x02,2,64,0}},
    {.endpoint={7,5,0x83,3,16,1}}};
int usbd_connect(usbd_connect_parm_t *p,struct usbd_connection **out)
{
    *out=&connection;
    p->funcs->insertion(*out,&wifi);
    p->funcs->insertion(*out,&wifi);
    usbd_device_instance_t b=btif;
    if (mode==1) b.devno++;
    p->funcs->insertion(*out,&b);
    return 0;
}
int usbd_disconnect(struct usbd_connection *c){(void)c;return 0;}
int usbd_attach(struct usbd_connection *c,usbd_device_instance_t *i,size_t n,struct usbd_device **d)
{(void)c;(void)n;*d=calloc(1,sizeof(**d));(*d)->inst=*i;attaches++;return 0;}
int usbd_detach(struct usbd_device *d){free(d);return 0;}
usbd_device_descriptor_t *usbd_device_descriptor(struct usbd_device *d,struct usbd_desc_node **n)
{(void)n;return (usbd_device_descriptor_t *)d;}
usbd_interface_descriptor_t *usbd_interface_descriptor(struct usbd_device *d,_uint8 cfg,_uint8 i,_uint8 a,struct usbd_desc_node **n)
{(void)cfg;(void)i;(void)a;(void)n;return (usbd_interface_descriptor_t *)d;}
usbd_descriptors_t *usbd_parse_descriptors(struct usbd_device *d,struct usbd_desc_node *n,_uint8 type,int i,struct usbd_desc_node **out)
{(void)n;(void)type;(void)out;return i<(d->inst.iface==0?3:2)?&ep[i]:NULL;}
int usbd_open_pipe(struct usbd_device *d,usbd_descriptors_t *e,struct usbd_pipe **p)
{(void)d;(void)e;*p=calloc(1,sizeof(**p));return 0;}
int usbd_close_pipe(struct usbd_pipe *p){free(p);return 0;}
int usbd_abort_pipe(struct usbd_pipe *p){(void)p;return 0;}
void *usbd_alloc(size_t n){return malloc(n);}
void usbd_free(void *p){free(p);}
struct usbd_urb *usbd_alloc_urb(struct usbd_urb *u){(void)u;return calloc(1,sizeof(*u));}
struct usbd_urb *usbd_free_urb(struct usbd_urb *u){free(u);return NULL;}
int usbd_setup_bulk(struct usbd_urb *u,_uint32 flags,void *b,_uint32 n)
{u->flags=flags;u->buf=b;u->len=n;return setup_error;}
int usbd_setup_interrupt(struct usbd_urb *u,_uint32 flags,void *b,_uint32 n)
{return usbd_setup_bulk(u,flags,b,n);}
int usbd_setup_vendor(struct usbd_urb *u,_uint32 flags,_uint16 req,_uint16 type,_uint16 val,_uint16 idx,void *b,_uint32 n)
{(void)req;(void)type;(void)val;(void)idx;return usbd_setup_bulk(u,flags,b,n);}
int usbd_io(struct usbd_urb *u,struct usbd_pipe *p,void (*cb)(struct usbd_urb *,struct usbd_pipe *,void *),void *arg,_uint32 ms)
{
    assert(ms==(cb?USBD_TIME_INFINITY:CTL_TIMEOUT_MS));
    sends++;
    u->got=u->len+size_adjust;
    if ((u->flags&URB_DIR_IN)&&u->len)memset(u->buf,0x42,u->len);
    if (hold&&cb){held=u;held_pipe=p;held_cb=cb;held_arg=arg;}
    else if(cb)cb(u,p,arg);
    return 0;
}
int usbd_urb_status(struct usbd_urb *u,_uint32 *st,_uint32 *n){*st=USBD_STATUS_CMP;*n=u->got;return 0;}
static int cancel(void){return 1;}
int main(void)
{
    struct rtl_usb *w=NULL;
    struct bt_hci_usb *b=NULL;
    uint8_t bytes[128]={0};
    uint32_t value=0;
    struct cp_rtl_qnx *r=cp_rtl_qnx_open(now_ms()+1000,NULL,&w,&b);
    assert(r&&w&&b&&attaches==2&&g_ninst==2);
    assert(w->reg_read(w,0x120,4,&value)==0&&value==0x42424242u);
    size_adjust=-1;assert(w->reg_read(w,0x120,4,&value)==-1);
    size_adjust=0;setup_error=1;
    int before=sends;assert(w->reg_read(w,0x120,4,&value)==-1&&sends==before);
    setup_error=0;
    before=sends;assert(w->bulk_out(w,0,bytes,64)==0&&sends==before+2);
    assert(w->bulk_in(w,bytes,64,5)==64);
    size_adjust=1;assert(w->bulk_in(w,bytes,64,5)==-1);
    size_adjust=0;hold=1;
    assert(w->bulk_in(w,bytes,64,1)==0);
    held_cb(held,held_pipe,held_arg);hold=0;
    assert(w->bulk_in(w,bytes,8,1)==-1);
    usbd_device_instance_t stale=wifi;stale.generation++;
    on_remove(&connection,&stale);assert(w->reg_write(w,0x120,4,0)==0);
    on_remove(&connection,&wifi);assert(w->reg_write(w,0x120,4,0)==-1);
    cp_rtl_qnx_close(r);
    assert(!g_has_open);
    mode=1;attaches=0;
    r=cp_rtl_qnx_open(now_ms()+3000,NULL,&w,&b);
    assert(r&&w&&!b&&attaches==1);
    cp_rtl_qnx_close(r);
    attaches=0;
    assert(!cp_rtl_qnx_open(now_ms()+1000,cancel,&w,&b)&&!attaches);
    puts("RTL USB transport tests: PASS");
    return 0;
}
