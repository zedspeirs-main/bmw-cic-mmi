#include <assert.h>
#include "progress_line.h"
int main(void) {
    struct bmws_progress p;
    assert(bmws_progress_parse("65 Biztonsagi mentes elkeszult\n",&p));
    assert(p.kind==BMWS_PERCENT && p.pct==65);
    assert(!bmws_progress_parse("100 Kesz",&p)); /* partial write */
    assert(p.kind==BMWS_PERCENT && p.pct==65);
    assert(!bmws_progress_parse("101 Kesz\n",&p));
    assert(!bmws_progress_parse("100x Kesz\n",&p));
    assert(!bmws_progress_parse("100 Kesz\nERR Hiba\n",&p));
    assert(!bmws_progress_parse("100 \n",&p));
    assert(!bmws_progress_parse("EXITNOW\n",&p));
    assert(bmws_progress_parse("ERR Hiba\r\n",&p));
    assert(p.kind==BMWS_ERROR && !strcmp(p.text,"Hiba"));
    assert(bmws_progress_parse("EXIT\n",&p) && p.kind==BMWS_EXIT);
    return 0;
}
