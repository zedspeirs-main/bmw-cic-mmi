#ifndef CIC_AA_CROSS_CRYPTO_CONFIG_H
#define CIC_AA_CROSS_CRYPTO_CONFIG_H
#include "cicaa_config.h"
#define MBEDTLS_PLATFORM_ZEROIZE_ALT
/* No self-test code or private test vectors in the runtime DSO. */
#undef MBEDTLS_SELF_TEST
#endif
