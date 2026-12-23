#include <stddef.h>
void mbedtls_platform_zeroize(void *ptr,size_t len)
{volatile unsigned char *p=ptr;while(len--)*p++=0;}
