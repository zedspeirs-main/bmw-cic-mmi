/* BMWS Retrofit CIC passive display preview; adapted from aa/src/aapsplash/aapsplash.c.
 * Required Notice: Copyright (c) 2026 josemalm32 (https://github.com/josemalm32).
 * Licensed under the accompanying PolyForm Noncommercial License 1.0.0.
 * No HmiMain memory access, controller interception or flash writes.
 * Stationary developer validation only; OEM warning priority not yet verified.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <signal.h>
#include "progress_line.h"

typedef unsigned gf_sid_t;
typedef unsigned gf_color_t;
typedef struct _gf_dev *gf_dev_t;
typedef struct _gf_display *gf_display_t;
typedef struct _gf_surface *gf_surface_t;
typedef struct _gf_context *gf_context_t;

#pragma pack(1)
typedef struct { unsigned ndisplays, flags; const char *description; unsigned vendor_id, device_id;
                 int index; long reserved[3]; } gf_dev_info_t;
typedef struct { unsigned nlayers, main_layer_index; unsigned short xres, yres; unsigned format;
                 int refresh; long reserved[6]; } gf_display_info_t;
typedef struct { gf_sid_t sid; int w, h; unsigned format, stride; unsigned char *vaddr;
                 unsigned long long paddr; int ncolors; void *colors; unsigned flags;
                 long reserved[6]; unsigned spare[16]; } gf_surface_info_t;
#pragma pack()

/* The offsets are cross-checked against cpl/src/cic/lmgr_gf_api.h. */
#if defined(__sh__)
typedef char gf_info_stride_check[offsetof(gf_surface_info_t,stride)==16 ? 1 : -1];
typedef char gf_info_vaddr_check[offsetof(gf_surface_info_t,vaddr)==20 ? 1 : -1];
typedef char gf_info_paddr_check[offsetof(gf_surface_info_t,paddr)==24 ? 1 : -1];
typedef char gf_info_flags_check[offsetof(gf_surface_info_t,flags)==40 ? 1 : -1];
#endif

#define GF_ERR_OK 0
#define GF_DEVICE_INDEX(n) ((const char *)(n))
extern int gf_dev_attach(gf_dev_t *, const char *, gf_dev_info_t *);
extern int gf_display_attach(gf_display_t *, gf_dev_t, unsigned, gf_display_info_t *);
extern int gf_surface_attach_by_sid(gf_surface_t *, gf_dev_t, gf_sid_t);
extern void gf_surface_free(gf_surface_t);
extern void gf_surface_get_info(gf_surface_t, gf_surface_info_t *);
extern int gf_context_create(gf_context_t *);
extern int gf_context_set_surface(gf_context_t, gf_surface_t);
extern gf_color_t gf_context_set_fgcolor(gf_context_t, gf_color_t);
extern int gf_draw_begin(gf_context_t);
extern void gf_draw_end(gf_context_t);
extern int gf_draw_rect(gf_context_t, int, int, int, int);
extern int gf_draw_flush(gf_context_t);

extern int lmgrComponentConnect(void);
extern int lmgrComponentDisconnect(void);
extern int lmgrRegisterDisplayable(int cid, int w, int h, int flags);
extern int lmgrUnregisterDisplayable(int cid);
extern int lmgrGetVfb(int cid, int out[3]);
extern int lmgrUpdateVfb(int cid);
extern int lmgrShowDisplayables(int *cids, int n, int display);

#ifndef PROGRESS
#define PROGRESS "/tmp/bmws_inst_progress"
#endif
#ifndef LOGF
#define LOGF "/fs/usb0/BMWSSPLASH.TXT"
#endif
#ifndef PAYDIR
#define PAYDIR "/fs/usb0/BMWSMENU"
#endif
#ifndef READY
#define READY "/tmp/bmws_splash_ready"
#endif
#ifndef RECEIPT
#define RECEIPT "/tmp/bmws_splash_receipt"
#endif
#define HOLD_S 4
#define MAX_S 240
#define PERIOD_US 200000

#define C_BG 0x0b1626
#define C_FG 0xffffff
#define C_DIM 0x9eb6ca
#define C_BAR 0x087fb5
#define C_BARBG 0x22374c
#define C_ERR 0xd23c3c

/* 5x7 font, bit 4 = left column. Unknown characters draw as space. */
static const char kChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,:-%/()_>!";
static const unsigned char kGlyph[][7] = {
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
    {14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,17,25,21,19,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{31,2,4,2,1,17,14},
    {2,6,10,18,31,2,2},{31,16,30,1,1,17,14},{6,8,16,30,17,17,14},{31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
    {0,0,0,0,0,12,12},{0,0,0,0,12,4,8},{0,12,12,0,12,12,0},{0,0,0,31,0,0,0},
    {24,25,2,4,8,19,3},{1,1,2,4,8,16,16},{2,4,8,8,8,4,2},{8,4,2,2,2,4,8},
    {0,0,0,0,0,0,31},{8,4,2,1,2,4,8},{4,4,4,4,4,0,4}};

static gf_context_t g_ctx;

/* All buffers of our displayable (double/triple buffered by the layer manager). */
#define MAXB 4
static gf_surface_t g_sf[MAXB];
static gf_context_t g_cx[MAXB];
static int g_sid[MAXB], g_w[MAXB], g_h[MAXB], g_n;

/* The layer manager returns {back buffer sid, alpha sid, uid}.
 * Only word 0 belongs to this displayable's color buffers. See instmenu.c:
 * interpreting a UID as a SID can attach an unrelated HmiMain surface.
 * Fail closed on unknown/unusable back buffers rather than drawing elsewhere. */
static int collect(gf_dev_t dev, const int vfb[3], int w, int h, FILE *log) {
    int sid=vfb[0];
    if (sid<0) return 0;
    for (int i=0;i<g_n;i++) if (g_sid[i]==sid) return 1;
    if (g_n>=MAXB) return 0;
    gf_surface_t sf=0;
    int rc=gf_surface_attach_by_sid(&sf,dev,(gf_sid_t)sid);
    if (rc!=GF_ERR_OK) { if(log) fprintf(log,"attach back buffer %d -> %d\n",sid,rc); return 0; }
    gf_surface_info_t si; memset(&si,0,sizeof si);
    gf_surface_get_info(sf,&si);
    if(log) fprintf(log,"back buffer %d: %dx%d fmt=%x stride=%u\n",sid,si.w,si.h,si.format,si.stride);
    if(si.w!=w || si.h!=h) { gf_surface_free(sf); return 0; }
    gf_context_t cx;
    if(gf_context_create(&cx)!=GF_ERR_OK) { gf_surface_free(sf); return 0; }
    if(gf_context_set_surface(cx,sf)!=GF_ERR_OK) { gf_surface_free(sf); return 0; }
    g_sf[g_n]=sf; g_cx[g_n]=cx; g_sid[g_n]=sid; g_w[g_n]=si.w; g_h[g_n]=si.h; g_n++;
    return 1;
}

static int draw_error;

static void rect(int x, int y, int w, int h, gf_color_t c) {
    if (w <= 0 || h <= 0) return;
    gf_context_set_fgcolor(g_ctx, c);
    if (gf_draw_rect(g_ctx, x, y, x + w - 1, y + h - 1)!=GF_ERR_OK) draw_error=1;
}

static int text_w(const char *s, int sc) { return (int)strlen(s) * 6 * sc - sc; }

static void text(int x, int y, const char *s, int sc, gf_color_t c) {
    gf_context_set_fgcolor(g_ctx, c);
    for (; *s; ++s, x += 6 * sc) {
        int ch = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
        const char *p = ch == ' ' ? 0 : strchr(kChars, ch);
        if (!p) continue;
        const unsigned char *g = kGlyph[p - kChars];
        for (int r = 0; r < 7; ++r)
            for (int col = 0; col < 5; ++col)
                if (g[r] & (16 >> col))
                    if (gf_draw_rect(g_ctx, x + col * sc, y + r * sc, x + col * sc + sc - 1, y + r * sc + sc - 1)!=GF_ERR_OK) draw_error=1;
    }
}

static void paint(int w, int h, int pct, int err, const char *msg) {
    rect(0, 0, w, h, C_BG);
    const char *t1 = "BMWS RETROFIT CIC";
    int sc = 5;
    while (sc > 1 && text_w(t1, sc) > w - 24) --sc;
    text((w - text_w(t1, sc)) / 2, h / 8, t1, sc, C_FG);
    const char *t2 = err ? "SIKERTELEN" : pct >= 100 ? "KESZ" : "FOLYAMATBAN";
    text((w - text_w(t2, 3)) / 2, h / 8 + 50, t2, 3, err ? C_ERR : C_DIM);
    int bx = w / 8, bw = w - 2 * bx, by = h / 2 + 20, bh = 22;
    rect(bx, by, bw, bh, C_BARBG);
    rect(bx, by, err ? bw : bw * pct / 100, bh, err ? C_ERR : C_BAR);
    char number[8];
    if (!err) {
        snprintf(number, sizeof number, "%d%%", pct);
        text((w - text_w(number, 3)) / 2, by - 25, number, 3, C_FG);
    }
    sc=3;
    while (sc > 1 && text_w(msg, sc) > w - 20) --sc;
    text((w - text_w(msg, sc)) / 2, by + bh + 20, msg, sc, C_FG);
    text(12,h-15,"josemalm32 / BMWS",1,C_DIM);
}

static int paint_all(int w, int h, int pct, int err, const char *msg) {
    for (int i = 0; i < g_n; i++) {
        g_ctx = g_cx[i];
        if (gf_draw_begin(g_ctx) != GF_ERR_OK) return 0;
        draw_error=0;
        paint(w, h, pct, err, msg);
        int rc = gf_draw_flush(g_ctx);
        gf_draw_end(g_ctx);
        if (rc != GF_ERR_OK || draw_error) return 0;
    }
    return g_n > 0;
}

static volatile sig_atomic_t stopped;
static void stop_requested(int sig) { (void)sig; stopped=1; }
static long monotonic_sec(void) {
    struct timespec t;
    return clock_gettime(CLOCK_MONOTONIC,&t)==0 ? t.tv_sec : -1;
}
static void pause_frame(void) {
    const struct timespec t={0,200000000L};
    nanosleep(&t,0);
}
static int read_progress(struct bmws_progress *p) {
    FILE *f=fopen(PROGRESS,"r");
    char line[96];
    if (!f) return 0;
    int ok=fgets(line,sizeof line,f)!=0;
    fclose(f);
    return ok && bmws_progress_parse(line,p);
}
#define HMI_CID 256

int main(int argc, char **argv) {
    int cid = 300;
    (void)argv;
    if (argc != 1 || access(READY,F_OK)==0 || access(RECEIPT,F_OK)==0) return 2;
    if (signal(SIGTERM,stop_requested)==SIG_ERR || signal(SIGINT,stop_requested)==SIG_ERR) return 2;
    FILE *log = fopen(LOGF, "w");
#define L(...) do { if (log) { fprintf(log, __VA_ARGS__);  } } while (0)
    gf_dev_t dev; gf_display_t disp;
    gf_dev_info_t di; gf_display_info_t dpi;     memset(&di, 0, sizeof di); memset(&dpi, 0, sizeof dpi);
    int rc, vfb[3] = {-1, -1, -1};
    if ((rc = gf_dev_attach(&dev, GF_DEVICE_INDEX(0), &di)) != GF_ERR_OK) { L("dev_attach %d\n", rc); return 1; }
    if ((rc = gf_display_attach(&disp, dev, 0, &dpi)) != GF_ERR_OK) { L("display_attach %d\n", rc); return 1; }
    int w = dpi.xres, h = dpi.yres;
    if (w<480 || h<200 || w>2048 || h>1200) return 2;
    L("display %dx%d nlayers=%u main=%u fmt=%x\n", w, h, dpi.nlayers, dpi.main_layer_index, dpi.format);
    if ((rc = lmgrComponentConnect()) != 0) { L("lmgrComponentConnect %d\n", rc); return 1; }
    if ((rc = lmgrRegisterDisplayable(cid, w, h, 0)) != 0) { L("lmgrRegisterDisplayable(%d) %d\n", cid, rc); lmgrComponentDisconnect(); return 1; }
    rc = lmgrGetVfb(cid, vfb);
    L("cid %d registered, GetVfb %d uid=%d sid=%d alpha=%d\n", cid, rc, vfb[0], vfb[1], vfb[2]);
    /* Each UpdateVfb may flip to a different back buffer. Query again and
       paint only verified color buffers returned as vfb[0]. */
    if (rc != 0) { L("GetVfb failed\n"); lmgrUnregisterDisplayable(cid); lmgrComponentDisconnect(); return 1; }
    if (!collect(dev, vfb, w, h, log) || !g_n) { L("no usable surface\n"); lmgrUnregisterDisplayable(cid); lmgrComponentDisconnect(); return 1; }
    w = g_w[0]; h = g_h[0];

    struct bmws_progress p;
    memset(&p,0,sizeof p);
    p.kind=BMWS_PERCENT;
    strcpy(p.text,"INDITAS");
    int shown=0, show_attempted=0, result=1, cleanup_ok=1;
    int last_pct=-1, last_kind=-1;
    char last_msg[64]="";
    long start=monotonic_sec(), done=-1;
    while (!stopped && start>=0) {
        long now=monotonic_sec();
        if (now<start || now-start>=MAX_S) break;
        read_progress(&p);
        if (p.kind==BMWS_EXIT || access(PAYDIR,F_OK)!=0) break;
        int terminal=(p.kind==BMWS_ERROR || p.pct==100);
        if (terminal && done<0) done=now;
        if (!terminal) done=-1;
        if (done>=0 && now-done>=HOLD_S) { result=0; break; }
        if (p.pct!=last_pct || (int)p.kind!=last_kind || strcmp(p.text,last_msg)) {
            if (!paint_all(w,h,p.pct,p.kind==BMWS_ERROR,p.text)) break;
            if (lmgrUpdateVfb(cid)!=0) break;
            int nb=g_n;
            if (lmgrGetVfb(cid,vfb)!=0) break;
            if (!collect(dev,vfb,w,h,log)) break;
            if (g_n!=nb && (!paint_all(w,h,p.pct,p.kind==BMWS_ERROR,p.text) || lmgrUpdateVfb(cid)!=0)) break;
            if (!shown) {
                int cids[1]={cid};
                show_attempted=1;
                if (lmgrShowDisplayables(cids,1,0)!=0) break;
                shown=1;
                FILE *ready=fopen(READY,"w");
                if (!ready) break;
                if (fprintf(ready,"DISPLAY_READY=YES\n")<0) { fclose(ready); break; }
                if (fclose(ready)!=0) break;
            }
            last_pct=p.pct;
            last_kind=p.kind;
            strcpy(last_msg,p.text);
        }
        pause_frame();
    }
    if (show_attempted) { int hmi[1] = {HMI_CID}; rc = lmgrShowDisplayables(hmi, 1, 0); L("ShowDisplayables(%d) %d\n", HMI_CID, rc); if (rc!=0) cleanup_ok=0; }
    for (int i = 0; i < g_n; i++) gf_surface_free(g_sf[i]);   /* contexts go with the process */
    rc = lmgrUnregisterDisplayable(cid);
    L("Unregister %d\n", rc);
    if (rc!=0) cleanup_ok=0;
    if (lmgrComponentDisconnect()!=0) cleanup_ok=0;
    if (access(READY,F_OK)==0 && unlink(READY)!=0) cleanup_ok=0;
    if (cleanup_ok) {
        FILE *receipt=fopen(RECEIPT,"w");
        if (!receipt) result=1;
        else {
            int wrote=fprintf(receipt,"DISPLAY_RESTORED=YES\nDISPLAY_TERMINAL=%s\n",
                  result==0 ? (p.kind==BMWS_ERROR ? "ERROR" : "SUCCESS") : "INCOMPLETE");
            if (fclose(receipt)!=0 || wrote<0) result=1;
        }
    } else result=1;
    if (log) fclose(log);
    return result;
}

