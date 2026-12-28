/* Only executable entry point in the SDK-free menu link experiment.
 * No graphics, files written, or other process address spaces opened. */
#include "menu_abi_candidate.h"
#include <fcntl.h>
#include <string.h>
/* The SDK-free start.S exits via _exit, so never rely on stdio flushing. */
static void line(const char *s) {
    size_t left=strlen(s);
    while(left) {
        ssize_t n=write(1,s,left);
        if(n<=0) break;
        s+=n; left-=(size_t)n;
    }
    (void)write(1,"\n",1);
}
static volatile uint32_t marker = 0x42574d53u;
static procfs_mapinfo maps[2048];
int main(int argc, char **argv) {
    union { procfs_debuginfo info; char room[1100]; } debug;
    char path[48], pid_name[24], msg[96];
    DIR *dir;
    struct dirent *entry;
    size_t name_len;
    unsigned char magic[4];
    uint32_t word=0;
    int fd,n=0,i,found=0,rc;
    uintptr_t addr=(uintptr_t)&marker;
    if(argc!=2 || strcmp(argv[1],"abi-probe")) {
        line("MENU_DISABLED_UNVERIFIED_ABI");
        return 2;
    }
    snprintf(pid_name,sizeof pid_name,"%d",getpid());
    name_len=strlen(pid_name);
    dir=opendir("/proc");
    if(!dir) { line("DIRENT=FAIL"); return 3; }
    while((entry=readdir(dir))!=0) {
        if(entry->namelen==name_len &&
           entry->reclen>=offsetof(struct dirent,d_name)+name_len+1 &&
           !memcmp((const char *)entry+offsetof(struct dirent,d_name),pid_name,name_len+1)) {
            found=1; break;
        }
    }
    closedir(dir);
    if(!found) { line("DIRENT=FAIL"); return 3; }
    line("DIRENT=PASS");
    found=0;
    snprintf(path,sizeof path,"/proc/%s/as",pid_name);
    fd=open(path,O_RDONLY);
    if(fd<0) { line("PROCFS_OPEN=FAIL"); return 3; }
    memset(&debug,0,sizeof debug);
    rc=devctl(fd,DCMD_PROC_MAPDEBUG_BASE,&debug,sizeof debug,0);
    if(rc || !debug.info.vaddr || debug.info.vaddr>=0x7fff0000ULL ||
       lseek(fd,(off_t)debug.info.vaddr,SEEK_SET)<0 ||
       read(fd,magic,sizeof magic)!=sizeof magic ||
       memcmp(magic,"\177ELF",4)) {
        snprintf(msg,sizeof msg,"MAPDEBUG=FAIL rc=%d",rc); line(msg); close(fd); return 4;
    }
    line("MAPDEBUG=PASS");
    rc=devctl(fd,DCMD_PROC_MAPINFO,maps,sizeof maps,&n);
    if(rc || n<=0 || n>2048) {
        snprintf(msg,sizeof msg,"MAPINFO=FAIL rc=%d count=%d",rc,n); line(msg); close(fd); return 5;
    }
    for(i=0;i<n;i++) {
        if(maps[i].vaddr<=addr && maps[i].size>=sizeof word && addr-maps[i].vaddr<=maps[i].size-sizeof word &&
           (maps[i].flags&PROT_WRITE) && !(maps[i].flags&(PROT_NOCACHE|MAP_PHYS))) ++found;
    }
    if(found!=1 || lseek(fd,(off_t)addr,SEEK_SET)<0 ||
       read(fd,&word,sizeof word)!=sizeof word || word!=marker) {
        line("MAPINFO_MARKER=FAIL"); close(fd); return 6;
    }
    close(fd);
    line("MAPINFO_MARKER=PASS");
    line("PROCFS_SELF_PROBE=PASS");
    line("MENU_DISABLED_UNVERIFIED_ABI");
    return 0;
}
