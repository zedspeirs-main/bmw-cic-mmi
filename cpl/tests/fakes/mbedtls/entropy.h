/* Host lifecycle test only; never use these declarations in a target build. */
#ifndef FAKE_ENTROPY_H
#define FAKE_ENTROPY_H
#include <stddef.h>
typedef struct { int unused; } mbedtls_entropy_context;
void mbedtls_entropy_init(mbedtls_entropy_context *);
void mbedtls_entropy_free(mbedtls_entropy_context *);
int mbedtls_entropy_func(void *, unsigned char *, size_t);
#endif
