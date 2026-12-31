#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "../src/cic/cpl_wireless_preference.h"
#include "../../shared/projection_claim.h"
#include "../../aa/src/libcicaa/aa_connection_policy.h"
static void file(const char *dir,const char *name,int bytes)
{
    char path[512];int fd;
    snprintf(path,sizeof path,"%s/%s",dir,name);
    fd=open(path,O_WRONLY|O_CREAT|O_TRUNC,0600);assert(fd>=0);
    if(bytes)assert(write(fd,"x",1)==1);
    assert(close(fd)==0);
}
static void remove_file(const char *dir,const char *name)
{
    char path[512];snprintf(path,sizeof path,"%s/%s",dir,name);assert(unlink(path)==0);
}
int main(void)
{
    char root[]="/tmp/mmi-probe.XXXXXX",aa[512],cp[512],state[512],window[100],claim[100];
    struct mmi_idle_probe p;
    int a=-1,c=-1;
    struct aa_other_hold hold;
    assert(mkdtemp(root));
    snprintf(aa,sizeof aa,"%s/aa",root);snprintf(cp,sizeof cp,"%s/cp",root);
    snprintf(state,sizeof state,"%s/state",root);
    assert(!mkdir(aa,0700)&&!mkdir(cp,0700)&&!mkdir(state,0700));
    assert(!mmi_dual_probe_enabled(aa,cp,state));
    file(aa,"backend21.on",0);file(aa,"ready211.on",0);file(state,"bt_bonds.txt",1);
    assert(!mmi_dual_probe_enabled(aa,cp,state)); /* stock installer */
    file(aa,"dual_auto.on",0);
    assert(mmi_dual_probe_enabled(aa,cp,state));
    file(aa,"autoconnect.off",0);assert(!mmi_dual_probe_enabled(aa,cp,state));remove_file(aa,"autoconnect.off");
    file(cp,"autostart.off",0);assert(!mmi_dual_probe_enabled(aa,cp,state));remove_file(cp,"autostart.off");
    file(state,"bt_bonds.txt",0);assert(!mmi_dual_probe_enabled(aa,cp,state));file(state,"bt_bonds.txt",1);
    snprintf(window,sizeof window,"/mmi_window_test_%ld",(long)getpid());
    snprintf(claim,sizeof claim,"/mmi_claim_test_%ld",(long)getpid());
    assert(mmi_claim_acquire(claim,&a)==MMI_CLAIM_OK);
    assert(!mmi_window_present(window));
    assert(mmi_window_open(window)&&mmi_window_present(window));
    aa_other_hold_begin(&hold,1000,AA_HOLD_CP_WINDOW);
    assert(mmi_window_present(window));
    assert(aa_other_hold_wait(&hold,11001,mmi_window_present(window),MMI_CP_OFFER_MS));
    assert(!mmi_window_open(window)); /* cannot replace somebody else's window */
    assert(mmi_claim_acquire(claim,&c)==MMI_CLAIM_BUSY);
    assert(mmi_claim_release(claim,&a)==MMI_CLAIM_OK);
    assert(mmi_claim_acquire(claim,&c)==MMI_CLAIM_OK);
    assert(mmi_claim_acquire(claim,&a)==MMI_CLAIM_BUSY);
    assert(mmi_window_close(window)&&!mmi_window_present(window));
    assert(!aa_other_hold_wait(&hold,12000,mmi_window_present(window),MMI_CP_OFFER_MS));
    /* Even when the hint is gone, ownership persists until teardown. */
    assert(mmi_claim_acquire(claim,&a)==MMI_CLAIM_BUSY);
    assert(mmi_claim_release(claim,&c)==MMI_CLAIM_OK);
    assert(mmi_claim_acquire(claim,&a)==MMI_CLAIM_OK);
    assert(mmi_claim_release(claim,&a)==MMI_CLAIM_OK);
    assert(mmi_window_close(window)); /* absent is success */
    mmi_idle_probe_begin(&p,1,1000);
    assert(!mmi_idle_probe_expire(&p,25999,0));
    assert(mmi_idle_probe_expire(&p,26000,0));
    assert(!mmi_idle_probe_peer(&p,2000)); /* late callback rejected */
    mmi_idle_probe_begin(&p,1,1000);
    assert(mmi_idle_probe_peer(&p,2000)); /* Bluetooth/iAP2 is coming */
    assert(!mmi_idle_probe_expire(&p,91999,0));
    assert(mmi_idle_probe_peer(&p,91000)); /* repeated event does not extend grace */
    assert(mmi_idle_probe_expire(&p,92000,0));
    assert(!mmi_idle_probe_peer(&p,92001));
    mmi_idle_probe_begin(&p,1,1000);
    assert(mmi_idle_probe_peer(&p,2000));
    assert(!mmi_idle_probe_expire(&p,999999,1)); /* AirPlay already arrived */
    assert(!mmi_idle_probe_revoke(&p,999999,1));
    mmi_idle_probe_begin(&p,0,1000);
    assert(mmi_idle_probe_peer(&p,2000));
    assert(!mmi_idle_probe_revoke(&p,91999,0));
    assert(mmi_idle_probe_revoke(&p,92000,0));
    assert(!mmi_idle_probe_peer(&p,92001));
    mmi_idle_probe_begin(&p,0,1000);
    assert(mmi_idle_probe_revoke(&p,1001,0)); /* no peer */
    mmi_idle_probe_begin(&p,1,ULONG_MAX-999);
    assert(mmi_idle_probe_peer(&p,ULONG_MAX-499));
    assert(!mmi_idle_probe_expire(&p,89499,0));
    assert(mmi_idle_probe_expire(&p,89500,0));
    mmi_idle_probe_begin(&p,1,1000);
    assert(!mmi_idle_probe_expire(&p,999999,1)); /* confirmed session */
    mmi_idle_probe_begin(&p,0,1000);
    assert(!mmi_idle_probe_expire(&p,999999,0)); /* manual / standalone */
    mmi_idle_probe_begin(&p,1,ULONG_MAX-999);
    assert(!mmi_idle_probe_expire(&p,23999,0));
    assert(mmi_idle_probe_expire(&p,24000,0));
    remove_file(aa,"dual_auto.on");remove_file(aa,"backend21.on");remove_file(aa,"ready211.on");
    remove_file(state,"bt_bonds.txt");
    assert(!rmdir(state)&&!rmdir(cp)&&!rmdir(aa)&&!rmdir(root));
    puts("PASS: optional dual-auto configuration, exclusive window, owner handoff, expiry, peer protection, timer wrap");
    return 0;
}
