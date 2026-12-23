/* Portable protocol library: no platform logger, no hidden global file I/O.
 * Diagnostic callback is deliberately disabled in this standalone profile.
 * The original provider still uses the real threaded cp_log implementation. */
#include "cp_log.h"
enum cp_log_level cp_log_threshold=CP_LOG_OFF;
void (*cp_log_sink)(const char *)=0;
void cp_log(enum cp_log_level level,const char *tag,const char *fmt,...)
{(void)level;(void)tag;(void)fmt;}
/* mbed TLS's glibc detection selects explicit_bzero(), not available on
 * old target libc. Volatile writes avoid optimizer-elided secret erasure. */
#include <stddef.h>
void mbedtls_platform_zeroize(void *ptr,size_t len)
{volatile unsigned char *p=ptr;while(len--)*p++=0;}

void cp_log_hex(enum cp_log_level level,const char *tag,const char *label,
                const uint8_t *data,size_t len,size_t max)
{(void)level;(void)tag;(void)label;(void)data;(void)len;(void)max;}
