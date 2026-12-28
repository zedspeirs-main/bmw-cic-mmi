#ifndef BMWS_MENU_SELECTION_H
#define BMWS_MENU_SELECTION_H
/* Pure selection state shared by the CIC UI and host regression tests. */
enum bmws_action { BMWS_CANCEL, BMWS_CHECK, BMWS_UPDATE, BMWS_ROLLBACK };
enum bmws_page { BMWS_MAIN, BMWS_CONFIRM };
typedef struct {
    int allow_write, finished;
    enum bmws_page page;
    enum bmws_action pending, result;
} bmws_selection;
static void bmws_selection_init(bmws_selection *s,int allow_write) {
    s->allow_write=allow_write;
    s->finished=0; s->page=BMWS_MAIN;
    s->pending=s->result=BMWS_CANCEL;
}
static int bmws_selection_count(const bmws_selection *s) {
    return s->page==BMWS_CONFIRM ? 2 : s->allow_write ? 4 : 2;
}
/* Returns 1 for a new page, 0 for a terminal selection, -1 if invalid. */
static int bmws_selection_choose(bmws_selection *s,int row) {
    if(s->finished || row<0 || row>=bmws_selection_count(s)) return -1;
    if(s->page==BMWS_CONFIRM) {
        if(row==0) { s->page=BMWS_MAIN; s->pending=BMWS_CANCEL; return 1; }
        s->result=s->pending; s->finished=1; return 0;
    }
    if(row>=2) { s->pending=row==2 ? BMWS_UPDATE:BMWS_ROLLBACK; s->page=BMWS_CONFIRM; return 1; }
    s->result=row==1 ? BMWS_CHECK:BMWS_CANCEL; s->finished=1; return 0;
}
static const char *bmws_selection_code(enum bmws_action a) {
    switch(a) { case BMWS_CHECK:return "check"; case BMWS_UPDATE:return "aa"; case BMWS_ROLLBACK:return "rollback"; default:return "cancel"; }
}
#endif
