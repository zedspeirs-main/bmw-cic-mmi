#ifndef CIC_RADIO_STDIO_H
#define CIC_RADIO_STDIO_H
#include <stddef.h>
#include <stdarg.h>
/* FILE is opaque: never allocate or inspect an OS FILE object. */
typedef struct cic_opaque_file FILE;
FILE *fopen(const char *,const char *);
int fclose(FILE *);
int rename(const char *,const char *);
int fseek(FILE *,long,int);
long ftell(FILE *);
size_t fread(void *,size_t,size_t,FILE *);
int snprintf(char *,size_t,const char *,...);
#define SEEK_SET 0
#define SEEK_END 2
int sprintf(char *,const char *,...);
int vsnprintf(char *,size_t,const char *,va_list);
int sscanf(const char *,const char *,...);
char *fgets(char *,int,FILE *);
int fprintf(FILE *,const char *,...);
size_t fwrite(const void *,size_t,size_t,FILE *);
int printf(const char *,...);
int puts(const char *);
int putchar(int);
#define EOF (-1)
#endif
