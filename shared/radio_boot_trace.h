#ifndef RADIO_BOOT_TRACE_H
#define RADIO_BOOT_TRACE_H
/* Private fixed numeric diagnostic milestones. No addresses, keys or seed
 * material. Host tests do not touch vehicle paths. Never alter caller errno. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#define RADIO_TRACE_H "/mnt/hbdebug/aap/radio/H27.TXT"
#define RADIO_TRACE_S "/mnt/hbdebug/aap/radio/S27.TXT"
#define RADIO_TRACE_P "/mnt/hbdebug/aap/radio/P27.TXT"
static inline void radio_trace(const char *file,int phase,int err)
{
#ifdef __QNX__
    int saved=errno,fd,n;char b[32];
    n=snprintf(b,sizeof b,"%d/%d",phase,err);
    if(n>0&&n<(int)sizeof b){
        fd=open(file,O_WRONLY|O_CREAT|O_TRUNC,0600);
        if(fd>=0){(void)write(fd,b,n);close(fd);}
    }
    errno=saved;
#else
    (void)file;(void)phase;(void)err;
#endif
}
static inline void radio_trace_read(const char *file,char b[32])
{
    int saved=errno,fd,n=0,i;
    fd=open(file,O_RDONLY);
    if(fd>=0){n=(int)read(fd,b,31);close(fd);}
    if(n>0){
        for(i=0;i<n;i++)if((b[i]<'0'||b[i]>'9')&&b[i]!='/'&&b[i]!='-'){n=0;break;}
    }
    if(n<=0){b[0]='-';n=1;}b[n]=0;errno=saved;
}
#endif
