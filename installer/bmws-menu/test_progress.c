#include <assert.h>
#include "instmenu_core.h"
int main(void) {
    im_prog p;
    memset(&p, 0, sizeof p);
    im_parse_progress("10 Rendszer ellenorzese", 0, 0, &p);
    assert(p.kind == IM_PROG_PCT && p.pct == 10);
    im_parse_progress("100 Kesz", 0, 0, &p);
    assert(p.kind == IM_PROG_PCT && p.pct == 100);
    im_parse_progress("ERR Frissites sikertelen", 0, 0, &p);
    assert(p.kind == IM_PROG_ERR && !strcmp(p.text, "Frissites sikertelen"));
    im_parse_progress("EXIT", 0, 0, &p);
    assert(p.kind == IM_PROG_EXIT);
    return 0;
}
