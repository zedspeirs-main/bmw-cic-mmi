#include "cp_byte_bridge.h"
#include "cp_local_byte_io.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

struct endpoint {
    unsigned reads,writes,have,sent,max_write;
    int bad_read,bad_write;
    unsigned char source[CP_BRIDGE_BUFFER+32],dest[CP_BRIDGE_BUFFER+32];
};
static int rd(void *v,unsigned char *p,unsigned n)
{
    struct endpoint *e=v; ++e->reads;
    if(e->bad_read)return e->bad_read;
    if(n>e->have)n=e->have;
    memcpy(p,e->source,n);memmove(e->source,e->source+n,e->have-n);e->have-=n;
    return (int)n;
}
static int wr(void *v,const unsigned char *p,unsigned n)
{
    struct endpoint *e=v;++e->writes;
    if(e->bad_write)return e->bad_write;
    if(n>e->max_write)n=e->max_write;
    assert(e->sent+n<=sizeof e->dest);
    memcpy(e->dest+e->sent,p,n);e->sent+=n;
    return (int)n;
}
static int permit(void *p){return *(int *)p;}
static void test_bridge(void)
{
    struct endpoint a={0},b={0};
    struct cp_byte_io ia={&a,rd,wr},ib={&b,rd,wr};
    struct cp_byte_bridge x;int allowed=1;
    unsigned i;
    a.have=sizeof a.source;b.have=101;a.max_write=9;b.max_write=0;
    for(i=0;i<a.have;i++)a.source[i]=(unsigned char)(i*11u+3u);
    for(i=0;i<b.have;i++)b.source[i]=(unsigned char)(i*9u+8u);
    assert(!cp_byte_bridge_init(&x,&ia,&ib,permit,&allowed,1000,100,0));
    assert(cp_byte_bridge_step(&x,1)==1);
    assert(x.pending[0].len==CP_BRIDGE_BUFFER && a.reads==1);
    for(i=2;i<20;i++)assert(cp_byte_bridge_step(&x,i)>=0);
    assert(a.reads==1 && a.sent==101 && b.sent==0); /* opposite direction works */
    b.max_write=257;
    for(i=20;i<190;i++)assert(cp_byte_bridge_step(&x,i)>=0);
    assert(b.sent==sizeof a.source);
    for(i=0;i<b.sent;i++)assert(b.dest[i]==(unsigned char)(i*11u+3u));
    for(i=0;i<a.sent;i++)assert(a.dest[i]==(unsigned char)(i*9u+8u));
    assert(cp_byte_bridge_step(&x,190)==0);
    allowed=0;
    assert(cp_byte_bridge_step(&x,191)==-1 && x.error==CP_BRIDGE_REVOKED);
    assert(cp_byte_bridge_step(&x,192)==-1);
    /* Timeout across monotonic 32-bit wrap; queued bytes are erased. */
    memset(&a,0,sizeof a);memset(&b,0,sizeof b);a.have=8;a.source[0]=0xff;allowed=1;
    assert(!cp_byte_bridge_init(&x,&ia,&ib,permit,&allowed,1000,10,UINT32_MAX-3u));
    assert(cp_byte_bridge_step(&x,UINT32_MAX-2u)==1);
    assert(cp_byte_bridge_step(&x,7)==-1 && x.error==CP_BRIDGE_STALL);
    assert(!x.pending[0].len && !x.pending[0].data[0]);
    assert(!cp_byte_bridge_init(&x,&ia,&ib,permit,&allowed,10,20,20));
    assert(cp_byte_bridge_step(&x,30)==-1&&x.error==CP_BRIDGE_IDLE_TIMEOUT);
    a.bad_read=CP_BRIDGE_BUFFER+1;
    assert(!cp_byte_bridge_init(&x,&ia,&ib,permit,&allowed,1000,100,0));
    assert(cp_byte_bridge_step(&x,1)==-1&&x.error==CP_BRIDGE_IO);
    allowed=0;
    assert(cp_byte_bridge_init(&x,&ia,&ib,permit,&allowed,1000,100,0)==-1);
    assert(x.error==CP_BRIDGE_REVOKED);
    cp_byte_bridge_clear(&x);
}
static void test_local(void)
{
    int fd[2];struct cp_local_byte_io x;struct cp_byte_io io;
    unsigned char b[4]={1,2,3,4};
    assert(!socketpair(AF_UNIX,SOCK_STREAM,0,fd));
    assert(!cp_local_byte_io_attach(&x,fd[0],&io));
    assert(io.read(io.user,b,sizeof b)==0);
    assert(io.write(io.user,b,sizeof b)==4);
    assert(read(fd[1],b,sizeof b)==4);
    close(fd[1]);
    assert(io.read(io.user,b,sizeof b)<0);
    assert(io.write(io.user,b,sizeof b)<0); /* no process-global SIGPIPE */
    close(fd[0]);
    assert(!socketpair(AF_UNIX,SOCK_DGRAM,0,fd));
    assert(cp_local_byte_io_attach(&x,fd[0],&io)==-1);
    close(fd[0]);close(fd[1]);
    fd[0]=socket(AF_UNIX,SOCK_STREAM,0);
    if(fd[0]>=0){
        assert(cp_local_byte_io_attach(&x,fd[0],&io)==-1);close(fd[0]);
    }else{
        assert(errno==EPERM || errno==EACCES);
        puts("unconnected AF_UNIX socket case skipped: host restriction");
    }
}
int main(void)
{
    test_bridge();test_local();
    puts("byte bridge backpressure, deadlines, revocation and local IPC tests passed");
    return 0;
}
