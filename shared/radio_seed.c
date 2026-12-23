/* Private persistent random seed ratchet for old CIC images without random
 * devices. HMAC-SHA256 with separate state and RFC 5869 expand domains.
 * Assumes fsync durability, trusted owner-only storage and no disk rollback. */
#include "radio_seed.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <mbedtls/md.h>
static pthread_mutex_t seed_mu=PTHREAD_MUTEX_INITIALIZER;
static void wipe(void *ptr,size_t len)
{volatile unsigned char *p=ptr;while(len--)*p++=0;}
static int nonzero(const unsigned char *p,size_t n)
{unsigned x=0;while(n--)x|=*p++;return x!=0;}
static int secure(const struct stat *st)
{return S_ISREG(st->st_mode)&&st->st_uid==geteuid()&&!(st->st_mode&077)&&st->st_nlink==1&&st->st_size==32;}
static int exact_read(int fd,unsigned char *p,size_t n)
{while(n){ssize_t k=read(fd,p,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;p+=k;n-=(size_t)k;}return 0;}
static int exact_write(int fd,const unsigned char *p,size_t n)
{while(n){ssize_t k=write(fd,p,n);if(k<0&&errno==EINTR)continue;if(k<=0)return -1;p+=k;n-=(size_t)k;}return 0;}
int radio_seed_generate(const char *path,unsigned char *out,size_t len)
{
    static const unsigned char rotate[]="CIC MMI seed state v1";
    static const unsigned char info[]="CIC MMI entropy output v1";
    unsigned char key[32],next[32],check[32],block[32],msg[32+sizeof(info)];
    const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    struct stat s,named,parent;struct flock l;
    char dir[512],*slash;size_t off=0,prev=0;
    int fd=-1,rc=-1,flags=O_RDWR;unsigned counter=1;
    if(!out||!len||len>255u*32u)return -1;
    wipe(out,len);
    if(!md||!path||path[0]!='/'||strlen(path)>=sizeof dir)return -1;
    strcpy(dir,path);slash=strrchr(dir,'/');
    if(!slash||slash==dir)return -1;
    *slash=0;
    if(lstat(dir,&parent)||!S_ISDIR(parent.st_mode)||parent.st_uid!=geteuid()||(parent.st_mode&077))return -1;
    if(pthread_mutex_lock(&seed_mu))return -1;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
    if(lstat(path,&named)||!secure(&named))goto done;
    fd=open(path,flags);if(fd<0)goto done;
    if(fstat(fd,&s)||!secure(&s)||s.st_ino!=named.st_ino||s.st_dev!=named.st_dev||
       fcntl(fd,F_SETFD,FD_CLOEXEC)<0)goto done;
    memset(&l,0,sizeof(l));l.l_type=F_WRLCK;l.l_whence=SEEK_SET;
    if(fcntl(fd,F_SETLK,&l)<0||exact_read(fd,key,sizeof key)||!nonzero(key,sizeof key))goto done;
    if(mbedtls_md_hmac(md,key,sizeof key,rotate,sizeof rotate-1,next)||!nonzero(next,sizeof next)||!memcmp(key,next,sizeof key))goto done;
    /* Do not release derived bytes before durable, in-place state advance.
       A failed write never emits output; fsync failure is fatal. */
    if(lseek(fd,0,SEEK_SET)!=0||exact_write(fd,next,sizeof next)||fsync(fd)||
       lseek(fd,0,SEEK_SET)!=0||exact_read(fd,check,sizeof check)||memcmp(check,next,sizeof next))goto done;
    if(close(fd)){fd=-1;goto done;}
    fd=-1;
    /* HKDF-Expand using the provisioned uniformly random state as PRK. */
    while(off<len){
        size_t count=len-off<sizeof block?len-off:sizeof block;
        if(prev)memcpy(msg,block,prev);
        memcpy(msg+prev,info,sizeof info-1);msg[prev+sizeof info-1]=(unsigned char)counter++;
        if(mbedtls_md_hmac(md,key,sizeof key,msg,prev+sizeof info,block))goto done;
        memcpy(out+off,block,count);off+=count;prev=sizeof block;
    }
    rc=0;
done:
    if(fd>=0)close(fd);
    wipe(key,sizeof key);wipe(next,sizeof next);wipe(check,sizeof check);wipe(block,sizeof block);wipe(msg,sizeof msg);
    if(rc)wipe(out,len);
    pthread_mutex_unlock(&seed_mu);return rc;
}
