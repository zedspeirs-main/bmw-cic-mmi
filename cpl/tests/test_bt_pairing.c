#include "bt_pairing.h"
#include "bt_pair_store.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
static const uint8_t mac_le[6]={6,5,4,3,2,1};
static unsigned op,last_len,sent,confirmed;
static uint8_t args[255];
static int cmd(void *u,uint16_t code,const uint8_t *p,unsigned n)
{(void)u;op=code;last_len=n;sent++;if(n)memcpy(args,p,n);if(code==0x42c)confirmed++;return 0;}
static void event(struct bt_pairing *s,unsigned code,const uint8_t *p,unsigned n,uint32_t now)
{uint8_t e[257];e[0]=(uint8_t)code;e[1]=(uint8_t)n;memcpy(e+2,p,n);bt_pair_event(s,e,n+2,now);}
static void start(struct bt_pairing *s)
{
    uint8_t req[10]={6,5,4,3,2,1,0,0,0,1},conn[11]={0,0x21,0,6,5,4,3,2,1,1,0};
    assert(!bt_pair_begin(s,cmd,NULL,100,30000));
    event(s,4,req,10,101);assert(op==0x409);
    req[0]=10;event(s,4,req,10,102);assert(op==0x40a);
    event(s,3,conn,11,103);assert(op==0x411);
    event(s,0x17,mac_le,6,104);assert(op==0x40c);
    event(s,0x31,mac_le,6,105);assert(op==0x42b&&args[6]==1&&args[8]==5);
}
static void prompt(struct bt_pairing *s,unsigned io)
{
    uint8_t cap[9]={6,5,4,3,2,1,1,0,5},cfm[10]={6,5,4,3,2,1,0x40,0xe2,1,0};
    cap[6]=(uint8_t)io;event(s,0x32,cap,9,106);event(s,0x33,cfm,10,107);
}
static void finish(struct bt_pairing *s,unsigned type)
{
    uint8_t key[23]={6,5,4,3,2,1},ssp[7]={0,6,5,4,3,2,1},auth[3]={0,0x21,0},enc[4]={0,0x21,0,1};
    memset(key+6,0x34,16);key[22]=(uint8_t)type;
    event(s,0x18,key,23,109);event(s,0x36,ssp,7,110);
    event(s,6,auth,3,111);event(s,8,enc,4,112);
}
static void policy(void)
{
    struct bt_pairing s;struct bt_pair_challenge c;struct bt_pair_bond b;
    start(&s);prompt(&s,1);assert(s.phase==BT_PAIR_CONFIRM&&!confirmed);
    assert(bt_pair_get_challenge(&s,&c)==1&&c.number==123456&&c.peer[0]==1);
    assert(bt_pair_get_bond(&s,&b)<0);assert(!bt_pair_decide(&s,&c,1,108)&&confirmed==1);
    finish(&s,5);assert(!bt_pair_get_bond(&s,&b)&&b.type==5&&b.key[0]==0x34);
    start(&s);prompt(&s,3);assert(s.phase==BT_PAIR_FAILED);
    start(&s);prompt(&s,1);assert(bt_pair_get_challenge(&s,&c));c.number++;
    assert(bt_pair_decide(&s,&c,1,108)<0&&s.phase==BT_PAIR_FAILED&&confirmed==1);
    start(&s);prompt(&s,1);assert(bt_pair_get_challenge(&s,&c));assert(!bt_pair_decide(&s,&c,1,108));
    finish(&s,4);assert(s.phase==BT_PAIR_FAILED&&bt_pair_get_bond(&s,&b)<0);
    start(&s);prompt(&s,1);bt_pair_tick(&s,20107);assert(s.phase==BT_PAIR_FAILED);
    start(&s);prompt(&s,1);finish(&s,5);assert(s.phase==BT_PAIR_FAILED);
    start(&s);prompt(&s,1);assert(bt_pair_get_challenge(&s,&c));
    assert(bt_pair_decide(&s,&c,0,108)<0&&s.phase==BT_PAIR_FAILED);
    assert(!bt_pair_begin(&s,cmd,NULL,0xfffffff0u,1000));bt_pair_tick(&s,0xfffffff0u+1000u);
    assert(s.phase==BT_PAIR_FAILED);
}
struct fake {struct bt_hci_usb usb;uint8_t queue[32][257];unsigned sizes[32],r,w,approved,encrypted,acl_step,sdp_answer,fail_after_auth,cancel_after_auth;};
static void push(struct fake *f,unsigned ev,const uint8_t *p,unsigned n)
{unsigned i=f->w++%32;f->queue[i][0]=(uint8_t)ev;f->queue[i][1]=(uint8_t)n;memcpy(f->queue[i]+2,p,n);f->sizes[i]=n+2;}
static int send(struct bt_hci_usb *u,const uint8_t *p,size_t n)
{
    struct fake *f=(void *)u;unsigned o=p[0]|((unsigned)p[1]<<8);
    uint8_t cc[4]={1,p[0],p[1],0};
    assert(n==3u+p[2]);push(f,0x0e,cc,4);
    if(o==0x0c1a&&p[3]==3){uint8_t b[]={6,5,4,3,2,1,0,0,0,1};push(f,4,b,10);}
    if(o==0x409){uint8_t b[]={0,0x21,0,6,5,4,3,2,1,1,0};push(f,3,b,11);}
    if(o==0x411){
        uint8_t cap[]={6,5,4,3,2,1,1,0,5},cfm[]={6,5,4,3,2,1,0x40,0xe2,1,0};
        push(f,0x17,mac_le,6);push(f,0x31,mac_le,6);push(f,0x32,cap,9);push(f,0x33,cfm,10);
    }
    if(o==0x42c){
        uint8_t key[23]={6,5,4,3,2,1},ssp[]={0,6,5,4,3,2,1},auth[]={0,0x21,0};
        assert(f->approved);memset(key+6,0x34,16);key[22]=8;
        push(f,0x36,ssp,7);push(f,0x18,key,23);push(f,6,auth,3);
    }
    if(o==0x419){uint8_t b[255]={0,6,5,4,3,2,1};memcpy(b+7,"HONOR Magic6 Pro",16);push(f,7,b,255);}
    if(o==0x413){uint8_t b[]={0,0x21,0,2};push(f,8,b,4);}
    return 0;
}
static int recv(struct bt_hci_usb *u,uint8_t *p,size_t cap,int ms)
{
    struct fake *f=(void *)u;unsigned i;
    (void)ms;if(f->r==f->w)return 0;
    i=f->r++%32;assert(f->sizes[i]<=cap);memcpy(p,f->queue[i],f->sizes[i]);if(p[0]==8)f->encrypted=1;return (int)f->sizes[i];
}
/* Phone waits until encrypted, then opens SDP on the accepted ACL,
 * asks for the AA service, and only disconnects after receiving the answer. */
static int recv_acl(struct bt_hci_usb *u,uint8_t *p,size_t cap,int ms)
{
    struct fake *f=(void*)u;(void)ms;
    static const uint8_t open[]={8,0,1,0,2,10,4,0,1,0,0x41,0};
    static const uint8_t conf_req[]={8,0,1,0,4,11,4,0,0x40,0,0,0};
    static const uint8_t conf_rsp[]={10,0,1,0,5,1,6,0,0x40,0,0,0,0,0};
    static const uint8_t search[]={27,0,0x40,0,2,0,1,0,22,0x35,17,0x1c,
       0x4d,0xe1,0x7a,0x00,0x52,0xcb,0x11,0xe6,0xbd,0xf4,0x08,0x00,0x20,0x0c,0x9a,0x66,
       0,1,0};
    const uint8_t *d;size_t n;unsigned step;
    if(!f->encrypted)return 0;
    if(f->fail_after_auth)return -1;
    step=f->acl_step++;
    switch(step){
       case 0:case 1:d=open;n=sizeof(open);break;
       case 2:d=conf_req;n=sizeof(conf_req);break;
       case 3:d=conf_rsp;n=sizeof(conf_rsp);break;
       case 4: /* First fragment of SDP request */
          d=search;n=13;break;
       case 5:d=search+13;n=sizeof(search)-13;break;
       default:return -1;
    }
    assert(cap>=n+4);
    p[0]=step==0?0x22:0x21;p[1]=step==5?0x10:0x20;
    p[2]=(uint8_t)n;p[3]=0;memcpy(p+4,d,n);return (int)n+4;
}
static int send_acl(struct bt_hci_usb *u,const uint8_t *p,size_t n)
{
    struct fake *f=(void*)u;
    assert(n>=8&&(p[0]==0x21)&&(p[1]==0x20));
    if(p[6]==0x41&&p[7]==0&&p[8]==3){
        uint8_t dis[]={0,0x21,0,0x13};
        assert(n>=18&&p[9]==0&&p[10]==1&&p[13]==0&&p[14]==1);
        f->sdp_answer++;push(f,5,dis,sizeof(dis));
    }
    return 0;
}
int bt_rtl_usb_load_dir(struct bt_hci_usb *u,const char *dir){(void)u;(void)dir;return 0;}
static int decide(void *u,const struct bt_pair_challenge *c)
{struct fake *f=u;assert(c->number==123456&&c->peer[0]==1);f->approved=1;return 1;}
static int cancel(void *u){struct fake *f=u;return f->cancel_after_auth&&f->encrypted;}
int main(void)
{
    struct fake f;struct bt_pair_bond b;uint8_t peer[6];char temp[]="/tmp/cic-pair-XXXXXX",path[128],display[BT_PAIR_NAME_SIZE];struct stat st;
    policy();memset(&f,0,sizeof(f));f.usb.send_cmd=send;f.usb.recv_evt=recv;f.usb.recv_acl=recv_acl;f.usb.send_acl=send_acl;
    assert(!bt_pair_run_named(&f.usb,"CIC",NULL,30000,decide,cancel,&f,&b,display)&&b.type==8&&f.sdp_answer==1);
    assert(!strcmp(display,"HONOR Magic6 Pro"));
    /* Authenticated phone may close its ACL before SDP is finished. */
    memset(&f,0,sizeof f);f.usb.send_cmd=send;f.usb.recv_evt=recv;f.usb.recv_acl=recv_acl;f.usb.send_acl=send_acl;f.fail_after_auth=1;
    assert(!bt_pair_run_named(&f.usb,"CIC",NULL,30000,decide,cancel,&f,&b,NULL)&&b.type==8);
    memset(&f,0,sizeof f);f.usb.send_cmd=send;f.usb.recv_evt=recv;f.usb.recv_acl=recv_acl;f.usb.send_acl=send_acl;f.cancel_after_auth=1;
    {struct bt_pair_bond rejected;assert(bt_pair_run_named(&f.usb,"CIC",NULL,30000,decide,cancel,&f,&rejected,NULL)<0&&rejected.type==0);}
    assert(mkdtemp(temp));assert(!bt_pair_store_new(temp,&b));
    assert(!bt_pair_store_set_name(temp,b.peer,display));
    assert(!bt_pair_store_name(temp,b.peer,display)&&!strcmp(display,"HONOR Magic6 Pro"));
    assert(bt_pair_store_set_name(temp,b.peer,"bad\nname")<0);
    snprintf(path,sizeof(path),"%s/bt_bonds.txt",temp);
    assert(!stat(path,&st)&&(st.st_mode&0777)==0600);
    assert(!bt_pair_store_peer(temp,peer)&&!memcmp(peer,b.peer,6));
    assert(bt_pair_store_new(temp,&b)<0);
    { struct bt_pair_bond second=b;uint8_t peers[BT_PAIR_MAX_SAVED][6];
      second.peer[0]=42;second.key[0]=99;
      assert(!bt_pair_store_enroll(temp,&second));
      assert(bt_pair_store_peers(temp,peers)==2&&!memcmp(peers[0],second.peer,6)&&!memcmp(peers[1],b.peer,6));
      b.key[0]=77;assert(!bt_pair_store_enroll(temp,&b));
      assert(bt_pair_store_count(temp)==2&&!bt_pair_store_peer(temp,peer)&&!memcmp(peer,b.peer,6));
      for(unsigned i=2;i<BT_PAIR_MAX_SAVED;i++){second.peer[0]=(uint8_t)(50+i);assert(!bt_pair_store_enroll(temp,&second));}
      second.peer[0]=90;assert(bt_pair_store_enroll(temp,&second)<0&&bt_pair_store_count(temp)==BT_PAIR_MAX_SAVED);
      bt_pair_clear(&second,sizeof second);
    }
    {uint8_t peers[BT_PAIR_MAX_SAVED][6],selected[6],unknown[6]={90,1,1,1,1,1};
     char pref[128];int n=bt_pair_store_peers(temp,peers);assert(n==BT_PAIR_MAX_SAVED);
     assert(bt_pair_store_target(temp,selected)==0&&!memcmp(peers[0],selected,6));
     assert(bt_pair_store_set_preference(temp,unknown)<0);
     assert(!bt_pair_store_set_preference(temp,b.peer));
     assert(bt_pair_store_preference(temp,selected)==1&&!memcmp(selected,b.peer,6));
     assert(bt_pair_store_target(temp,selected)==1&&!memcmp(selected,b.peer,6));
     assert(!bt_pair_store_forget(temp,b.peer)&&bt_pair_store_count(temp)==n-1);
     assert(bt_pair_store_name(temp,b.peer,display)<0);
     assert(bt_pair_store_preference(temp,selected)==0);
     assert(!bt_pair_store_enroll(temp,&b)&&!bt_pair_store_set_preference(temp,b.peer));
     assert(!bt_pair_store_forget(temp,peers[0])&&bt_pair_store_count(temp)==n-1);
     assert(bt_pair_store_target(temp,selected)==1&&!memcmp(selected,b.peer,6));
     snprintf(pref,sizeof pref,"%s/bt_preferred.txt",temp);
     assert(!stat(pref,&st)&&(st.st_mode&0777)==0600);
     assert(!chmod(pref,0644)&&bt_pair_store_target(temp,selected)<0);
     assert(bt_pair_store_set_preference(temp,NULL)<0);
     assert(!chmod(pref,0600)&&!bt_pair_store_set_preference(temp,NULL));
     assert(bt_pair_store_preference(temp,selected)==0);
     assert(!symlink(path,pref)&&bt_pair_store_target(temp,selected)<0);
     assert(bt_pair_store_set_preference(temp,NULL)<0);assert(!unlink(pref));
     while((n=bt_pair_store_peers(temp,peers))>0)assert(!bt_pair_store_forget(temp,peers[0]));
     assert(n==0&&access(path,F_OK)<0&&bt_pair_store_target(temp,selected)<0);
     assert(!bt_pair_store_enroll(temp,&b)&&bt_pair_store_count(temp)==1);
    }
    assert(!chmod(path,0644)&&bt_pair_store_peer(temp,peer)<0);
    assert(!chmod(path,0600));int fd=open(path,O_WRONLY|O_APPEND);assert(fd>=0&&write(fd,"x",1)==1);close(fd);
    assert(bt_pair_store_peer(temp,peer)<0);assert(bt_pair_store_enroll(temp,&b)<0);
    assert(!bt_pair_store_set_preference(temp,NULL));unlink(path);rmdir(temp);
    bt_pair_clear(&b,sizeof(b));
    puts("numeric comparison policy, fake HCI worker, authenticated private bond store: OK");
    return 0;
}
