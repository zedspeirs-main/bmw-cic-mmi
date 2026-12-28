#ifndef BMWS_PROGRESS_LINE_H
#define BMWS_PROGRESS_LINE_H
/* Accept complete protocol records only. A writer may have truncated its
 * file while we read it; partial records must not change the screen. */
#include <stddef.h>
#include <string.h>
enum bmws_progress_kind { BMWS_INVALID=0, BMWS_PERCENT, BMWS_ERROR, BMWS_EXIT };
struct bmws_progress {
    enum bmws_progress_kind kind;
    int pct;
    char text[64];
};
static int bmws_progress_parse(const char *line, struct bmws_progress *out) {
    const char *p=line, *end;
    struct bmws_progress next;
    size_t n;
    int pct=0, digits=0;
    memset(&next,0,sizeof next);
    end=strchr(line,'\n');
    if (!end || end[1] || end==line) return 0;
    if (end[-1]=='\r') --end;
    if ((size_t)(end-line)==4 && !memcmp(line,"EXIT",4)) {
        next.kind=BMWS_EXIT;
        *out=next;
        return 1;
    }
    if (!strncmp(p,"ERR ",4)) {
        next.kind=BMWS_ERROR;
        p+=4;
    } else {
        while (p<end && *p>='0' && *p<='9') {
            if (++digits>3) return 0;
            pct=pct*10+(*p++-'0');
        }
        if (!digits || pct>100 || p==end || *p++!=' ') return 0;
        next.kind=BMWS_PERCENT;
        next.pct=pct;
    }
    if (p>=end) return 0;
    n=(size_t)(end-p);
    if (n>=sizeof next.text) return 0;
    for (size_t i=0;i<n;++i) {
        if ((unsigned char)p[i]<32 || (unsigned char)p[i]>126) return 0;
    }
    memcpy(next.text,p,n);
    next.text[n]=0;
    *out=next;
    return 1;
}
#endif
