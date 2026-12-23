#include "bt_pairing.h"
#include <string.h>
/* Bluetooth Core Vol 4 Part E: SSP and HCI BR/EDR events/commands. */
enum { ACCEPT=0x0409, REJECT=0x040a, DISCONNECT=0x0406, KEY_NEG=0x040c,
    AUTH=0x0411, ENCRYPT=0x0413, PIN_NEG=0x040e, IO_REPLY=0x042b,
    CONFIRM_REPLY=0x042c, CONFIRM_NEG=0x042d, PASSKEY_NEG=0x042f,
    OOB_NEG=0x0433, IO_NEG=0x0434, SCAN=0x0c1a };
void bt_pair_clear(void *p,size_t n){volatile uint8_t *b=p;while(n--)*b++=0;}
static unsigned le16(const uint8_t *b){return b[0]|((unsigned)b[1]<<8);}
static int peer(const struct bt_pairing *s,const uint8_t *p)
{return !memcmp(s->peer_le,p,6);}
static int valid_peer(const uint8_t *p)
{
    unsigned i,any=0,all=255;
    for(i=0;i<6;i++){any|=p[i];all&=p[i];}
    return any&&all!=255;
}
static void disconnect(struct bt_pairing *s,unsigned handle)
{
    uint8_t b[3]={(uint8_t)handle,(uint8_t)(handle>>8),0x13};
    (void)s->send(s->user,DISCONNECT,b,3);
}
static void end(struct bt_pairing *s)
{
    uint8_t off=0;
    if(s->phase==BT_PAIR_FAILED||s->phase==BT_PAIR_READY||s->phase==BT_PAIR_IDLE)return;
    if(s->phase==BT_PAIR_CONFIRM)(void)s->send(s->user,CONFIRM_NEG,s->peer_le,6);
    s->phase=BT_PAIR_FAILED;
    if(s->connected)disconnect(s,s->handle);
    (void)s->send(s->user,SCAN,&off,1);
    bt_pair_clear(s->key,sizeof(s->key));s->key_seen=0;
}
static int command(struct bt_pairing *s,unsigned op,const uint8_t *b,unsigned n)
{
    if(s->send(s->user,(uint16_t)op,b,n)){end(s);return -1;}
    return 0;
}
int bt_pair_begin(struct bt_pairing *s,bt_pair_cmd send,void *u,uint32_t now,unsigned window)
{
    if(!s||!send||window<1000||window>120000)return -1;
    memset(s,0,sizeof(*s));s->send=send;s->user=u;s->start=now;s->window=window;
    s->phase=BT_PAIR_WAIT_PHONE;
    return 0;
}
void bt_pair_tick(struct bt_pairing *s,uint32_t now)
{
    if(!s)return;
    if(now-s->start>=s->window||
       (s->phase==BT_PAIR_CONFIRM&&now-s->confirm_start>=20000u))end(s);
}
static void maybe_ready(struct bt_pairing *s)
{
    if(s->phase==BT_PAIR_AUTHORIZING&&s->confirmed&&s->ssp&&s->auth&&s->encrypted&&s->key_seen)
        s->phase=BT_PAIR_READY;
}
static void reject(struct bt_pairing *s,const uint8_t *p,unsigned op)
{
    uint8_t b[7];memcpy(b,p,6);b[6]=0x0f;
    (void)s->send(s->user,(uint16_t)op,b,op==REJECT||op==IO_NEG?7:6);
}
void bt_pair_event(struct bt_pairing *s,const uint8_t *evt,size_t len,uint32_t now)
{
    const uint8_t *p;unsigned code,n,handle,op,status;
    if(!s||!evt||len<2||s->phase==BT_PAIR_IDLE)return;
    bt_pair_tick(s,now);
    code=evt[0];n=evt[1];p=evt+2;
    if(n+2u!=len)return;
    /* A second device is never a replacement candidate. */
    if(code==4&&n>=10){
        uint8_t b[7];
        if(s->phase!=BT_PAIR_WAIT_PHONE||p[9]!=1||!valid_peer(p)){reject(s,p,REJECT);return;}
        memcpy(s->peer_le,p,6);s->phase=BT_PAIR_CONNECTING;
        memcpy(b,p,6);b[6]=1;(void)command(s,ACCEPT,b,7);return;
    }
    if(code==3&&n>=11){
        uint8_t b[2];
        handle=le16(p+1)&0xfff;
        if(s->phase!=BT_PAIR_CONNECTING||!peer(s,p+3)||p[9]!=1){
            if(!p[0]&&(!s->connected||handle!=s->handle))disconnect(s,handle);
            return;
        }
        if(p[0]){end(s);return;}
        s->connected=1;s->handle=(uint16_t)handle;s->phase=BT_PAIR_NEGOTIATING;
        b[0]=(uint8_t)handle;b[1]=(uint8_t)(handle>>8);
        (void)command(s,AUTH,b,2);return;
    }
    if(s->phase==BT_PAIR_FAILED||s->phase==BT_PAIR_READY){
        if(code==0x33&&n>=6)reject(s,p,CONFIRM_NEG);
        else if(code==0x31&&n>=6)reject(s,p,IO_NEG);
        else if(code==0x17&&n>=6)reject(s,p,KEY_NEG);
        return;
    }
    if(code==0x0e&&n>=4){op=le16(p+1);status=p[3];}
    else if(code==0x0f&&n>=4){op=le16(p+2);status=p[0];}
    else {op=0;status=0;}
    if(status&&(op==ACCEPT||op==AUTH||op==ENCRYPT||op==IO_REPLY||op==CONFIRM_REPLY||op==KEY_NEG||op==SCAN)){
        end(s);return;
    }
    if(code==0x17&&n>=6){ /* Always force fresh SSP, never reuse existing key. */
        reject(s,p,KEY_NEG);return;
    }
    if((code==0x16||code==0x34||code==0x35)&&n>=6){
        reject(s,p,code==0x16?PIN_NEG:code==0x34?PASSKEY_NEG:OOB_NEG);
        if(peer(s,p))end(s);
        return;
    }
    if(code==0x31&&n>=6){
        uint8_t b[9];
        if(s->phase!=BT_PAIR_NEGOTIATING||!s->connected||!peer(s,p)||s->local_io){
            reject(s,p,IO_NEG);if(peer(s,p))end(s);return;
        }
        memcpy(b,p,6);b[6]=1; /* DisplayYesNo */
        b[7]=0;b[8]=5; /* General Bonding, MITM required */
        if(!command(s,IO_REPLY,b,9))s->local_io=1;
    }else if(code==0x32&&n>=9&&peer(s,p)){
        if(s->phase!=BT_PAIR_NEGOTIATING||!s->connected||s->remote_io||p[6]!=1||p[7]||p[8]>5){end(s);return;}
        s->remote_io=1; /* only DisplayYesNo, no Just Works or OOB */
    }else if(code==0x33&&n>=6){
        uint32_t value=0;
        if(n==10)value=(uint32_t)p[6]|((uint32_t)p[7]<<8)|((uint32_t)p[8]<<16)|((uint32_t)p[9]<<24);
        if(n!=10||s->phase!=BT_PAIR_NEGOTIATING||!peer(s,p)||!s->local_io||!s->remote_io||value>999999){
            reject(s,p,CONFIRM_NEG);if(peer(s,p))end(s);return;
        }
        s->number=value;s->confirm_start=now;s->phase=BT_PAIR_CONFIRM;
    }else if(code==0x36&&n>=7&&peer(s,p+1)){
        if(s->phase!=BT_PAIR_AUTHORIZING||!s->confirmed||p[0]||s->ssp){end(s);return;}
        s->ssp=1;
    }else if(code==0x18&&n>=23&&peer(s,p)){
        unsigned i,any=0;
        for(i=0;i<16;i++)any|=p[i+6];
        if(s->phase!=BT_PAIR_AUTHORIZING||!s->confirmed||s->key_seen||!any||(p[22]!=5&&p[22]!=8)){end(s);return;}
        memcpy(s->key,p+6,16);s->key_type=p[22];s->key_seen=1;
    }else if(code==6&&n>=3&&s->connected&&(le16(p+1)&0xfff)==s->handle){
        uint8_t enc[3]={(uint8_t)s->handle,(uint8_t)(s->handle>>8),1};
        if(s->phase!=BT_PAIR_AUTHORIZING||!s->confirmed||p[0]||s->auth){end(s);return;}
        s->auth=1;(void)command(s,ENCRYPT,enc,3);
    }else if(code==8&&n>=4&&s->connected&&(le16(p+1)&0xfff)==s->handle){
        if(s->phase!=BT_PAIR_AUTHORIZING||!s->auth||p[0]||(p[3]!=1&&p[3]!=2)){end(s);return;}
        s->encrypted=1;
    }else if(code==5&&n>=4&&s->connected&&(le16(p+1)&0xfff)==s->handle){
        s->connected=0;end(s);return;
    }
    maybe_ready(s);
}
int bt_pair_get_challenge(const struct bt_pairing *s,struct bt_pair_challenge *c)
{
    unsigned i;
    if(!s||!c||s->phase!=BT_PAIR_CONFIRM)return 0;
    for(i=0;i<6;i++)c->peer[i]=s->peer_le[5-i];
    c->number=s->number;return 1;
}
int bt_pair_decide(struct bt_pairing *s,const struct bt_pair_challenge *c,int yes,uint32_t now)
{
    struct bt_pair_challenge actual;
    if(!s)return -1;
    bt_pair_tick(s,now);
    if(!c||!bt_pair_get_challenge(s,&actual))return -1;
    if(!yes||actual.number!=c->number||memcmp(actual.peer,c->peer,6)){end(s);return -1;}
    if(command(s,CONFIRM_REPLY,s->peer_le,6))return -1;
    s->confirmed=1;s->phase=BT_PAIR_AUTHORIZING;return 0;
}
int bt_pair_get_bond(const struct bt_pairing *s,struct bt_pair_bond *b)
{
    unsigned i;
    if(!s||!b||s->phase!=BT_PAIR_READY)return -1;
    for(i=0;i<6;i++)b->peer[i]=s->peer_le[5-i];
    memcpy(b->key,s->key,16);b->type=s->key_type;return 0;
}
void bt_pair_cancel(struct bt_pairing *s){if(s)end(s);}
