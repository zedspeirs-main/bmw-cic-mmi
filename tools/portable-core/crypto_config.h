/* Minimal profile for WPA2 HMAC-SHA1 and AES key wrap. No OS, entropy, or TLS. */
#ifndef CIC_PORTABLE_CRYPTO_CONFIG_H
#define CIC_PORTABLE_CRYPTO_CONFIG_H
#define MBEDTLS_AES_C
#define MBEDTLS_MD_C
#define MBEDTLS_SHA1_C
#define MBEDTLS_PLATFORM_ZEROIZE_ALT
#endif
