#include "bt_pair_store.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#define ROW 53
static int hexval(char c)
{
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
static int valid(const struct bt_pair_bond *b)
{
    unsigned i,k=0,a=0,all=255;
    if(!b||(b->type!=5&&b->type!=8))return 0;
    for(i=0;i<16;i++)k|=b->key[i];
    for(i=0;i<6;i++){a|=b->peer[i];all&=b->peer[i];}
    return k&&a&&all!=255;
}
static int parse(const char *p,struct bt_pair_bond *b)
{
    unsigned i;
    if(p[17]!=' '||p[50]!=' '||(p[51]!='5'&&p[51]!='8')||p[52]!='\n')return -1;
    for(i=0;i<6;i++){
        int a=hexval(p[3*i]),v=hexval(p[3*i+1]);
        if(a<0||v<0||(i<5&&p[3*i+2]!=':'))return -1;
        b->peer[i]=(uint8_t)(a*16+v);
    }
    for(i=0;i<16;i++){
        int a=hexval(p[18+2*i]),v=hexval(p[19+2*i]);
        if(a<0||v<0)return -1;
        b->key[i]=(uint8_t)(a*16+v);
    }
    b->type=(uint8_t)(p[51]-'0');return valid(b)?0:-1;
}
static int path_ok(const char *dir,char target[512])
{
    struct stat s;
    if(!dir||dir[0]!='/'||strlen(dir)>255||lstat(dir,&s)||!S_ISDIR(s.st_mode)||s.st_uid!=geteuid()||(s.st_mode&077))return 0;
    snprintf(target,512,"%s/bt_bonds.txt",dir);return 1;
}
/* 0 missing, positive count, -1 untrusted/malformed. Reads whole bounded file. */
static int load(const char *dir,struct bt_pair_bond *b)
{
    struct stat s,named;char target[512],lines[BT_PAIR_MAX_SAVED*ROW+1];
    int fd=-1,rc=-1,flags=O_RDONLY;unsigned used=0,i,j;
    if(!path_ok(dir,target))return -1;
    if(lstat(target,&named))return errno==ENOENT?0:-1;
    if(!S_ISREG(named.st_mode))return -1;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
    fd=open(target,flags);if(fd<0)return -1;
    if(fstat(fd,&s)||!S_ISREG(s.st_mode)||s.st_dev!=named.st_dev||s.st_ino!=named.st_ino||s.st_uid!=geteuid()||(s.st_mode&077)||s.st_nlink!=1)goto done;
    while(used<sizeof(lines)){
        ssize_t n=read(fd,lines+used,sizeof(lines)-used);
        if(n<0&&errno==EINTR)continue;
        if(n<0)goto done;
        if(!n)break;
        used+=(unsigned)n;
    }
    if(!used||used%ROW||used>BT_PAIR_MAX_SAVED*ROW)goto done;
    for(i=0;i<used/ROW;i++){
        if(parse(lines+i*ROW,&b[i]))goto done;
        for(j=0;j<i;j++)if(!memcmp(b[j].peer,b[i].peer,6))goto done;
    }
    rc=(int)(used/ROW);
done:
    close(fd);bt_pair_clear(lines,sizeof(lines));return rc;
}
static int write_row(int fd,const struct bt_pair_bond *b)
{
    char line[ROW+1];unsigned i,n=0;int rc=-1;
    if(snprintf(line,sizeof line,"%02X:%02X:%02X:%02X:%02X:%02X ",b->peer[0],b->peer[1],b->peer[2],b->peer[3],b->peer[4],b->peer[5])!=18)goto done;
    for(i=0;i<16;i++)if(snprintf(line+18+2*i,sizeof(line)-18-2*i,"%02x",b->key[i])!=2)goto done;
    if(snprintf(line+50,sizeof(line)-50," %u\n",(unsigned)b->type)!=3)goto done;
    while(n<ROW){ssize_t w=write(fd,line+n,ROW-n);if(w<0&&errno==EINTR)continue;if(w<=0)goto done;n+=(unsigned)w;}
    rc=0;
done:
    bt_pair_clear(line,sizeof line);return rc;
}
static int store(const char *dir,const struct bt_pair_bond *b,int add)
{
    struct bt_pair_bond old[BT_PAIR_MAX_SAVED];char target[512],tmp[512];
    int count,i,exists=0,fd=-1,rc=-1;
    if(!valid(b)||!path_ok(dir,target))return -1;
    count=load(dir,old);
    if(count<0||(!add&&count))goto clear;
    for(i=0;i<count;i++)if(!memcmp(old[i].peer,b->peer,6))exists=1;
    if(count==BT_PAIR_MAX_SAVED&&!exists)goto clear; /* never silently evict */
    snprintf(tmp,sizeof tmp,"%s/.bt-bond-XXXXXX",dir);
    fd=mkstemp(tmp);if(fd<0)goto clear;
    if(fchmod(fd,0600)||write_row(fd,b))goto done;
    for(i=0;i<count;i++)if(memcmp(old[i].peer,b->peer,6)&&write_row(fd,&old[i]))goto done;
    if(fsync(fd))goto done;
    if(close(fd)){fd=-1;goto done;}fd=-1;
    /* Writers hold the exclusive pairing radio lock. Publish only after fsync. */
    if(count?rename(tmp,target):link(tmp,target))goto done;
    rc=0;
done:
    if(fd>=0)close(fd);
    unlink(tmp);
clear:
    bt_pair_clear(old,sizeof old);return rc;
}
int bt_pair_store_new(const char *dir,const struct bt_pair_bond *b){return store(dir,b,0);}
int bt_pair_store_enroll(const char *dir,const struct bt_pair_bond *b){return store(dir,b,1);}
int bt_pair_store_count(const char *dir){struct bt_pair_bond b[BT_PAIR_MAX_SAVED];int n=load(dir,b);bt_pair_clear(b,sizeof b);return n;}
int bt_pair_store_peer(const char *dir,uint8_t peer[6])
{
    struct bt_pair_bond b[BT_PAIR_MAX_SAVED];int n=load(dir,b);
    if(n>0&&peer)memcpy(peer,b[0].peer,6);
    bt_pair_clear(b,sizeof b);return n>0&&peer?0:-1;
}

int bt_pair_store_peers(const char *dir,uint8_t peers[BT_PAIR_MAX_SAVED][6])
{
    struct bt_pair_bond b[BT_PAIR_MAX_SAVED];int i,n=load(dir,b);
    if(!peers)n=-1;
    for(i=0;i<n;i++)memcpy(peers[i],b[i].peer,6);
    bt_pair_clear(b,sizeof b);return n;
}
