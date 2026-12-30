#include "../src/plugin/aa_phone_delete_confirm.h"
#include "../../shared/aa_phone_manage.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
int main(){
    AaPhoneDeleteConfirm c;
    const unsigned char a[6]={1,2,3,4,5,6}, b[6]={1,2,3,4,5,7};
    c.clear();
    assert(!c.press(AA_PHONE_FORGET,a,1));
    assert(!c.press(AA_PHONE_RESET,0,2)); // single delete never confirms all
    assert(c.press(AA_PHONE_RESET,0,3));
    assert(!c.press(AA_PHONE_RESET,0,4)); // token consumed
    assert(!c.press(AA_PHONE_FORGET,a,5));
    assert(!c.press(AA_PHONE_FORGET,b,6)); // cursor changed
    assert(c.press(AA_PHONE_FORGET,b,7));
    assert(!c.press(AA_PHONE_RESET,0,100));
    assert(!c.press(AA_PHONE_RESET,0,10101)); // expired
    c.clear(); // page focus or busy
    assert(!c.press(AA_PHONE_RESET,0,10102));
    assert(c.press(AA_PHONE_RESET,0,20102));
    assert(!c.press(AA_PHONE_RESET,0,ULONG_MAX-100));
    assert(c.press(AA_PHONE_RESET,0,200));
    puts("Phone deletion confirmation: separate operation, exact peer, consumed token, expiry, wrap PASS");
}
