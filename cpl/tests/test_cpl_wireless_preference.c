#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include "../src/cic/cpl_wireless_preference.h"
static void file(const char *path, const char *content)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    assert(fd >= 0);
    assert(write(fd, content, strlen(content)) == (ssize_t)strlen(content));
    assert(close(fd) == 0);
}
int main(void)
{
    char root[] = "/tmp/cpl-preference.XXXXXX";
    char aa[512], cp[512], off[512], bond[512], alias[512];
    const char *fake = "test fixture, no real Bluetooth credentials\n";
    assert(mkdtemp(root));
    assert(snprintf(aa,sizeof aa,"%s/aa",root)>0);
    assert(snprintf(cp,sizeof cp,"%s/cp",root)>0);
    assert(snprintf(off,sizeof off,"%s/autoconnect.off",aa)>0);
    assert(snprintf(bond,sizeof bond,"%s/bt_bonds.txt",cp)>0);
    assert(snprintf(alias,sizeof alias,"%s/hardlink",root)>0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_STANDALONE);
    assert(mkdir(aa,0700)==0 && mkdir(cp,0700)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    file(off,"");
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA); /* no bond */
    file(bond,"");
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    file(bond,fake);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_CARPLAY);
    assert(chmod(cp,0755)==0 && chmod(bond,0644)==0); /* existing upstream mode */
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_CARPLAY);
    assert(chmod(cp,0775)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    assert(chmod(cp,0700)==0);
    assert(chmod(aa,0755)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    assert(chmod(aa,0700)==0);
    assert(chmod(off,0666)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    assert(chmod(off,0600)==0 && link(off,alias)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    assert(unlink(alias)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_CARPLAY);
    assert(unlink(off)==0 && symlink(bond,off)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    assert(unlink(off)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA); /* reenabled AA */
    file(off,"");
    assert(unlink(bond)==0 && symlink(off,bond)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    assert(unlink(bond)==0 && unlink(off)==0 && rmdir(cp)==0 && rmdir(aa)==0);
    assert(symlink(root,aa)==0);
    assert(cpl_wireless_preference(aa,cp)==CPL_WIRELESS_AA);
    assert(unlink(aa)==0 && rmdir(root)==0);
    puts("CarPlay wireless preference: PASS");
    return 0;
}
