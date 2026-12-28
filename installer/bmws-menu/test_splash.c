#include <assert.h>
#include <sys/stat.h>
#define main splash_main
#define PROGRESS "test-progress.txt"
#define READY "test-ready.txt"
#define RECEIPT "test-receipt.txt"
#define PAYDIR "."
#define LOGF "test-display.txt"
#include "splash.c"
#undef main
static int fail_show, fail_update, fail_draw, fail_restore, fail_second, flips, attached, drawn, opened, restored, registered, freed, tick;
static gf_color_t color;
static void record(const char *line) {
    FILE *f=fopen(PROGRESS,"w"); assert(f);
    fputs(line,f); fclose(f);
}
int clock_gettime(clockid_t type,struct timespec *t) {
    (void)type; t->tv_sec=tick; t->tv_nsec=0; return 0;
}
int nanosleep(const struct timespec *a,struct timespec *b) {
    (void)a;(void)b; ++tick;
    if (tick==1) {
        assert(access(READY,F_OK)==0); record("65 Mentes kesz\n");
    }
    if (tick==2) record("100 Kesz\n");
    return 0;
}
int gf_dev_attach(gf_dev_t *d,const char *name,gf_dev_info_t *i) {(void)name;(void)i;*d=(gf_dev_t)1;return 0;}
int gf_display_attach(gf_display_t *d,gf_dev_t dev,unsigned n,gf_display_info_t *i) {(void)dev;(void)n;*d=(gf_display_t)1;i->xres=800;i->yres=480;return 0;}
int gf_surface_attach_by_sid(gf_surface_t *s,gf_dev_t d,gf_sid_t id) {(void)d;assert(id==1||id==2);++attached; if(fail_second && id==2) return 1; *s=(gf_surface_t)(unsigned long)(id+1);return 0;}
void gf_surface_free(gf_surface_t s) {(void)s;++freed;}
void gf_surface_get_info(gf_surface_t s,gf_surface_info_t *i) {(void)s;i->w=800;i->h=480;}
int gf_context_create(gf_context_t *c) {*c=(gf_context_t)1;return 0;}
int gf_context_set_surface(gf_context_t c,gf_surface_t s) {(void)c;(void)s;return 0;}
gf_color_t gf_context_set_fgcolor(gf_context_t c,gf_color_t next) {(void)c;gf_color_t old=color;color=next;return old;}
int gf_draw_begin(gf_context_t c) {(void)c;return 0;}
void gf_draw_end(gf_context_t c) {(void)c;}
int gf_draw_rect(gf_context_t c,int a,int b,int x,int y) {(void)c;assert(a>=0&&b>=0&&x<800&&y<480);++drawn;return fail_draw;}
int gf_draw_flush(gf_context_t c) {(void)c;return 0;}
int lmgrComponentConnect(void) {return 0;}
int lmgrComponentDisconnect(void) {return 0;}
int lmgrRegisterDisplayable(int cid,int w,int h,int flags) {assert(cid==300&&w==800&&h==480&&flags==0);++registered;return 0;}
int lmgrUnregisterDisplayable(int cid) {assert(cid==300);--registered;return 0;}
int lmgrGetVfb(int cid,int out[3]) {(void)cid;out[0]=1+(flips%2);out[1]=100;out[2]=101;return 0;}
int lmgrUpdateVfb(int cid) {(void)cid;if(!fail_update)++flips;return fail_update;}
int lmgrShowDisplayables(int *cids,int n,int display) {assert(n==1&&display==0);if(cids[0]==300){++opened;return fail_show;}assert(cids[0]==256);++restored;return fail_restore;}
int main(int argc,char **argv) {
    if (argc>1) {fail_show=!strcmp(argv[1],"show-fail");fail_update=!strcmp(argv[1],"update-fail");fail_draw=!strcmp(argv[1],"draw-fail");fail_restore=!strcmp(argv[1],"restore-fail");fail_second=!strcmp(argv[1],"second-buffer-fail");}
    record("0 Inditas\n");
    int rc=splash_main(1,argv);
    assert(drawn>0&&registered==0);
    assert(freed==(fail_update||fail_draw||fail_second ? 1:2));
    assert(attached==(fail_update||fail_draw ? 1:2));
    assert(access(READY,F_OK)!=0);
    if(fail_show) {assert(rc!=0&&opened==1&&restored==1);}
    else if(fail_update||fail_draw||fail_second) {assert(rc!=0&&opened==0&&restored==0);}
    else if(fail_restore) {assert(rc!=0&&opened==1&&restored==1);}
    else {assert(rc==0&&opened==1&&restored==1);}
    if (fail_restore) assert(access(RECEIPT,F_OK)!=0);
    else {
        FILE *f=fopen(RECEIPT,"r");char receipt[128];assert(f);
        assert(fgets(receipt,sizeof receipt,f)&&!strcmp(receipt,"DISPLAY_RESTORED=YES\n"));
        assert(fgets(receipt,sizeof receipt,f));
        if (fail_draw||fail_show||fail_update||fail_second) assert(!strcmp(receipt,"DISPLAY_TERMINAL=INCOMPLETE\n"));
        else assert(!strcmp(receipt,"DISPLAY_TERMINAL=SUCCESS\n"));
        fclose(f);unlink(RECEIPT);
    }
    unlink(PROGRESS);unlink(LOGF);
    return 0;
}
