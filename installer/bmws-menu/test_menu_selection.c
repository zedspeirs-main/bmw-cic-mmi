#include <assert.h>
#include <string.h>
#include "menu_selection.h"
#include "instmenu_core.h"
typedef struct { im_u32 value; int writes,fail_write; } fixture;
static int rd(void *ctx,im_u32 addr,void *buf,im_u32 n) {
    fixture *f=ctx; unsigned char *b=buf; int i;
    (void)addr; if(n!=4) return -1;
    for(i=0;i<4;i++) b[i]=(unsigned char)(f->value>>(8*i));
    return 4;
}
static int wr(void *ctx,im_u32 addr,const void *buf,im_u32 n) {
    fixture *f=ctx;
    (void)addr; if(n!=4) return -1;
    f->writes++; f->value=im_le32(buf);
    return f->fail_write ? -1 : 4;
}
static void test_plan(void) {
    fixture f={3,0,0}; im_io io={&f,rd,wr}; im_ctrl c;
    memset(&c,0,sizeof c);
    assert(im_plan_mute(&io,&c)==IM_OK && c.muted && c.saved==3 && f.writes==0);
    f.value=4;
    assert(im_apply_mute(&io,&c)==IM_ERR_STATE && f.writes==0);
    assert(im_unmute(&io,&c)==IM_OK && f.value==4 && f.writes==0);
    assert(im_plan_mute(&io,&c)==IM_OK && c.saved==4);
    f.fail_write=1; /* write may have happened even though IO returned error */
    assert(im_apply_mute(&io,&c)==IM_ERR_WRITE && f.value==IM_SENTINEL && c.muted);
    f.fail_write=0;
    assert(im_unmute(&io,&c)==IM_OK && f.value==4);
}
int main(void) {
    bmws_selection s;
    test_plan();
    im_menu m;
    bmws_selection_init(&s,0);
    assert(bmws_selection_count(&s)==2);
    assert(bmws_selection_choose(&s,2)==-1 && !s.finished);
    assert(bmws_selection_choose(&s,1)==0 && !strcmp(bmws_selection_code(s.result),"check"));
    bmws_selection_init(&s,1);
    assert(bmws_selection_count(&s)==4);
    assert(bmws_selection_choose(&s,2)==1 && s.page==BMWS_CONFIRM && !s.finished);
    assert(bmws_selection_choose(&s,0)==1 && s.page==BMWS_MAIN && !s.finished);
    assert(bmws_selection_choose(&s,3)==1 && !s.finished);
    assert(bmws_selection_choose(&s,1)==0 && !strcmp(bmws_selection_code(s.result),"rollback"));
    bmws_selection_init(&s,1);
    assert(bmws_selection_choose(&s,2)==1 && !s.finished);
    /* Held initial press cannot confirm, and the default row is cancel/back. */
    im_menu_init(&m,2);
    assert(im_menu_feed(&m,0,10,1)==IM_MENU_NONE && m.sel==0);
    assert(im_menu_feed(&m,0,10,1)==IM_MENU_NONE);
    assert(im_menu_feed(&m,0,10,0)==IM_MENU_NONE);
    assert(im_menu_feed(&m,0,11,0)==IM_MENU_MOVED && m.sel==1);
    assert(im_menu_feed(&m,0,11,1)==IM_MENU_CHOSEN);
    assert(bmws_selection_choose(&s,m.sel)==0 && !strcmp(bmws_selection_code(s.result),"aa"));
    return 0;
}
