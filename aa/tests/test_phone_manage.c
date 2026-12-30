#include "aap_paths.h"
#include "aa_phone_manage.h"
#include "bt_pair_store.h"
#include "radio_owner_lock.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <stdlib.h>

int cicaa_phone_snapshot_v1(unsigned char*,unsigned);
int cicaa_phone_change_v1(int,const unsigned char*,unsigned);
int cicaa_phone_name_v1(const unsigned char*,unsigned,char*,unsigned);
int cicaa_phone_display_v1(unsigned char*,unsigned);
int cicaa_phone_display_name_v1(const unsigned char*,unsigned,char*,unsigned);
int main(void)
{
    struct bt_pair_bond a={{1,2,3,4,5,6},{42},8},b={{2,2,3,4,5,6},{99},8};
    unsigned char data[AA_PHONE_SIZE],unknown[6]={3,2,3,4,5,6};
    int fd,status;pid_t pid;char name[AA_PHONE_NAME_SIZE];
    assert(!mkdir(AAP_DIR "/radio",0700)&&!mkdir(AA_PHONE_BONDS,0700));
    assert(!cicaa_phone_snapshot_v1(data,sizeof data)&&data[0]==0&&data[1]==0);
    assert(!bt_pair_store_enroll(AA_PHONE_BONDS,&a)&&!bt_pair_store_enroll(AA_PHONE_BONDS,&b));
    assert(!cicaa_phone_snapshot_v1(data,sizeof data)&&data[0]==2&&data[1]==0);
    assert(!memcmp(data+8,b.peer,6)&&!memcmp(data+14,a.peer,6));
    for(unsigned i=20;i<sizeof data;i++)assert(data[i]==0);
    assert(cicaa_phone_snapshot_v1(data,sizeof data-1)==AA_PHONE_ERROR);
    assert(cicaa_phone_change_v1(99,a.peer,6)==AA_PHONE_ERROR);
    assert(cicaa_phone_change_v1(AA_PHONE_SELECT,unknown,6)==AA_PHONE_ERROR);
    assert(!cicaa_phone_change_v1(AA_PHONE_SELECT,a.peer,6));
    assert(!cicaa_phone_snapshot_v1(data,sizeof data)&&data[1]==1&&!memcmp(data+2,a.peer,6));
    assert(!bt_pair_store_set_name(AA_PHONE_BONDS,a.peer,"HONOR Magic6 Pro"));
    assert(!cicaa_phone_name_v1(a.peer,6,name,sizeof name)&&!strcmp(name,"HONOR Magic6 Pro"));
    assert(cicaa_phone_name_v1(unknown,6,name,sizeof name)==AA_PHONE_ERROR);
    fd=radio_lock_open_range(AA_PHONE_LOCK,0,2);assert(fd>=0);
    pid=fork();assert(pid>=0);
    if(!pid)_exit(cicaa_phone_snapshot_v1(data,sizeof data)==AA_PHONE_BUSY&&
                  cicaa_phone_change_v1(AA_PHONE_AUTO,0,0)==AA_PHONE_BUSY&&
                  cicaa_phone_change_v1(AA_PHONE_RESET,0,0)==AA_PHONE_BUSY&&
                  !cicaa_phone_display_v1(data,sizeof data)&&data[0]==2&&data[1]==1&&
                  !cicaa_phone_display_name_v1(a.peer,6,name,sizeof name)&&!strcmp(name,"HONOR Magic6 Pro")?0:1);
    assert(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0);
    close(fd);
    assert(!cicaa_phone_change_v1(AA_PHONE_FORGET,a.peer,6));
    assert(cicaa_phone_name_v1(a.peer,6,name,sizeof name)==AA_PHONE_ERROR);
    assert(!cicaa_phone_snapshot_v1(data,sizeof data)&&data[0]==1&&data[1]==0&&!memcmp(data+8,b.peer,6));
    assert(!cicaa_phone_change_v1(AA_PHONE_FORGET,b.peer,6));
    assert(!cicaa_phone_snapshot_v1(data,sizeof data)&&data[0]==0);
    /* Empty, multiple, selected and malformed stores; reset must not affect
     * unrelated files or a different platform directory. */
    assert(!cicaa_phone_change_v1(AA_PHONE_RESET,0,0));
    assert(!bt_pair_store_enroll(AA_PHONE_BONDS,&a)&&!bt_pair_store_enroll(AA_PHONE_BONDS,&b));
    assert(!bt_pair_store_set_name(AA_PHONE_BONDS,a.peer,"HONOR Magic6 Pro"));
    assert(!cicaa_phone_change_v1(AA_PHONE_SELECT,a.peer,6));
    assert(cicaa_phone_change_v1(AA_PHONE_RESET,a.peer,6)==AA_PHONE_ERROR);
    assert(bt_pair_store_count(AA_PHONE_BONDS)==2);
    assert(!mkdir(AAP_DIR "/cpl",0700)&&!bt_pair_store_enroll(AAP_DIR "/cpl",&a));
    fd=open(AA_PHONE_BONDS "/unrelated.txt",O_WRONLY|O_CREAT,0600);assert(fd>=0);close(fd);
    assert(!cicaa_phone_change_v1(AA_PHONE_RESET,0,0));
    assert(!cicaa_phone_snapshot_v1(data,sizeof data)&&data[0]==0&&data[1]==0);
    assert(bt_pair_store_name(AA_PHONE_BONDS,a.peer,name)<0);
    assert(bt_pair_store_count(AAP_DIR "/cpl")==1);
    assert(!access(AA_PHONE_BONDS "/unrelated.txt",F_OK));
    assert(!bt_pair_store_enroll(AA_PHONE_BONDS,&a));
    assert(!bt_pair_store_set_name(AA_PHONE_BONDS,a.peer,"Orphan name"));
    fd=open(AA_PHONE_BONDS "/bt_bonds.txt",O_WRONLY|O_TRUNC);assert(fd>=0&&write(fd,"bad",3)==3);close(fd);
    assert(cicaa_phone_snapshot_v1(data,sizeof data)==AA_PHONE_ERROR);
    assert(!cicaa_phone_change_v1(AA_PHONE_RESET,0,0));
    assert(!cicaa_phone_snapshot_v1(data,sizeof data)&&data[0]==0&&data[1]==0);
    assert(!bt_pair_store_enroll(AA_PHONE_BONDS,&a));
    assert(bt_pair_store_name(AA_PHONE_BONDS,a.peer,name)<0);
    assert(!symlink(AA_PHONE_BONDS "/unrelated.txt",AA_PHONE_BONDS "/bt_preferred.txt"));
    assert(cicaa_phone_change_v1(AA_PHONE_RESET,0,0)==AA_PHONE_ERROR);
    assert(bt_pair_store_count(AA_PHONE_BONDS)==1);
    assert(!unlink(AA_PHONE_BONDS "/bt_preferred.txt"));
    assert(!chmod(AA_PHONE_BONDS "/bt_bonds.txt",0644));
    assert(cicaa_phone_change_v1(AA_PHONE_RESET,0,0)==AA_PHONE_ERROR);
    assert(!chmod(AA_PHONE_BONDS "/bt_bonds.txt",0600));
    assert(!link(AA_PHONE_BONDS "/bt_bonds.txt",AA_PHONE_BONDS "/linked"));
    assert(cicaa_phone_change_v1(AA_PHONE_RESET,0,0)==AA_PHONE_ERROR);
    assert(!unlink(AA_PHONE_BONDS "/linked"));
    assert(!cicaa_phone_change_v1(AA_PHONE_RESET,0,0));
    assert(!cicaa_phone_snapshot_v1(data,sizeof data)&&data[0]==0);
    puts("Phone HMI ABI: empty, multiple, select, busy lock, forget, reset, invalid store recovery, platform isolation PASS");
    return 0;
}

