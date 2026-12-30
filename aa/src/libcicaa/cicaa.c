/* libcicaa.so - Android Auto head-unit protocol for the BMW CIC (QNX 6.3.2 / SH4).
 *
 * Loaded on demand (dlopen) by the AAPlugin HMI plugin from /mnt/hbdebug/aap/.
 * cicaa_start() spawns one worker (512 KB stack):
 *   USB (io-usb client) -> AOA switch -> accessory bulk pipes -> AA version ->
 *   TLS 1.2 (head unit = client) -> service discovery -> video/audio/input channels.
 * Video and audio are handed to the cicaalive process through shared-memory rings
 * (/cicaa_live, /cicaa_audio). Nothing is written to disk.
 *
 * Head-unit certificate/key: /mnt/hbdebug/aap/hu.crt + hu.key (PEM). They are NOT
 * part of this project: the installer copies them from the USB stick (AAHU.CRT,
 * AAHU.KEY). Without them the phone rejects the TLS handshake.
 *
 * Logging: only when /mnt/hbdebug/aap/logs.on exists (toggled by the plugin's
 * "Logs" button). Then lines go to /mnt/hbdebug/aap/logs/cicaa.log. */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include <pthread.h>
#include "aa_core.h"
#include "../../../shared/projection_claim.h"
#include "../../../shared/projection_probe_window.h"
#include "aa_usb.h"
#ifndef CICAA_SDK_FREE
#include "cic_entropy.h"
#else
#include "radio_seed.h"
#endif
#include "aap_paths.h"
#ifdef CICAA_EXPERIMENTAL_RADIO
#include "aa_radio_runtime.h"
#include "cicaa_radio_api.h"
#include "aa_radio_launcher.h"
#include "aa_connection_policy.h"
#include "aa_legacy_transport.h"
#include "radio_boot_trace.h"
#endif

static char g_status[128] = "not started";
static char g_result[192] = "";
static volatile int g_busy = 0;
static int g_logon = 0;
static int g_projection_claim = -1;
static pthread_mutex_t g_start_lock=PTHREAD_MUTEX_INITIALIZER;
#ifdef CICAA_EXPERIMENTAL_RADIO
/* Same in-process AA state/APIs for USB and wireless; never run both. */
struct radio_request {
    int control,projection,entropy,source,provider,automatic,mode,background;
    struct aa_radio_launch_config config;
};
static int g_launch_uncertain; /* refuse future radio starts after uncertain cleanup */
static int g_radio_selected,g_radio_cancel,g_radio_pending;
static struct aa_radio_runtime g_radio;
static int g_auto_handoff;
static int g_auto_monitor,g_auto_mode,g_auto_switch,g_auto_background,g_auto_yield_other;
static unsigned long g_auto_switch_at;
static struct aa_connection_switch g_auto_usb,g_other_usb;
static struct aa_other_hold g_other_hold; /* g_start_lock */
int cicaa_input(int kind,int code,int value);
static unsigned long connection_ms(void)
{
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
    return (unsigned long)t.tv_sec*1000UL+(unsigned long)t.tv_nsec/1000000UL;
}
static void request_handoff(void)
{
    pthread_mutex_lock(&g_start_lock);
    if(!g_radio_cancel&&!g_launch_uncertain)g_auto_handoff=1;
    pthread_mutex_unlock(&g_start_lock);
}
int cicaa_auto_handoff_pending(void)
{
    int p;pthread_mutex_lock(&g_start_lock);p=!g_busy&&g_auto_handoff&&!g_launch_uncertain;pthread_mutex_unlock(&g_start_lock);
    return p;
}
int cicaa_transport_state(void)
{
    return aa_legacy_transport_state(cicaa_session_evidence());
}
int cicaa_auto_admission_wait(void)
{
    int wait;
    pthread_mutex_lock(&g_start_lock);
    wait=aa_other_hold_wait(&g_other_hold,connection_ms(),
        mmi_window_present(MMI_CP_WINDOW_NAME),MMI_CP_OFFER_MS);
    pthread_mutex_unlock(&g_start_lock);
    return wait;
}
/* Do not release the shared claim until all transport cleanup completes.
 * The bounded retry gap gives CarPlay's existing watcher time to admit
 * the wired iPhone; this is not a message to or a start of CarPlay. */
static void yield_other_phone(void)
{
    pthread_mutex_lock(&g_start_lock);
    if(!g_radio_cancel&&!g_launch_uncertain){
        aa_other_hold_begin(&g_other_hold,connection_ms(),AA_HOLD_WIRED);
        snprintf(g_result,sizeof g_result,"iPhone detected; waiting for CarPlay");
    }
    pthread_mutex_unlock(&g_start_lock);
}
/* Offer CarPlay a bounded admission opportunity only after a natural
 * AA wireless bootstrap timeout and complete child cleanup. No active
 * projection is interrupted. The current AA claim is still held here. */
static void yield_wireless_probe(void)
{
    pthread_mutex_lock(&g_start_lock);
    if(!g_radio_cancel&&!g_launch_uncertain&&g_projection_claim>=0&&
       mmi_dual_probe_enabled(AAP_DIR "/radio","/mnt/hbdebug/cpl","/mnt/hbdebug/cpl/state")&&
       mmi_window_open(MMI_CP_WINDOW_NAME)){
        aa_other_hold_begin(&g_other_hold,connection_ms(),AA_HOLD_CP_WINDOW);
        snprintf(g_result,sizeof g_result,"Waiting for wireless CarPlay discovery");
    }
    pthread_mutex_unlock(&g_start_lock);
}
static int radio_guard(void *unused)
{
    int allowed,pending;(void)unused;
    pthread_mutex_lock(&g_start_lock);
    allowed=g_radio_selected&&!g_radio_cancel;pending=g_radio_pending;
    pthread_mutex_unlock(&g_start_lock);
    if(allowed&&g_auto_monitor&&g_auto_mode==AA_MODE_AUTO){
        unsigned long now=connection_ms();
        int devices=aa_usb_inventory_snapshot();
        if(!g_auto_switch && aa_other_usb_due(&g_other_usb,g_auto_mode,devices,g_auto_background,pending,now))
            g_auto_yield_other=1;
        if(g_auto_yield_other)return 0;
        if(!g_auto_switch&&aa_connection_usb_due(&g_auto_usb,g_auto_mode,devices,now)){
            g_auto_switch=1;g_auto_switch_at=now;
            /* No GAL channel during bootstrap. Established phone gets a
             * best-effort graceful ByeBye before bounded transport revocation. */
            if(!pending)cicaa_input(CICAA_IN_BYEBYE,0,0);
        }
        if(g_auto_switch&&(pending||(unsigned long)(now-g_auto_switch_at)>=2000UL))return 0;
    }
    return allowed;
}
static void radio_pending_done(void)
{
    pthread_mutex_lock(&g_start_lock);g_radio_pending=0;pthread_mutex_unlock(&g_start_lock);
}
#endif
static void worker_done(void)
{
    pthread_mutex_lock(&g_start_lock);
#ifdef CICAA_EXPERIMENTAL_RADIO
    g_radio_selected=g_radio_cancel=g_radio_pending=0;
    /* A child may still hold the radio. Keep admission blocked until reboot. */
    if(!g_launch_uncertain)
#endif
    {
        if(mmi_claim_release(MMI_PROJECTION_CLAIM_NAME,&g_projection_claim)!=MMI_CLAIM_OK)
            snprintf(g_result,sizeof g_result,"Projection cleanup uncertain; restart required");
    }
    aa_projection_evidence_set(MMI_UNKNOWN, MMI_IDLE);
    g_busy=0;
    pthread_mutex_unlock(&g_start_lock);
}

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}
static double g_t0;
static void lg(const char *fmt, ...)
{
    char line[320];
    int p, fd;
    va_list ap;
    if (!g_logon) return;
    p = snprintf(line, sizeof line, "[%7.2f] ", now_s() - g_t0);
    va_start(ap, fmt);
    vsnprintf(line + p, sizeof line - p, fmt, ap);
    va_end(ap);
    fd = open(AAP_LOGDIR "/cicaa.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;
    write(fd, line, strlen(line)); write(fd, "\n", 1); close(fd);
}
static void st(const char *s) { snprintf(g_status, sizeof g_status, "%s", s); lg("STATUS %s", s); }

int cicaa_entropy(void *d, unsigned char *o, size_t n, size_t *olen)
{
    int fd;
    ssize_t r;
    (void)d;
    *olen = 0;
#ifdef CICAA_EXPERIMENTAL_RADIO
    /* Separate injected strong source for wireless TLS; never reuse WPA2
     * seed bytes or fall back to the existing wired jitter source. */
    if(g_radio_selected)
        return aa_radio_runtime_entropy(&g_radio,o,n,olen)?-0x003C:0;
#endif
    fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) fd = open("/dev/random", O_RDONLY);
    /* The CIC has no random device: timing jitter, chained through a RAM-only seed. */
    if (fd < 0) {
#ifdef CICAA_SDK_FREE
        /* The installed CIC often lacks random devices. Only a provisioned,
         * durably ratcheted CSPRNG seed is accepted in the cross-build. */
        if(radio_seed_generate(AAP_DIR "/radio/entropy.bin",o,n))return -0x003C;
        *olen=n;return 0;
#else
        return cic_jitter_entropy(AAP_SEED, o, n, olen);
#endif
    }
    r = read(fd, o, n);
    close(fd);
    if (r <= 0) return -0x003C;
    *olen = (size_t)r;
    return 0;
}

/* load whole file + NUL (PEM parser wants the terminator counted) */
static unsigned char *slurp(const char *path, size_t *n)
{
    int fd = open(path, O_RDONLY);
    unsigned char *b;
    long sz;
    if (fd < 0) return 0;
    sz = lseek(fd, 0, SEEK_END);
    lseek(fd, 0, SEEK_SET);
    if (sz <= 0 || sz > 65536) { close(fd); return 0; }
    b = malloc((size_t)sz + 1);
    if (!b) { close(fd); return 0; }
    if (read(fd, b, (size_t)sz) != sz) { free(b); close(fd); return 0; }
    close(fd);
    b[sz] = 0;
    *n = (size_t)sz + 1;
    return b;
}

static void *worker(void *arg)
{
    aa_transport_t t;
    aa_pki_t pki;
    unsigned char *crt, *key;
    size_t cn = 0, kn = 0;
    char sum[160];
    int stage;
#ifdef CICAA_EXPERIMENTAL_RADIO
    struct radio_request *radio=arg;
    int auto_wired=0;
    g_auto_monitor=g_auto_switch=g_auto_yield_other=g_auto_background=0;
    g_auto_usb.seen=g_other_usb.seen=0;
#else
    (void)arg;
#endif
    g_t0 = now_s();
    g_logon = access(AAP_LOGS_ON, F_OK) == 0;
    if (g_logon) mkdir(AAP_LOGDIR, 0755);
    lg("=== libcicaa " AAP_VERSION " ===");
    crt = slurp(AAP_DIR "/hu.crt", &cn);
    key = slurp(AAP_DIR "/hu.key", &kn);
    if (!crt || !key) {
        free(crt); free(key);
        snprintf(g_result, sizeof g_result, "hu.crt/hu.key missing (put AAHU.CRT/AAHU.KEY on the USB stick and reinstall)");
        st("AA certificate missing");
#ifdef CICAA_EXPERIMENTAL_RADIO
        if(radio){
            if(radio->provider){if(radio->source>=0)close(radio->source);}
            else {close(radio->control);close(radio->projection);close(radio->entropy);}
            free(radio);
        }
#endif
        worker_done();
        return 0;
    }
    pki.crt = crt; pki.crt_len = cn; pki.key = key; pki.key_len = kn; pki.origin = "hu.crt/hu.key";
#ifdef CICAA_EXPERIMENTAL_RADIO
    if(radio&&radio->automatic){
        int devices=AA_DEVICE_UNKNOWN,path;
        g_auto_mode=radio->mode;g_auto_background=radio->background;
        if(!aa_usb_inventory_begin(lg)){g_auto_monitor=1;devices=aa_usb_inventory_snapshot();}
        path=aa_connection_select_intent(radio->mode,devices,radio->background);
        pthread_mutex_lock(&g_start_lock);
        if(g_radio_cancel)path=AA_PATH_WAIT;
        if(path==AA_PATH_USB){g_radio_selected=g_radio_pending=0;}
        pthread_mutex_unlock(&g_start_lock);
        if(path==AA_PATH_USB){
            aa_usb_close();g_auto_monitor=0;auto_wired=radio->mode==AA_MODE_AUTO;
            free(radio);radio=0;
        }else if(path==AA_PATH_WAIT){
            int other=aa_other_phone(radio->mode,devices,radio->background);
            aa_usb_close();g_auto_monitor=0;free(radio);
            st("Waiting for phone or wireless adapter...");
            snprintf(g_result,sizeof g_result,"No eligible transport");
            if(other)yield_other_phone();
            goto worker_finish;
        }
    }
    if(radio){
        enum aa_wl_error err=AA_WL_CONFIG;
        struct aa_radio_launch child;
        int endpoints[3],started=0;
        aa_projection_evidence_set(MMI_WIFI, MMI_WAITING);
        child.pid=-1;child.watchdog=-1;child.failure_stage=0;child.failure_errno=0;
        if(radio->provider){
            radio_trace(RADIO_TRACE_H,0,0);radio_trace(RADIO_TRACE_S,0,0);radio_trace(RADIO_TRACE_P,0,0);
            st("Starting wireless radio...");
            if(!radio_guard(NULL)){
                if(radio->source>=0)close(radio->source);
                goto launch_failed;
            }
            if(aa_radio_launch_open(&child,&radio->config,radio->source,endpoints))goto launch_failed;
            radio->control=endpoints[0];radio->projection=endpoints[1];radio->entropy=endpoints[2];
            started=1;
        }
        st("Waiting for wireless Android Auto...");
        if(aa_radio_runtime_open(&g_radio,radio->control,radio->projection,radio->entropy,
                                 120000,radio_guard,0,&t,&err)){
            snprintf(g_result,sizeof g_result,"Wireless bootstrap failed (%d)",(int)err);
            st("Wireless connection failed");
        }else if(!g_auto_yield_other){
            radio_pending_done();
            stage=aa_session(&t,&pki,lg,st,sum,sizeof sum);
            snprintf(g_result,sizeof g_result,"stage %d/7: %s",stage,sum);
            st(stage>=7?"Session ended":"Session ended with error");
        }
        aa_radio_runtime_close(&g_radio);
        if(started&&aa_radio_launch_close(&child)){
            pthread_mutex_lock(&g_start_lock);g_launch_uncertain=1;pthread_mutex_unlock(&g_start_lock);
            snprintf(g_result,sizeof g_result,"Radio cleanup uncertain; restart required");
            st("Wireless cleanup failed");
        }
        if(err!=AA_WL_OK&&!g_launch_uncertain){
            char h[32],s[32],p[32];
            radio_trace_read(RADIO_TRACE_H,h);radio_trace_read(RADIO_TRACE_S,s);radio_trace_read(RADIO_TRACE_P,p);
            if(started)snprintf(g_result,sizeof g_result,"Wireless bootstrap failed (%d) H=%s S=%s P=%s",(int)err,h,s,p);
        }
        goto launch_done;
launch_failed:
        snprintf(g_result,sizeof g_result,"Radio start failed (step %d, errno %d)",child.failure_stage,child.failure_errno);
        st("Wireless connection failed");
launch_done:
        if(g_auto_monitor){aa_usb_close();g_auto_monitor=0;}
        if(g_auto_yield_other)yield_other_phone();
        else if(radio->automatic&&g_auto_switch)request_handoff();
        else if(radio->background&&radio->mode==AA_MODE_AUTO&&err==AA_WL_TIMEOUT)
            yield_wireless_probe();
        free(radio);
    }else
#endif
    {
    aa_projection_evidence_set(MMI_USB, MMI_WAITING);
    st("Waiting for phone on USB...");
    /* 30 s instead of 120 s: a Connect without phone used to stay armed for two minutes
       and then connected by surprise when the phone was plugged in later. */
    if (aa_usb_open(lg, st, 30, &t) != 0) {
        snprintf(g_result, sizeof g_result, "no Android Auto phone detected");
        st("No phone");
    } else {
        stage = aa_session(&t, &pki, lg, st, sum, sizeof sum);
        snprintf(g_result, sizeof g_result, "stage %d/7: %s", stage, sum);
        st(stage >= 7 ? "Session ended" : "Session ended with error");
    }
    aa_usb_close();
#ifdef CICAA_EXPERIMENTAL_RADIO
    if(auto_wired){
        if(!aa_usb_inventory_begin(lg)){
            int devices=aa_usb_inventory_snapshot();
            if(devices>=0&&!(devices&AA_DEVICE_PHONE)&&(devices&AA_DEVICE_RADIO))request_handoff();
        }
        aa_usb_close();
    }
#endif
    }
#ifdef CICAA_EXPERIMENTAL_RADIO
worker_finish:
#endif
    free(crt); free(key);
    lg("RESULT %s", g_result);
    worker_done();
    return 0;
}

static int start_worker(void *arg)
{
    pthread_attr_t a;
    pthread_t t;
    int attr_ok,rc;
    pthread_mutex_lock(&g_start_lock);
#ifdef CICAA_EXPERIMENTAL_RADIO
    if(g_launch_uncertain){pthread_mutex_unlock(&g_start_lock);return -1;}
    if(arg && ((struct radio_request*)arg)->background &&
       aa_other_hold_wait(&g_other_hold,connection_ms(),
        mmi_window_present(MMI_CP_WINDOW_NAME),MMI_CP_OFFER_MS)){
        pthread_mutex_unlock(&g_start_lock);return 3;
    }
#endif
    if (g_busy) {
        pthread_mutex_unlock(&g_start_lock);
        return 1;
    }
    rc=mmi_claim_acquire(MMI_PROJECTION_CLAIM_NAME,&g_projection_claim);
    if(rc!=MMI_CLAIM_OK){
        pthread_mutex_unlock(&g_start_lock);
        return rc==MMI_CLAIM_BUSY ? 2 : -1;
    }
#ifdef CICAA_EXPERIMENTAL_RADIO
    /* Manual AA or the expiry of its own retry gap wins only after taking
     * the projection claim. Never clear a window while CP owns the radio. */
    mmi_window_close(MMI_CP_WINDOW_NAME);
    g_other_hold.active=0;
    g_radio_selected=g_radio_pending=arg!=0;g_radio_cancel=0;g_auto_handoff=0;
#endif
    aa_projection_evidence_set(MMI_UNKNOWN, MMI_WAITING);
    g_busy = 1;
    g_result[0] = 0;
    snprintf(g_status, sizeof g_status, "starting...");
    rc=pthread_attr_init(&a);
    attr_ok=rc==0;
    if(!rc)rc=pthread_attr_setdetachstate(&a,PTHREAD_CREATE_DETACHED);
    if(!rc)rc=pthread_attr_setstacksize(&a,512*1024);
    if(!rc)rc=pthread_create(&t,&a,worker,arg);
    if(attr_ok)pthread_attr_destroy(&a);
    if(rc) {
        mmi_claim_release(MMI_PROJECTION_CLAIM_NAME,&g_projection_claim);
        aa_projection_evidence_set(MMI_UNKNOWN, MMI_IDLE);
        g_busy = 0;
#ifdef CICAA_EXPERIMENTAL_RADIO
        g_radio_selected=g_radio_pending=g_radio_cancel=0;
#endif
        snprintf(g_status, sizeof g_status, "error creating thread");
        pthread_mutex_unlock(&g_start_lock);
        return -1;
    }
    pthread_mutex_unlock(&g_start_lock);
    return 0;
}
int cicaa_start(void){return start_worker(0);}
#ifdef CICAA_EXPERIMENTAL_RADIO
int cicaa_start_wireless_fds(int control,int projection,int entropy)
{
    struct radio_request *r;
    int rc;
    if(control<3||projection<3||entropy<3||control==projection||control==entropy||projection==entropy)return -1;
    r=calloc(1,sizeof(*r));if(!r)return -1;
    r->source=-1;r->control=control;r->projection=projection;r->entropy=entropy;
    rc=start_worker(r);
    if(rc)free(r);
    return rc;
}
int cicaa_start_wireless_provider(const char *const args[11],int entropy_source)
{
    struct radio_request *r;int rc,flags;
    if(entropy_source<3||(flags=fcntl(entropy_source,F_GETFD))<0||!(flags&FD_CLOEXEC))return -1;
    r=calloc(1,sizeof(*r));if(!r)return -1;
    if(aa_radio_launch_config_init(&r->config,args)){free(r);return -1;}
    r->provider=1;r->source=entropy_source;r->control=r->projection=r->entropy=-1;
    rc=start_worker(r);if(rc)free(r);
    return rc;
}
int cicaa_start_wireless_system(const char *const args[11])
{
    struct radio_request *r;int rc;
    r=calloc(1,sizeof(*r));if(!r)return -1;
    if(aa_radio_launch_config_init(&r->config,args)){free(r);return -1;}
    r->provider=1;r->source=r->control=r->projection=r->entropy=-1;
    rc=start_worker(r);if(rc)free(r);
    return rc;
}
int cicaa_start_auto_intent(const char *const args[11],int mode,int background)
{
    struct radio_request *r;int rc;
    if(mode<AA_MODE_AUTO||mode>AA_MODE_WIRELESS||(background!=0&&background!=1))return -1;
    if(mode==AA_MODE_USB&&!background)return cicaa_start();
    r=calloc(1,sizeof(*r));if(!r)return -1;
    /* Background wired-only admission needs inventory evidence, but no
     * Bluetooth bond, radio helper, or radio configuration. Its worker can
     * select only USB or WAIT; the provider is never opened in this mode. */
    if(mode!=AA_MODE_USB&&aa_radio_launch_config_init(&r->config,args)){free(r);return -1;}
    r->provider=1;r->automatic=1;r->mode=mode;r->background=background&&mode!=AA_MODE_WIRELESS;
    r->source=r->control=r->projection=r->entropy=-1;
    rc=start_worker(r);if(rc)free(r);
    return rc;
}
int cicaa_start_auto(const char *const args[11],int mode)
{
    /* Legacy callers retain the original behavior. */
    return cicaa_start_auto_intent(args,mode,0);
}
int cicaa_cancel_wireless_pending(void)
{
    int rc;
    pthread_mutex_lock(&g_start_lock);
    rc=g_radio_selected&&g_radio_pending;
    if(rc)g_radio_cancel=1;
    pthread_mutex_unlock(&g_start_lock);
    return rc;
}
#endif
const char *cicaa_status(void) { return g_status; }
const char *cicaa_result(void) { return g_result; }
int cicaa_busy(void) {
    int busy;pthread_mutex_lock(&g_start_lock);busy=g_busy;pthread_mutex_unlock(&g_start_lock);return busy;
}

