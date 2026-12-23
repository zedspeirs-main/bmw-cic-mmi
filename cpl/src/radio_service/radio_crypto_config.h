/* Private standalone radio provider config: only WPA2 primitives.
 * Entropy comes exclusively from the supervisor's checked byte pool. */
#ifndef CIC_RADIO_CRYPTO_CONFIG_H
#define CIC_RADIO_CRYPTO_CONFIG_H
#define MBEDTLS_AES_C
#define MBEDTLS_MD_C
#define MBEDTLS_SHA1_C
#endif
