#ifndef RADIO_PAIR_UI_H
#define RADIO_PAIR_UI_H
/* Private inherited stream, never exposed as a network service.
 * One challenge Cdddddd\n, one matching approval Ydddddd\n. EOF = cancel.
 * Both messages are 8 bytes; no addresses or keys cross the stream. */
#define PAIR_FRAME 8
enum {PAIR_IDLE=0,PAIR_WAIT=1,PAIR_CODE=2,PAIR_APPROVED=3,PAIR_DONE=4,PAIR_CLOSING=5,PAIR_FAILED=-1};
static inline int pair_frame_valid(const char *p,char kind)
{
    unsigned i;
    if(p[0]!=kind||p[7]!='\n')return 0;
    for(i=1;i<7;i++)if(p[i]<'0'||p[i]>'9')return 0;
    return 1;
}
static inline void pair_frame_make(char *p,char kind,unsigned number)
{
    unsigned i;p[0]=kind;p[7]='\n';
    for(i=6;i>0;i--){p[i]=(char)('0'+number%10);number/=10;}
}
#endif
