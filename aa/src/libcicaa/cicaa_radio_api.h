#ifndef CICAA_RADIO_API_H
#define CICAA_RADIO_API_H
/* Exported only by the explicitly experimental QNX libcicaa build.
 * A trusted launcher supplies three distinct connected AF_UNIX fds in
 * HmiMain's process. Transfer happens only on return 0 (worker started);
 * caller retains all fds on busy/error. No auto-start or installer wiring.
 * The third fd provides 4096 independent fresh CSPRNG bytes for AA TLS.
 * Never use the same bytes as the radio service WPA2 entropy pool. */
int cicaa_start_wireless_fds(int control_fd,int projection_fd,int entropy_fd);
/* Trusted in-process launcher, no shell. args: absolute supervisor, provider,
 * lock file; BT MAC or paired, Wi-Fi MAC or auto, SDP UUID, RFCOMM channel,
 * SSID, absolute firmware dir, absolute bond dir, TCP port.
 * Source is a private read-only pipe or connected AF_UNIX stream delivering
 * 8192 fresh CSPRNG bytes (caller must set FD_CLOEXEC before submitting);
 * only consumed on successful worker start. Paths must be trusted.
 * Never call with a legacy CarPlay radio owner active. */
int cicaa_start_wireless_provider(const char *const args[11],int entropy_source);
/* Trusted lab caller: same provider arguments, but helper opens only a
 * system random character device. No seed file or weak fallback. */
int cicaa_start_wireless_system(const char *const args[11]);
/* One automatically selected session. Mode 0 auto, 1 USB only, 2 radio
 * only. Caller retries after worker AND native display resources are released.
 * Auto handoffs are requested by cable events, not by an elapsed retry timer. */
int cicaa_start_auto(const char *const args[11],int mode);
/* Optional matched HMI API. background=1 only for actual autoconnect.
 * A known wired iPhone without an Android candidate may defer an unstarted
 * AA automatic connection. Return 3 = bounded defer; manual starts exempt.
 * Call the wait probe before scheduling another automatic attempt. */
int cicaa_start_auto_intent(const char *const args[11],int mode,int background);
int cicaa_auto_admission_wait(void);
int cicaa_auto_handoff_pending(void);
/* Cancels only pending wireless bootstrap; returns 1 if requested.
 * Established sessions retain the existing cicaa_input(ByeBye) path. */
int cicaa_cancel_wireless_pending(void);
#endif
