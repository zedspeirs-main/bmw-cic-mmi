/* Host-only AA transport client, independently linked, no GPL radio code. */
#include "aa_tcp.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#define IN_BYTES 40001
#define OUT_BYTES 33003
int main(int argc,char **argv)
{
    struct aa_tcp c;aa_transport_t io;
    unsigned char buf[4096];
    int fd,off=0,rc,i,n;
    assert(argc==2);fd=atoi(argv[1]);
    assert(!aa_tcp_attach(&c,fd,5000,&io));
    while(off<IN_BYTES){
        n=IN_BYTES-off;if(n>(int)sizeof buf)n=sizeof buf;
        rc=io.recv(io.ctx,buf,n,10000);assert(rc>0);
        for(i=0;i<rc;i++)assert(buf[i]==(unsigned char)((off+i)*13u+5u));
        off+=rc;
    }
    off=0;
    while(off<OUT_BYTES){
        n=OUT_BYTES-off;if(n>(int)sizeof buf)n=sizeof buf;
        for(i=0;i<n;i++)buf[i]=(unsigned char)((off+i)*7u+19u);
        assert(io.send(io.ctx,buf,n)==n);off+=n;
    }
    /* The provider closes after the phone reads the complete response. */
    assert(io.recv(io.ctx,buf,1,10000)<0);
    close(fd);
    puts("AA transport IPC client: verified both streams");
    return 0;
}
