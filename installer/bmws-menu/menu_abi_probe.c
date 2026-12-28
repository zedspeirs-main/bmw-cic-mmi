/* Only executable entry point in the SDK-free menu link experiment.
 * No graphics, files written, or other process address spaces opened. */
#include "menu_abi_candidate.h"
#include <fcntl.h>
#include <string.h>
static volatile uint32_t marker = 0x42574d53u;
static procfs_mapinfo maps[2048];
int main(int argc, char **argv) {
    union { procfs_debuginfo info; char room[1100]; } debug;
    char path[48], pid_name[24];
    DIR *dir;
    struct dirent *entry;
    size_t name_len;
    unsigned char magic[4];
    uint32_t word=0;
    int fd,n=0,i,found=0,rc;
    uintptr_t addr=(uintptr_t)&marker;
    if(argc!=2 || strcmp(argv[1],"abi-probe")) {
        puts("MENU_DISABLED_UNVERIFIED_ABI");
        return 2;
    }
    snprintf(pid_name,sizeof pid_name,"%d",getpid());
    name_len=strlen(pid_name);
    dir=opendir("/proc");
    if(!dir) { puts("DIRENT=FAIL"); return 3; }
    while((entry=readdir(dir))!=0) {
        if(entry->namelen==name_len &&
           entry->reclen>=offsetof(struct dirent,d_name)+name_len+1 &&
           !memcmp((const char *)entry+offsetof(struct dirent,d_name),pid_name,name_len+1)) {
            found=1; break;
        }
    }
    closedir(dir);
    if(!found) { puts("DIRENT=FAIL"); return 3; }
    puts("DIRENT=PASS");
    found=0;
    snprintf(path,sizeof path,"/proc/%s/as",pid_name);
    fd=open(path,O_RDONLY);
    if(fd<0) { puts("PROCFS_OPEN=FAIL"); return 3; }
    memset(&debug,0,sizeof debug);
    rc=devctl(fd,DCMD_PROC_MAPDEBUG_BASE,&debug,sizeof debug,0);
    if(rc || !debug.info.vaddr || debug.info.vaddr>=0x7fff0000ULL ||
       lseek(fd,(off_t)debug.info.vaddr,SEEK_SET)<0 ||
       read(fd,magic,sizeof magic)!=sizeof magic ||
       memcmp(magic,"\177ELF",4)) {
        printf("MAPDEBUG=FAIL rc=%d\n",rc); close(fd); return 4;
    }
    puts("MAPDEBUG=PASS");
    rc=devctl(fd,DCMD_PROC_MAPINFO,maps,sizeof maps,&n);
    if(rc || n<=0 || n>2048) {
        printf("MAPINFO=FAIL rc=%d count=%d\n",rc,n); close(fd); return 5;
    }
    for(i=0;i<n;i++) {
        if(maps[i].vaddr<=addr && addr-maps[i].vaddr<maps[i].size &&
           (maps[i].flags&PROT_WRITE) && !(maps[i].flags&(PROT_NOCACHE|MAP_PHYS))) ++found;
    }
    if(found!=1 || lseek(fd,(off_t)addr,SEEK_SET)<0 ||
       read(fd,&word,sizeof word)!=sizeof word || word!=marker) {
        puts("MAPINFO_MARKER=FAIL"); close(fd); return 6;
    }
    close(fd);
    puts("MAPINFO_MARKER=PASS");
    puts("PROCFS_SELF_PROBE=PASS");
    puts("MENU_DISABLED_UNVERIFIED_ABI");
    return 0;
}
