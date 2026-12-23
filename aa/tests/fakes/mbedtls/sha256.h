#ifndef TEST_SHA256_H
#define TEST_SHA256_H
#include <stdlib.h>
typedef int mbedtls_sha256_context;
static inline void mbedtls_sha256_init(mbedtls_sha256_context *c){(void)c;abort();}
static inline void mbedtls_sha256_starts(mbedtls_sha256_context *c,int i){(void)c;(void)i;abort();}
static inline void mbedtls_sha256_update(mbedtls_sha256_context *c,const unsigned char *p,size_t n){(void)c;(void)p;(void)n;abort();}
static inline void mbedtls_sha256_finish(mbedtls_sha256_context *c,unsigned char *p){(void)c;(void)p;abort();}
static inline void mbedtls_sha256_free(mbedtls_sha256_context *c){(void)c;abort();}
static inline void mbedtls_sha256(const unsigned char *p,size_t n,unsigned char *o,int i){(void)p;(void)n;(void)o;(void)i;abort();}
#endif
