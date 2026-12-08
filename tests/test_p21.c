/* P2 integration: exact run and native screen differential tests. */
#include "charade_compact_screen.h"
#include "charade_compose.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(e) do {if (!(e)) {fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#e);return 1;}}while(0)
static uint32_t rng=0x718abf23u;
static uint32_t rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
enum {W=131,H=37,S=137,N=S*H};
static charade_cell f[N],b[N],rf[N],rb[N],expanded[N];
static charade_cell8 cf[N],cb[N];
static charade_style styles[64];static charade_glyph_entry glyphs[16];static uint32_t ss[128],gs[32];
static char out[512*1024],rout[512*1024],cout[512*1024];
static uint64_t words[256],cwords[256];
static charade_damage dm,cdm;
static charade_compact pool;
static charade_screen scr,ref;
static charade_compact_screen cs;
typedef struct capture {char bytes[512*1024];size_t len,calls;bool fail;} capture;
static capture a,r,c;
static charade_status sink(void *ctx,const char *p,size_t n){capture *s=ctx;++s->calls;if(s->fail)return CHARADE_ERR_IO;if(n>sizeof s->bytes)return CHARADE_ERR_CAPACITY;memcpy(s->bytes,p,n);s->len=n;return CHARADE_OK;}
static bool eq(const charade_cell *a0,const charade_cell *b0){return a0->len==b0->len&&a0->width==b0->width&&a0->continuation==b0->continuation&&charade_style_equal(a0->style,b0->style)&&!memcmp(a0->text,b0->text,a0->len);}
static bool capeq(const capture *x,const capture *y){return x->calls==y->calls&&x->len==y->len&&!memcmp(x->bytes,y->bytes,x->len);}
typedef struct order_check {const charade_damage *d;charade_damage_order order;uint64_t last;size_t n;} order_check;
static bool ordered_tile(void *ctx,uint32_t x,uint32_t y,uint64_t mask)
{
    order_check *o=ctx;uint64_t key=charade_damage_tile_key(x/8u,y/8u,o->order);
    if (o->n && key<=o->last) return false;
    if(mask!=o->d->words[(size_t)(y/8u)*o->d->tiles_x+x/8u])return false;
    o->last=key;++o->n;return true;
}
static int run_test(void)
{
    CHECK(charade_damage_init(&dm,W,H,words,256));
    for(unsigned i=0;i<1000;++i){
        charade_damage_clear(&dm);
        unsigned n=rnd()%100u;
        for(unsigned j=0;j<n;++j){uint32_t x=rnd()%W,y=rnd()%H;CHECK(charade_damage_mark(&dm,x,y,1u+rnd()%(W-x),1u+rnd()%(H-y)));}
        size_t dirty=0;uint64_t cells=0;for(size_t t=0;t<dm.length[0];++t){dirty+=dm.words[t]!=0;cells+=charade_damage_popcount(dm.words[t]);}CHECK(dirty==dm.dirty_tiles&&cells==dm.dirty_cells);
        if(i%10u==0){charade_damage_record rec[256];for(unsigned k=0;k<2;++k){order_check oc={&dm,(charade_damage_order)k,0,0};CHECK(charade_damage_visit_ordered(&dm,oc.order,rec,256,ordered_tile,&oc)&&oc.n==dirty);if(dirty){oc.n=0;CHECK(!charade_damage_visit_ordered(&dm,oc.order,rec,dirty-1,ordered_tile,&oc)&&oc.n==0);}}}
        for(uint32_t y=0;y<H;++y){uint32_t start=rnd()%W,a0=0,e=0,x=start;
            while(charade_damage_next_run(&dm,y,x,&a0,&e)){CHECK(a0>=x&&e>a0&&e<=W);for(;x<a0;++x)CHECK(!charade_damage_test(&dm,x,y));for(;x<e;++x)CHECK(charade_damage_test(&dm,x,y));if(e<W)CHECK(!charade_damage_test(&dm,e,y));}
            for(;x<W;++x)CHECK(!charade_damage_test(&dm,x,y));
        }
    }
    return 0;
}
static int frames(void)
{
    charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;caps.mouse=caps.bracketed_paste=caps.alternate_screen=true;
    CHECK(charade_damage_init(&dm,W,H,words,256)&&charade_damage_init(&cdm,W,H,cwords,256));
    CHECK(charade_compact_init(&pool,styles,64,ss,128,glyphs,16,gs,32)==CHARADE_OK);
    CHECK(charade_screen_init(&scr,f,b,W,H,S,out,sizeof out,caps,sink,&a)==CHARADE_OK);
    CHECK(charade_screen_init(&ref,rf,rb,W,H,S,rout,sizeof rout,caps,sink,&r)==CHARADE_OK);
    CHECK(charade_screen_set_retained(&scr,true)==CHARADE_OK&&charade_screen_set_retained(&ref,true)==CHARADE_OK);
    CHECK(charade_canvas_bind_damage(&scr.back,&dm)==CHARADE_OK);
    CHECK(charade_screen_set_retained(&scr,false)==CHARADE_ERR_STATE);
    CHECK(charade_compact_screen_init(&cs,&pool,cf,N,cb,N,W,H,S,&cdm,cout,sizeof cout,caps,sink,&c)==CHARADE_OK);
    charade_canvas ex;CHECK(charade_canvas_init(&ex,expanded,W,H,S)==CHARADE_OK);
    charade_cell scratch[2];charade_canvas tmp;CHECK(charade_canvas_init(&tmp,scratch,2,1,0)==CHARADE_OK);
    const char *texts[]={"A","界","e\xcc\x81","\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb"," "};
    for(unsigned it=0;it<3000;++it){
        unsigned n=rnd()%12u;
        for(unsigned j=0;j<n;++j){
            uint32_t x=rnd()%W,y=rnd()%H,w=1u+rnd()%(W-x),h=1u+rnd()%(H-y);
            unsigned k=rnd()%5u;
#if CHARADE_CELL_TEXT_CAP < 11u
            if(k==3)k=2;
#endif
            const char *text=texts[k];charade_style style=charade_style_fg(charade_style_new(),charade_color_ansi((uint8_t)(rnd()%16u)));
            CHECK(charade_canvas_clear(&tmp,style)==CHARADE_OK&&charade_canvas_put(&tmp,0,0,text,strlen(text),style)==CHARADE_OK);
            charade_cell8 token;CHECK(charade_compact_encode(&pool,scratch,&token)==CHARADE_OK);
            charade_canvas av,bv;charade_compact_canvas cv;
            CHECK(charade_canvas_window(&av,&scr.back,(charade_rect){x,y,w,h})==CHARADE_OK);
            CHECK(charade_canvas_window(&bv,&ref.back,(charade_rect){x,y,w,h})==CHARADE_OK);
            CHECK(charade_compact_canvas_window(&cv,&cs.back,(charade_rect){x,y,w,h})==CHARADE_OK);
            if(w>1&&h>1&&j%3u==0){CHECK(charade_canvas_window(&av,&av,(charade_rect){1,1,w-1,h-1})==CHARADE_OK);CHECK(charade_canvas_window(&bv,&bv,(charade_rect){1,1,w-1,h-1})==CHARADE_OK);CHECK(charade_compact_canvas_window(&cv,&cv,(charade_rect){1,1,w-1,h-1})==CHARADE_OK);}
            if(j%7u==0){CHECK(charade_canvas_fill(&av,(charade_rect){0,0,3,2},text,strlen(text),style)==CHARADE_OK);CHECK(charade_canvas_fill(&bv,(charade_rect){0,0,3,2},text,strlen(text),style)==CHARADE_OK);CHECK(charade_compact_canvas_fill(&cv,(charade_rect){0,0,3,2},token)==CHARADE_OK);}
            else if(j%11u==0){charade_cell8 blank;CHECK(charade_canvas_clear(&tmp,style)==CHARADE_OK&&charade_compact_encode(&pool,scratch,&blank)==CHARADE_OK);CHECK(charade_canvas_clear(&av,style)==CHARADE_OK&&charade_canvas_clear(&bv,style)==CHARADE_OK&&charade_compact_canvas_clear(&cv,blank)==CHARADE_OK);}
            else {CHECK(charade_canvas_put(&av,0,0,text,strlen(text),style)==CHARADE_OK&&charade_canvas_put(&bv,0,0,text,strlen(text),style)==CHARADE_OK&&charade_compact_canvas_put_token(&cv,0,0,token)==CHARADE_OK);}
        }
        if(it%7u==0){uint32_t x=rnd()%W,y=rnd()%H;CHECK(charade_screen_set_cursor(&scr,x,y,true,CHARADE_CURSOR_BAR)==CHARADE_OK&&charade_screen_set_cursor(&ref,x,y,true,CHARADE_CURSOR_BAR)==CHARADE_OK&&charade_compact_screen_set_cursor(&cs,x,y,true,CHARADE_CURSOR_BAR)==CHARADE_OK);}
        if(it%101u==0){CHECK(charade_screen_invalidate(&scr)==CHARADE_OK&&charade_screen_invalidate(&ref)==CHARADE_OK&&charade_compact_screen_invalidate(&cs)==CHARADE_OK);}
        a.len=r.len=c.len=a.calls=r.calls=c.calls=0;
        CHECK(charade_screen_present_tracked(&scr)==CHARADE_OK&&charade_screen_present(&ref)==CHARADE_OK&&charade_compact_screen_present(&cs)==CHARADE_OK);
        CHECK(capeq(&a,&r)&&capeq(&c,&r));
        CHECK(charade_damage_empty(&dm)&&charade_damage_empty(&cdm));
        CHECK(charade_compact_canvas_expand(&cs.front,&ex)==CHARADE_OK);
        for(uint32_t y=0;y<H;++y)for(uint32_t x=0;x<W;++x){size_t i=(size_t)y*S+x;CHECK(eq(f+i,b+i)&&eq(f+i,rf+i)&&eq(f+i,expanded+i));}
    }
    /* Errors do not consume marks or commit snapshots. */
    charade_cell8 save=cf[0];CHECK(charade_compact_canvas_put_token(&cs.back,0,0,(charade_cell8){'Z',0,1,0})==CHARADE_OK);
    cs.terminal.output_cap=1;CHECK(charade_compact_screen_present(&cs)==CHARADE_ERR_CAPACITY&&!charade_damage_empty(&cdm)&&charade_compact_cell_equal(save,cf[0]));
    cs.terminal.output_cap=sizeof cout;c.fail=true;CHECK(charade_compact_screen_present(&cs)==CHARADE_ERR_IO&&cs.terminal.stream_uncertain&&!charade_damage_empty(&cdm)&&charade_compact_cell_equal(save,cf[0]));
    c.fail=false;CHECK(charade_compact_screen_present(&cs)==CHARADE_ERR_STATE);CHECK(charade_compact_screen_recover(&cs)==CHARADE_OK&&charade_compact_screen_present(&cs)==CHARADE_OK);
    cb[0]=(charade_cell8){27,0,1,0};CHECK(charade_damage_point(&cdm,0,0));CHECK(charade_compact_screen_present(&cs)==CHARADE_ERR_INVALID_ARGUMENT&&!charade_damage_empty(&cdm));
    CHECK(charade_compact_screen_resize(&cs,cf,0,cb,N,W,H,S,&cdm)==CHARADE_ERR_CAPACITY&&cs.back.width==W);
    CHECK(charade_compact_screen_resize(&cs,cf,N,cb,N,W,H,S,&cdm)==CHARADE_OK&&charade_compact_screen_present(&cs)==CHARADE_OK);
    return 0;
}
static int overlays(void)
{
    enum {LW=9,LH=5};charade_cell layer[LW*LH];charade_cell8 clayer[LW*LH];charade_canvas lv;charade_compact_canvas cv;
    charade_style plain=charade_style_new();
    CHECK(charade_canvas_init(&lv,layer,LW,LH,0)==CHARADE_OK);
    CHECK(charade_compact_canvas_init(&cv,&pool,clayer,LW*LH,LW,LH,0)==CHARADE_OK);
    charade_cell8 blank={' ',0,1,0};charade_canvas ex;CHECK(charade_canvas_init(&ex,expanded,W,H,S)==CHARADE_OK);
    charade_layer l={&lv,0,0,0,1,true};charade_compositor comp;uint32_t order;
    CHECK(charade_compositor_init(&comp,&l,1,&order,1)==CHARADE_OK);
    for(unsigned i=0;i<500;++i){
        CHECK(charade_canvas_clear_transparent(&lv)==CHARADE_OK);
        for(unsigned j=0;j<15;++j){uint32_t x=rnd()%LW,y=rnd()%LH;const char *t=rnd()%2u?"界":"X";CHECK(charade_canvas_put(&lv,x,y,t,strlen(t),plain)==CHARADE_OK);}
        for(size_t j=0;j<LW*LH;++j)CHECK(charade_compact_encode(&pool,layer+j,clayer+j)==CHARADE_OK);
        CHECK(charade_canvas_clear(&scr.back,plain)==CHARADE_OK&&charade_compact_canvas_clear(&cs.back,blank)==CHARADE_OK);
        l.x=(int32_t)(rnd()%(W+LW))-LW;l.y=(int32_t)(rnd()%(H+LH))-LH;
        CHECK(charade_compositor_compose(&comp,&scr.back)==CHARADE_OK&&charade_compact_canvas_overlay(&cs.back,&cv,l.x,l.y)==CHARADE_OK);
        a.len=c.len=a.calls=c.calls=0;CHECK(charade_screen_present_tracked(&scr)==CHARADE_OK&&charade_compact_screen_present(&cs)==CHARADE_OK);
        /* Previous snapshots differ after earlier recovery, but desired grids must match. */
        CHECK(charade_compact_canvas_expand(&cs.front,&ex)==CHARADE_OK);
        for(uint32_t y=0;y<H;++y)for(uint32_t x=0;x<W;++x)CHECK(eq(f+(size_t)y*S+x,expanded+(size_t)y*S+x));
        if(i>0)CHECK(capeq(&a,&c));
    }
    CHECK(charade_compact_canvas_clear(&cs.back,blank)==CHARADE_OK&&charade_compact_screen_present(&cs)==CHARADE_OK);
    return 0;
}
static int tracked_text(void)
{
    charade_style plain=charade_style_new();
    CHECK(charade_canvas_clear(&scr.back,plain)==CHARADE_OK&&charade_screen_present_tracked(&scr)==CHARADE_OK);
    charade_canvas v;CHECK(charade_canvas_window(&v,&scr.back,(charade_rect){5,7,12,4})==CHARADE_OK);
    const char text[]="界a\tX\r\ne\xcc\x81";
    CHECK(charade_canvas_draw_text(&v,1,0,text,sizeof text-1u,plain,NULL)==CHARADE_OK);
    CHECK(charade_damage_test(&dm,6,7)&&charade_damage_test(&dm,6,8)&&!charade_damage_test(&dm,6,9));
    CHECK(charade_screen_present_tracked(&scr)==CHARADE_OK&&charade_damage_empty(&dm));
    for(uint32_t y=0;y<H;++y)for(uint32_t x=0;x<W;++x)CHECK(eq(f+(size_t)y*S+x,b+(size_t)y*S+x));
    return 0;
}
static int migration(void)
{
    charade_compact next;charade_style st[64];charade_glyph_entry g[16];uint32_t ss2[128],gs2[32];
    CHECK(charade_compact_init(&next,st,64,ss2,128,g,16,gs2,32)==CHARADE_OK);
    /* Force different style ID assignment, then migrate the live subset. */
    charade_cell blank={0};blank.text[0]=' ';blank.len=blank.width=1;blank.style=charade_style_fg(charade_style_new(),charade_color_ansi(12));charade_cell8 t;
    CHECK(charade_compact_encode(&next,&blank,&t)==CHARADE_OK);
    for(uint32_t row=0;row<H;++row){
        CHECK(charade_compact_migrate(&pool,&next,cb+(size_t)row*S,cf+(size_t)row*S,W,W)==CHARADE_OK);
        for(uint32_t col=0;col<W;++col){size_t i=(size_t)row*S+col;charade_cell x,y;CHECK(charade_compact_decode(&pool,cb[i],&x)==CHARADE_OK&&charade_compact_decode(&next,cf[i],&y)==CHARADE_OK&&eq(&x,&y));}
    }
    CHECK(next.styles_used<=2&&next.glyphs_used==0);
    return 0;
}
int main(void){if(run_test()||frames()||overlays()||tracked_text()||migration())return 1;puts("P2.1: 1000 exact run maps; 3000 three-way matched frames; 500 overlays; migration and failure recovery");return 0;}
