#include "bt_pair_store.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
int bt_pair_store_new(const char *dir,const struct bt_pair_bond *b)
{
    struct stat s;
    char tmp[512],target[512],line[80];
    unsigned i,any=0,mac_any=0,mac_all=255,used=0;
    int fd=-1,rc=-1,n;
    if(!dir||dir[0]!='/'||strlen(dir)>255||!b||(b->type!=5&&b->type!=8)||
       lstat(dir,&s)||!S_ISDIR(s.st_mode)||s.st_uid!=geteuid()||(s.st_mode&077))return -1;
    for(i=0;i<16;i++)any|=b->key[i];
    for(i=0;i<6;i++){mac_any|=b->peer[i];mac_all&=b->peer[i];}
    if(!any||!mac_any||mac_all==255)return -1;
    snprintf(target,sizeof(target),"%s/bt_bonds.txt",dir);
    if(lstat(target,&s)==0||errno!=ENOENT)return -1;
    snprintf(tmp,sizeof(tmp),"%s/.bt-bond-XXXXXX",dir);
    fd=mkstemp(tmp);if(fd<0)return -1;
    if(fchmod(fd,0600))goto done;
    n=snprintf(line,sizeof(line),"%02X:%02X:%02X:%02X:%02X:%02X ",
        b->peer[0],b->peer[1],b->peer[2],b->peer[3],b->peer[4],b->peer[5]);
    if(n!=18)goto done;
    used=(unsigned)n;
    for(i=0;i<16;i++){
        n=snprintf(line+used,sizeof(line)-used,"%02x",b->key[i]);
        if(n!=2)goto done;
        used+=2;
    }
    n=snprintf(line+used,sizeof(line)-used," %u\n",b->type);
    if(n<0||(unsigned)n>=sizeof(line)-used)goto done;
    used+=(unsigned)n;
    for(i=0;i<used;){
        ssize_t w=write(fd,line+i,used-i);
        if(w<0&&errno==EINTR)continue;
        if(w<=0)goto done;
        i+=(unsigned)w;
    }
    if(fsync(fd))goto done;
    if(close(fd)){fd=-1;goto done;}
    fd=-1;
    /* Atomic no-replace publication; unlike rename(), cannot clobber a bond. */
    if(link(tmp,target))goto done;
    rc=0;
done:
    if(fd>=0)close(fd);
    unlink(tmp);bt_pair_clear(line,sizeof(line));
    return rc;
}
static int hexval(char c)
{
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
int bt_pair_store_peer(const char *dir,uint8_t peer[6])
{
    struct stat s,named;char target[512],line[80];uint8_t addr[6];
    int fd=-1,rc=-1,flags=O_RDONLY;unsigned used=0,i,any=0,all=255,key_any=0;
    if(!dir||dir[0]!='/'||strlen(dir)>255||!peer||lstat(dir,&s)||
       !S_ISDIR(s.st_mode)||s.st_uid!=geteuid()||(s.st_mode&077))return -1;
    snprintf(target,sizeof(target),"%s/bt_bonds.txt",dir);
    if(lstat(target,&named)||!S_ISREG(named.st_mode))return -1;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
    fd=open(target,flags);if(fd<0)return -1;
    if(fstat(fd,&s)||!S_ISREG(s.st_mode)||s.st_ino!=named.st_ino||s.st_dev!=named.st_dev||
       s.st_uid!=geteuid()||(s.st_mode&077)||s.st_nlink!=1)goto done;
    while(used<sizeof(line)){
        ssize_t n=read(fd,line+used,sizeof(line)-used);
        if(n<0&&errno==EINTR)continue;
        if(n<0)goto done;
        if(!n)break;
        used+=(unsigned)n;
    }
    if(used!=53||line[17]!=' '||line[50]!=' '||(line[51]!='5'&&line[51]!='8')||line[52]!='\n')goto done;
    for(i=0;i<6;i++){
        int a=hexval(line[i*3]),b=hexval(line[i*3+1]);
        if(a<0||b<0||(i<5&&line[i*3+2]!=':'))goto done;
        addr[i]=(uint8_t)(a*16+b);any|=addr[i];all&=addr[i];
    }
    for(i=18;i<50;i++){int v=hexval(line[i]);if(v<0)goto done;key_any|=(unsigned)v;}
    if(!any||all==255||!key_any)goto done;
    memcpy(peer,addr,6);rc=0;
done:
    close(fd);bt_pair_clear(line,sizeof(line));return rc;
}
