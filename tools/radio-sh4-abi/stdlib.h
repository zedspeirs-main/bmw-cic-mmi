#ifndef CIC_RADIO_STDLIB_H
#define CIC_RADIO_STDLIB_H
#include <stddef.h>
void *malloc(size_t);
void *calloc(size_t,size_t);
void free(void *);
void *realloc(void *,size_t);
unsigned long strtoul(const char *,char **,int);
int atoi(const char *);
void abort(void) __attribute__((noreturn));
int mkstemp(char *);
int rand(void);
void srand(unsigned);
#endif
