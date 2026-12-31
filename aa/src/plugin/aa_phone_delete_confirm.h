#ifndef AA_PHONE_DELETE_CONFIRM_H
#define AA_PHONE_DELETE_CONFIRM_H
/* UI only: a second deliberate press within 10 seconds, same operation
 * and same address for single deletion. Store lock/validation is separate. */
struct AaPhoneDeleteConfirm {
    int op;
    unsigned long since;
    unsigned char peer[6];
    void clear(){op=0;since=0;for(int i=0;i<6;i++)peer[i]=0;}
    bool press(int next,const unsigned char* address,unsigned long now){
        bool same=op==next && now-since<=10000UL;
        for(int i=0;i<6;i++)if(peer[i]!=(address?address[i]:0))same=false;
        if(same){clear();return true;}
        op=next;since=now;
        for(int i=0;i<6;i++)peer[i]=address?address[i]:0;
        return false;
    }
};
#endif
