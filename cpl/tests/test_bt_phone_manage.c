/* Exercise actual management command dispatch and radio lock on Linux. */
#define main radio_pair_main_not_used
#include "../src/radio_service/cp_radio_pair_main.c"
#undef main
#include <assert.h>
#include <stdlib.h>
#include <sys/wait.h>

int main(void)
{
    char dir[]="/tmp/cic-manage-XXXXXX",lock[128],out[512];
    struct bt_pair_bond a={{1,2,3,4,5,6},{42},8},b={{2,2,3,4,5,6},{99},8};
    uint8_t peer[6];
    int p[2],save,n,held,status;pid_t pid;
    char *list[]={"pair","--list",lock,dir,NULL},
         *select[]={"pair","--select",lock,dir,"01:02:03:04:05:06",NULL},
         *forget[]={"pair","--forget",lock,dir,"01:02:03:04:05:06",NULL},
         *automatic[]={"pair","--auto",lock,dir,NULL},
         *reset[]={"pair","--reset-all",lock,dir,"CONFIRM",NULL};
    assert(mkdtemp(dir));snprintf(lock,sizeof lock,"%s/owner.lock",dir);
    assert(!bt_pair_store_enroll(dir,&a)&&!bt_pair_store_enroll(dir,&b));
    assert(!manage(5,select)&&bt_pair_store_target(dir,peer)==1&&!memcmp(peer,a.peer,6));
    assert(!pipe(p));save=dup(1);assert(save>=0&&dup2(p[1],1)==1);close(p[1]);
    assert(!manage(4,list));assert(dup2(save,1)==1);close(save);
    n=(int)read(p[0],out,sizeof out-1);assert(n>0);out[n]=0;close(p[0]);
    assert(!strcmp(out,"MODE=SELECTED\nCOUNT=2\nPHONE=02:02:03:04:05:06\nPHONE=01:02:03:04:05:06 SELECTED\n"));
    assert(!manage(5,forget)&&bt_pair_store_count(dir)==1);
    assert(bt_pair_store_target(dir,peer)==0&&!memcmp(peer,b.peer,6));
    assert(!bt_pair_store_enroll(dir,&a));
    assert(!manage(4,automatic));
    held=radio_lock_open_range(lock,0,2);assert(held>=0);
    pid=fork();assert(pid>=0);
    if(!pid)_exit(manage(5,forget)!=0&&manage(5,reset)!=0?0:1);
    assert(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0);
    assert(bt_pair_store_count(dir)==2);close(held);
    assert(!manage(5,forget)&&bt_pair_store_count(dir)==1);
    assert(bt_pair_store_target(dir,peer)==0&&!memcmp(peer,b.peer,6));
    forget[4]="02:02:03:04:05:06";assert(!manage(5,forget)&&bt_pair_store_count(dir)==0);
    assert(!bt_pair_store_enroll(dir,&a)&&!bt_pair_store_enroll(dir,&b));
    reset[4]="WRONG";assert(manage(5,reset)==2&&bt_pair_store_count(dir)==2);
    reset[4]="CONFIRM";assert(!manage(5,reset)&&bt_pair_store_count(dir)==0);
    assert(!manage(5,reset)); /* idempotent */
    assert(!unlink(lock)&&!rmdir(dir));
    puts("Phone management: exact list, persistent selection, removal, active lock and last phone PASS");
    return 0;
}

