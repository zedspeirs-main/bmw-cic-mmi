/* Exercise the actual child-side private protocol with no USB hardware. */
#define main radio_pair_main_not_used
#include "../src/radio_service/cp_radio_pair_main.c"
#undef main
#include <assert.h>
#include <stdlib.h>
static void reset(int p[2]){
    assert(socketpair(AF_UNIX,SOCK_STREAM,0,p)==0);
    ui_mode=1;ui_fd=p[1];ui_shown=ui_approved=stopped=0;
    memset(&ui_state,0,sizeof ui_state);
    assert(fcntl(ui_fd,F_SETFL,fcntl(ui_fd,F_GETFL)|O_NONBLOCK)==0);
}
int main(void){
    int p[2];char b[8];struct bt_pair_challenge challenge={{0},1234};
    reset(p);assert(!cancelled(NULL));assert(decide_ui(&challenge)==0);
    assert(read(p[0],b,8)==8&&!memcmp(b,"C001234\n",8));
    assert(write(p[0],"Y00",3)==3);assert(decide_ui(&challenge)==0);
    assert(write(p[0],"1234\n",5)==5);assert(decide_ui(&challenge)==1);
    assert(!cancelled(NULL));close(p[0]);assert(cancelled(NULL));close(p[1]);
    reset(p);assert(decide_ui(&challenge)==0);assert(read(p[0],b,8)==8);
    assert(write(p[0],"Y999999\n",8)==8);assert(decide_ui(&challenge)==-1);close(p[0]);close(p[1]);
    reset(p);assert(write(p[0],"X",1)==1);assert(cancelled(NULL));close(p[0]);close(p[1]);
    reset(p);close(p[0]);assert(cancelled(NULL));close(p[1]);
    puts("Pair UI child: leading zeros, split reply, mismatched code, unsolicited input, parent EOF: PASS");
    return 0;
}
