#include "aa_radio_ipc.h"
#include "aa_radio_projection.h"
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
static int guard(void *u){return *(int *)u;}
int main(int argc,char **argv)
{
    aa_transport_t t;struct aa_radio_projection p;int approved=1;
    enum aa_wl_error e;
    unsigned char c;
    int ctl,projection;
    assert(argc==3||argc==4);
    ctl=atoi(argv[1]);projection=atoi(argv[2]);
    if(argc==4){
        assert(aa_radio_ipc_bootstrap(ctl,500,guard,&approved,&e)==-1&&e!=AA_WL_OK);
        close(ctl);close(projection);return 0;
    }
    assert(aa_radio_projection_open(&p,ctl,projection,4000,1000,guard,&approved,&t,&e)==0&&e==AA_WL_OK);
    assert(t.send(t.ctx,(const unsigned char *)"\030",1)==1);
    assert(t.recv(t.ctx,&c,1,1000)==1&&c==23);
    approved=0;
    assert(t.send(t.ctx,&c,1)<0&&t.recv(t.ctx,&c,1,100)<0);
    aa_radio_projection_close(&p);aa_radio_projection_close(&p);
    puts("AA IPC client: bootstrap confirmed, projection data verified");
    return 0;
}
