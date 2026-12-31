#ifndef AA_AUDIO_INTERRUPT_H
#define AA_AUDIO_INTERRUPT_H
/* Use the sibling project's checked firmware ELF/table parser, not a list
 * of guessed telephone IDs. The native IRT table identifies interruption
 * classes, not the reason for a particular interruption. */
#include "../../../cpl/src/plugin/hsct_resolve.h"

static inline int aa_irt_ids(const unsigned char* rows, unsigned long bytes,
                             unsigned short* ids, unsigned cap, unsigned* count)
{
    if(!count) return 0;
    *count=0;
    if(!ids || !cap || !rows || !bytes || (bytes & 15UL) || (bytes >> 4)>HSCT_MAX_TABLE_ROWS ||
       (unsigned long)rows+bytes<(unsigned long)rows) return 0;
    unsigned n=0;
    for(unsigned long i=0;i<bytes;i+=16){
        unsigned int id=0;
        if(!hsct_row_ok(rows+i,&id)) return 0;
        unsigned j=0; for(;j<n && ids[j]!=id;++j){}
        if(j==n){if(n==cap)return 0;ids[n++]=(unsigned short)id;}
    }
    *count=n;return 1;
}
/* Live HSCT row format from the verified CP implementation, separate
 * from the static 16-byte source/sink rows. Treat any listed IRT ID
 * conservatively as a possible interruption, not as a call assertion.
 * Own speech 0x31 is excluded only while our request is held. */
static inline int aa_foreign_irt(const unsigned char* live,unsigned count,
                                const unsigned short* ids,unsigned n,int own_speech)
{
    if(!ids || !n || n>HSCT_MAX_TABLE_ROWS || count>128 ||
       (count && (!live || ((unsigned long)live & 3UL) ||
        (unsigned long)live+count*8UL<(unsigned long)live))) return -1;
    for(unsigned i=0;i<count;++i){
        unsigned id=(unsigned)live[i*8] | ((unsigned)live[i*8+1]<<8);
        if(id==HSCT_CONN_MUTE || (own_speech && id==0x31))continue;
        for(unsigned j=0;j<n;++j)if(id==ids[j])return 1;
    }
    return 0;
}
/* 1 = asserted, 0 = released, -1 = no transition. Unknown is never a
 * release; require a stable confirmed empty interval. */
struct AaAudioInterrupt {
    int active, clear_pending;
    unsigned long clear_since;
    void reset(){active=clear_pending=0;clear_since=0;}
    int observe(int sample,unsigned long now){
        if(sample<0){clear_pending=0;return -1;}
        if(sample){clear_pending=0;if(!active){active=1;return 1;}return -1;}
        if(!active)return -1;
        if(!clear_pending){clear_pending=1;clear_since=now;return -1;}
        if((unsigned long)(now-clear_since)<500UL)return -1;
        active=clear_pending=0;return 0;
    }
};
#endif
