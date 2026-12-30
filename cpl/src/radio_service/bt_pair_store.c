#include "bt_pair_store.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#define ROW 53
/* Standalone store: no dependency on radio pairing transport. */
static void store_clear(void *p,size_t n){volatile unsigned char *q=p;while(n--)*q++=0;}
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
    close(fd);store_clear(lines,sizeof(lines));return rc;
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
    store_clear(line,sizeof line);return rc;
}
static int publish(const char *dir,const struct bt_pair_bond *rows,int count,int replace)
{
    char target[512],tmp[512];int i,fd=-1,rc=-1;
    if(!path_ok(dir,target))return -1;
    if(!count)return replace?unlink(target):-1;
    snprintf(tmp,sizeof tmp,"%s/.bt-bond-XXXXXX",dir);
    fd=mkstemp(tmp);if(fd<0)return -1;
    if(fchmod(fd,0600))goto done;
    for(i=0;i<count;i++)if(write_row(fd,&rows[i]))goto done;
    if(fsync(fd))goto done;
    if(close(fd)){fd=-1;goto done;}fd=-1;
    /* QNX media may support atomic rename but not hard links. All callers
     * hold the shared exclusive radio lock; the directory is owner-private.
     * Recheck absence for first enrollment, so no existing bond is replaced. */
    if(!replace){
        struct stat st;
        if(!lstat(target,&st)||errno!=ENOENT)goto done;
    }
    if(rename(tmp,target))goto done;
    rc=0;
done:
    if(fd>=0)close(fd);
    unlink(tmp);return rc;
}
static int store(const char *dir,const struct bt_pair_bond *b,int add)
{
    struct bt_pair_bond old[BT_PAIR_MAX_SAVED],rows[BT_PAIR_MAX_SAVED];
    int count,i,exists=0,n=1,rc=-1;
    if(!valid(b))return -1;
    count=load(dir,old);
    if(count<0||(!add&&count))goto clear;
    for(i=0;i<count;i++)if(!memcmp(old[i].peer,b->peer,6))exists=1;
    if(count==BT_PAIR_MAX_SAVED&&!exists)goto clear;
    rows[0]=*b;
    for(i=0;i<count;i++)if(memcmp(old[i].peer,b->peer,6))rows[n++]=old[i];
    /* Orphan display metadata from a previous reset is never inherited by
     * a newly enrolled MAC. Names do not affect authenticated admission. */
    if(!exists)(void)bt_pair_store_set_name(dir,b->peer,NULL);
    rc=publish(dir,rows,n,count>0);
clear:
    store_clear(old,sizeof old);store_clear(rows,sizeof rows);return rc;
}

int bt_pair_store_new(const char *dir,const struct bt_pair_bond *b){return store(dir,b,0);}
int bt_pair_store_enroll(const char *dir,const struct bt_pair_bond *b){return store(dir,b,1);}
int bt_pair_store_count(const char *dir){struct bt_pair_bond b[BT_PAIR_MAX_SAVED];int n=load(dir,b);store_clear(b,sizeof b);return n;}
int bt_pair_store_peer(const char *dir,uint8_t peer[6])
{
    struct bt_pair_bond b[BT_PAIR_MAX_SAVED];int n=load(dir,b);
    if(n>0&&peer)memcpy(peer,b[0].peer,6);
    store_clear(b,sizeof b);return n>0&&peer?0:-1;
}

int bt_pair_store_peers(const char *dir,uint8_t peers[BT_PAIR_MAX_SAVED][6])
{
    struct bt_pair_bond b[BT_PAIR_MAX_SAVED];int i,n=load(dir,b);
    if(!peers)n=-1;
    for(i=0;i<n;i++)memcpy(peers[i],b[i].peer,6);
    store_clear(b,sizeof b);return n;
}

/* Preference is metadata only (no link key). A corrupt/stale or insecure
 * selector is never interpreted as automatic admission. Caller holds the
 * same exclusive radio lock for preference updates and bond mutation. */
static int pref_path(const char *dir,char path[512])
{
    if(!path_ok(dir,path))return 0;
    snprintf(path,512,"%s/bt_preferred.txt",dir);return 1;
}
int bt_pair_store_parse_peer(const char *text,uint8_t peer[6])
{
    unsigned i,k=0,all=255;uint8_t decoded[6];
    if(!text||!peer||strlen(text)!=17)return -1;
    for(i=0;i<6;i++){
        int a=hexval(text[i*3]),b=hexval(text[i*3+1]);
        if(a<0||b<0||(i<5&&text[i*3+2]!=':'))return -1;
        decoded[i]=(uint8_t)(a*16+b);k|=decoded[i];all&=decoded[i];
    }
    if(!k||all==255)return -1;
    memcpy(peer,decoded,6);return 0;
}
static int pref_read(const char *dir,uint8_t peer[6])
{
    struct stat s,named;char path[512],line[19];unsigned used=0;
    int fd,rc=-1,flags=O_RDONLY;
    if(!pref_path(dir,path))return -1;
    if(lstat(path,&named))return errno==ENOENT?0:-1;
    if(!S_ISREG(named.st_mode))return -1;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
    fd=open(path,flags);if(fd<0)return -1;
    if(fstat(fd,&s)||!S_ISREG(s.st_mode)||s.st_dev!=named.st_dev||s.st_ino!=named.st_ino||
       s.st_uid!=geteuid()||(s.st_mode&077)||s.st_nlink!=1)goto done;
    while(used<sizeof line){
        ssize_t n=read(fd,line+used,sizeof line-used);
        if(n<0&&errno==EINTR)continue;
        if(n<0)goto done;
        if(!n)break;
        used+=(unsigned)n;
    }
    if(used!=18||line[17]!='\n')goto done;
    line[17]=0;if(!bt_pair_store_parse_peer(line,peer))rc=1;
done:
    close(fd);return rc;
}
static int find_peer(const struct bt_pair_bond *rows,int count,const uint8_t peer[6])
{
    int i;for(i=0;i<count;i++)if(!memcmp(rows[i].peer,peer,6))return i;
    return -1;
}
/* Inspect mode even with zero bonds. Auto leaves peer output zero. */
int bt_pair_store_preference(const char *dir,uint8_t peer[6])
{
    struct bt_pair_bond rows[BT_PAIR_MAX_SAVED];uint8_t p[6];int n,rc=-1;
    if(!peer)return -1;
    n=load(dir,rows);
    if(n>=0){
        rc=pref_read(dir,p);
        if(rc==1&&find_peer(rows,n,p)<0)rc=-1;
        if(rc==1)memcpy(peer,p,6);
        else if(rc==0)memset(peer,0,6);
    }
    store_clear(rows,sizeof rows);return rc;
}
/* Resolve active preference and representative address under radio lock.
 * 0 means auto-any saved peer, 1 means restrict to exact selected peer. */
int bt_pair_store_target(const char *dir,uint8_t peer[6])
{
    struct bt_pair_bond rows[BT_PAIR_MAX_SAVED];uint8_t p[6];int n,rc=-1;
    if(!peer)return -1;
    n=load(dir,rows);
    if(n>0){
        rc=pref_read(dir,p);
        if(rc==1&&find_peer(rows,n,p)<0)rc=-1;
        if(rc==1)memcpy(peer,p,6);
        else if(rc==0)memcpy(peer,rows[0].peer,6);
    }
    store_clear(rows,sizeof rows);return rc;
}
int bt_pair_store_set_preference(const char *dir,const uint8_t peer[6])
{
    struct bt_pair_bond rows[BT_PAIR_MAX_SAVED];char path[512],tmp[512],line[19];struct stat s;
    int n,fd=-1,rc=-1,off=0;
    if(!pref_path(dir,path))return -1;
    /* Auto recovery must not depend on a parseable bond file. */
    n=peer?load(dir,rows):0;
    if(n<0)goto clear;
    /* A reset may repair stale/malformed private metadata, never a symlink
     * or untrusted file. All metadata changes are explicit local actions. */
    if(lstat(path,&s)==0){
        if(!S_ISREG(s.st_mode)||s.st_uid!=geteuid()||(s.st_mode&077)||s.st_nlink!=1)goto clear;
    }else if(errno!=ENOENT)goto clear;
    if(!peer){rc=unlink(path)==0||errno==ENOENT?0:-1;goto clear;}
    if(find_peer(rows,n,peer)<0)goto clear;
    if(snprintf(line,sizeof line,"%02X:%02X:%02X:%02X:%02X:%02X\n",peer[0],peer[1],peer[2],peer[3],peer[4],peer[5])!=18)goto clear;
    snprintf(tmp,sizeof tmp,"%s/.bt-pref-XXXXXX",dir);
    fd=mkstemp(tmp);if(fd<0)goto clear;
    if(fchmod(fd,0600))goto done;
    while(off<18){ssize_t w=write(fd,line+off,18-off);if(w<0&&errno==EINTR)continue;if(w<=0)goto done;off+=(int)w;}
    if(fsync(fd))goto done;
    if(close(fd)){fd=-1;goto done;}fd=-1;
    if(!rename(tmp,path))rc=0;
done:
    if(fd>=0)close(fd);
    unlink(tmp);
clear:
    store_clear(rows,sizeof rows);return rc;
}
/* Display metadata is not authentication evidence. Stored separately to
 * preserve the tested 53-byte bond format and compatibility with the radio. */
static int name_path(const char *dir,const uint8_t peer[6],char path[512])
{
    if(!peer||!path_ok(dir,path))return 0;
    snprintf(path,512,"%s/bt_name_%02X%02X%02X%02X%02X%02X.txt",dir,
        peer[0],peer[1],peer[2],peer[3],peer[4],peer[5]);return 1;
}
static int name_trusted(const struct stat *s)
{
    return S_ISREG(s->st_mode)&&s->st_uid==geteuid()&&!(s->st_mode&077)&&s->st_nlink==1;
}
static int name_valid(const char *s,unsigned n)
{
    unsigned i;if(!n||n>=BT_PAIR_NAME_SIZE)return 0;
    for(i=0;i<n;i++)if((unsigned char)s[i]<32||(unsigned char)s[i]>126)return 0;
    return 1;
}
int bt_pair_store_name(const char *dir,const uint8_t peer[6],char name[BT_PAIR_NAME_SIZE])
{
    char path[512],buf[BT_PAIR_NAME_SIZE];struct stat named,s;
    int fd,flags=O_RDONLY,rc=-1;unsigned used=0;
    if(!name)return -1;
    name[0]=0;
    if(!name_path(dir,peer,path)||lstat(path,&named)||!name_trusted(&named))return -1;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
    fd=open(path,flags);if(fd<0)return -1;
    if(fstat(fd,&s)||!name_trusted(&s)||s.st_dev!=named.st_dev||s.st_ino!=named.st_ino)goto done;
    while(used<sizeof buf){
        ssize_t n=read(fd,buf+used,sizeof buf-used);
        if(n<0&&errno==EINTR)continue;
        if(n<0)goto done;
        if(!n)break;
        used+=(unsigned)n;
    }
    if(name_valid(buf,used)){memcpy(name,buf,used);name[used]=0;rc=0;}
done:
    close(fd);return rc;
}
int bt_pair_store_set_name(const char *dir,const uint8_t peer[6],const char *name)
{
    char path[512],tmp[512];struct stat s;int fd,rc=-1;unsigned n,off=0;
    if(!name_path(dir,peer,path))return -1;
    if(lstat(path,&s)==0){if(!name_trusted(&s))return -1;}
    else if(errno!=ENOENT)return -1;
    if(!name||!name[0])return unlink(path)==0||errno==ENOENT?0:-1;
    n=(unsigned)strlen(name);if(!name_valid(name,n))return -1;
    snprintf(tmp,sizeof tmp,"%s/.bt-name-XXXXXX",dir);
    fd=mkstemp(tmp);if(fd<0)return -1;
    if(fchmod(fd,0600))goto done;
    while(off<n){ssize_t w=write(fd,name+off,n-off);if(w<0&&errno==EINTR)continue;if(w<=0)goto done;off+=(unsigned)w;}
    if(fsync(fd))goto done;
    if(close(fd)){fd=-1;goto done;}fd=-1;
    if(!rename(tmp,path))rc=0;
done:
    if(fd>=0)close(fd);
    unlink(tmp);return rc;
}
int bt_pair_store_forget(const char *dir,const uint8_t peer[6])
{
    struct bt_pair_bond rows[BT_PAIR_MAX_SAVED];uint8_t selected[6];int n,i,mode,rc=-1;
    if(!peer)return -1;
    n=load(dir,rows);if(n<=0)goto clear;
    i=find_peer(rows,n,peer);if(i<0)goto clear;
    mode=pref_read(dir,selected);
    /* Forgetting a selected phone or repairing a stale selector switches to
     * automatic mode before publishing removal. Never silently follow links. */
    if(mode<0||(mode==1&&(find_peer(rows,n,selected)<0||!memcmp(selected,peer,6)))){
        if(bt_pair_store_set_preference(dir,NULL))goto clear;
    }
    memmove(rows+i,rows+i+1,(size_t)(n-i-1)*sizeof rows[0]);
    rc=publish(dir,rows,n-1,1);
    if(!rc)(void)bt_pair_store_set_name(dir,peer,NULL);
clear:
    store_clear(rows,sizeof rows);return rc;
}



/* Reset is explicitly requested, unlike a normal read/mutation. Malformed
 * contents can be removed, but a foreign/symlink/hardlinked file cannot.
 * Revoke all bonds first; failure during later selector cleanup cannot
 * leave an unintended automatic connection to an old enrolled phone. */
static int reset_file_ok(const char *path, int *present)
{
    struct stat s;
    *present=0;
    if(lstat(path,&s))return errno==ENOENT?0:-1;
    if(!name_trusted(&s))return -1;
    *present=1;return 0;
}
int bt_pair_store_reset(const char *dir)
{
    struct bt_pair_bond rows[BT_PAIR_MAX_SAVED];
    char bonds[512],pref[512];
    int have_bonds,have_pref,n,i,rc=-1;
    if(!path_ok(dir,bonds)||!pref_path(dir,pref))return -1;
    if(reset_file_ok(bonds,&have_bonds)||reset_file_ok(pref,&have_pref))return -1;
    n=load(dir,rows);
    if(have_bonds&&unlink(bonds))goto done;
    if(have_pref&&unlink(pref))goto done;
    /* Known per-phone names are optional; leave unrecognized/unsafe
     * metadata untouched. A new enrollment clears its own orphan name. */
    for(i=0;i<n;i++)(void)bt_pair_store_set_name(dir,rows[i].peer,NULL);
    rc=0;
done:
    store_clear(rows,sizeof rows);return rc;
}
