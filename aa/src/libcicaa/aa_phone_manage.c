#include "aap_paths.h"
#include "aa_phone_manage.h"
#include "bt_pair_store.h"
#include "radio_owner_lock.h"
#include <string.h>
#if BT_PAIR_NAME_SIZE != AA_PHONE_NAME_SIZE
#error Phone name ABI mismatch
#endif
#if BT_PAIR_MAX_SAVED != AA_PHONE_MAX
#error Bond ABI mismatch
#endif

int cicaa_phone_snapshot_v1(unsigned char *out,unsigned len)
{
    unsigned char peers[AA_PHONE_MAX][6],selected[6];
    int fd,n,mode;
    if(!out||len!=AA_PHONE_SIZE)return AA_PHONE_ERROR;
    memset(out,0,len);
    fd=radio_lock_open_range(AA_PHONE_LOCK,0,2);
    if(fd<0)return AA_PHONE_BUSY;
    n=bt_pair_store_peers(AA_PHONE_BONDS,peers);
    mode=bt_pair_store_preference(AA_PHONE_BONDS,selected);
    if(n>=0&&n<=AA_PHONE_MAX&&mode>=0&&mode<=1){
        out[0]=(unsigned char)n;out[1]=(unsigned char)mode;
        memcpy(out+2,selected,6);memcpy(out+8,peers,(unsigned)n*6);
    }
    close(fd);
    return n>=0&&n<=AA_PHONE_MAX&&mode>=0&&mode<=1?0:AA_PHONE_ERROR;
}
int cicaa_phone_change_v1(int op,const unsigned char *peer,unsigned len)
{
    int fd,rc;
    if(op==AA_PHONE_AUTO){if(peer||len)return AA_PHONE_ERROR;}
    else if((op!=AA_PHONE_SELECT&&op!=AA_PHONE_FORGET)||!peer||len!=6)return AA_PHONE_ERROR;
    fd=radio_lock_open_range(AA_PHONE_LOCK,0,2);
    if(fd<0)return AA_PHONE_BUSY;
    if(op==AA_PHONE_FORGET){
        rc=bt_pair_store_forget(AA_PHONE_BONDS,peer);
    }else rc=bt_pair_store_set_preference(AA_PHONE_BONDS,peer);
    close(fd);
    return rc;
}


/* Optional versioned metadata API; never expose keys or trust names for admission. */
int cicaa_phone_name_v1(const unsigned char *peer,unsigned len,char *name,unsigned cap)
{
    unsigned char peers[AA_PHONE_MAX][6];int fd,n,i,rc=AA_PHONE_ERROR;
    if(!peer||len!=6||!name||cap!=BT_PAIR_NAME_SIZE)return AA_PHONE_ERROR;
    name[0]=0;
    fd=radio_lock_open_range(AA_PHONE_LOCK,0,2);
    if(fd<0)return AA_PHONE_BUSY;
    n=bt_pair_store_peers(AA_PHONE_BONDS,peers);
    for(i=0;i<n;i++)if(!memcmp(peers[i],peer,6)){
        rc=bt_pair_store_name(AA_PHONE_BONDS,peer,name);break;
    }
    close(fd);return rc;
}
