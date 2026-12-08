/* Layout, clipping, cache, compact paint, and constraint-island contracts. */
#include "charade_paint.h"
#include "marionette.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(e) do{if(!(e)){fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#e);return 1;}}while(0)
static uint32_t random_state=0x5134af21u;
static uint32_t rnd(void){random_state^=random_state<<13;random_state^=random_state>>17;random_state^=random_state<<5;return random_state;}
static charade_layout_node nodes[1024];
static charade_layout_result result[1024],old[1024];
static charade_layout_item items[1024];
static charade_layout_slot slots[1024];
static charade_layout_work work={items,1024,slots,1024};
static unsigned calls;
static charade_status wrapped(void *ctx,uint32_t w,uint32_t h,charade_extent *out)
{
    unsigned len=*(unsigned*)ctx;(void)h;++calls;
    *out=(charade_extent){len,w?len/w+(len%w!=0):0};return CHARADE_OK;
}
static charade_status broken(void *ctx,uint32_t w,uint32_t h,charade_extent *out)
{(void)ctx;(void)w;(void)h;(void)out;return CHARADE_ERR_IO;}
static void reset(size_t n){memset(result,0,n*sizeof(*result));for(size_t i=0;i<n;++i){nodes[i]=charade_layout_node_new();if(i)nodes[i].parent=0;}}
static bool contains(charade_rect p,charade_rect c){return c.x>=p.x&&c.y>=p.y&&(uint64_t)c.x+c.w<=(uint64_t)p.x+p.w&&(uint64_t)c.y+c.h<=(uint64_t)p.y+p.h;}
static int layout(void)
{
    reset(4);nodes[0].kind=CHARADE_LAYOUT_ROW;nodes[0].gap[0]=1;nodes[0].padding[0]=2;nodes[0].padding[2]=2;
    CHECK(charade_layout_run(nodes,4,(charade_rect){0,0,17,10},result,&work,NULL)==CHARADE_OK);
    CHECK(result[1].box.w==3&&result[2].box.w==4&&result[3].box.w==4&&result[3].box.x==11);
    /* capped weighted distribution redistributes surplus */
    nodes[1].flow.max=2;CHECK(charade_layout_run(nodes,4,(charade_rect){0,0,17,10},result,&work,NULL)==CHARADE_OK);
    CHECK(result[1].box.w==2&&result[2].box.w+result[3].box.w==9);
    /* explicit min and preferred constraints clip under impossible size */
    nodes[1].flow.min=nodes[1].flow.max=10;nodes[2].flow.min=10;
    CHECK(charade_layout_run(nodes,4,(charade_rect){0,0,5,1},result,&work,NULL)==CHARADE_OK);
    for(unsigned i=1;i<4;++i)CHECK(contains(result[0].content,result[i].box));
    /* width-aware height, nested grid, gap, spans and cache */
    unsigned len=24;reset(5);nodes[0].kind=CHARADE_LAYOUT_COLUMN;nodes[0].padding[0]=nodes[0].padding[2]=1;
    nodes[1].kind=CHARADE_LAYOUT_GRID;nodes[1].flow.weight=0;nodes[1].gap[0]=1;
    const charade_layout_track cols[]={{3,3,0},{0,UINT32_MAX,1}},rows[]={{0,UINT32_MAX,0},{0,UINT32_MAX,0}};
    nodes[1].tracks[0]=cols;nodes[1].tracks[1]=rows;nodes[1].track_count[0]=nodes[1].track_count[1]=2;
    nodes[2].parent=1;nodes[2].start[0]=1;nodes[2].measure=wrapped;nodes[2].ctx=&len;
    nodes[3].parent=1;nodes[3].span[0]=2;nodes[3].start[1]=1;nodes[3].axis[1].preferred=2;
    nodes[4].flow.weight=1;nodes[4].axis[1].min=1;
    charade_damage d;uint64_t words[64];CHECK(charade_damage_init(&d,80,40,words,64));calls=0;
    CHECK(charade_layout_run(nodes,5,(charade_rect){2,1,14,20},result,&work,&d)==CHARADE_OK);
    CHECK(result[2].content.w==8&&result[2].content.h==3&&result[3].box.w==12&&result[3].box.h==2);
    CHECK(result[1].box.h==5&&calls==2&&!charade_damage_empty(&d));
    charade_damage_clear(&d);CHECK(charade_layout_run(nodes,5,(charade_rect){2,1,14,20},result,&work,&d)==CHARADE_OK);
    CHECK(calls==2&&charade_damage_empty(&d));
    ++nodes[3].revision;CHECK(charade_layout_run(nodes,5,(charade_rect){2,1,14,20},result,&work,&d)==CHARADE_OK);
    CHECK(calls==2&&!charade_damage_empty(&d));charade_damage_clear(&d);
    ++nodes[2].revision;len=40;CHECK(charade_layout_run(nodes,5,(charade_rect){2,1,14,20},result,&work,&d)==CHARADE_OK);
    CHECK(calls==4&&result[2].box.h==5&&!charade_damage_empty(&d));
    memcpy(old,result,5*sizeof(*result));charade_damage_clear(&d);nodes[2].measure=broken;
    CHECK(charade_layout_run(nodes,5,(charade_rect){2,1,14,20},result,&work,&d)==CHARADE_ERR_IO);
    CHECK(!memcmp(old,result,5*sizeof(*result))&&charade_damage_empty(&d));
    nodes[2].measure=wrapped;nodes[3].span[0]=3;
    CHECK(charade_layout_run(nodes,5,(charade_rect){2,1,14,20},result,&work,&d)==CHARADE_ERR_BOUNDS);
    CHECK(!memcmp(old,result,5*sizeof(*result))&&charade_damage_empty(&d));
    /* Random trees: nested clipping, min/max/gaps, zero sizes, repeatability */
    for(unsigned t=0;t<5000;++t){size_t n=1+rnd()%96u;reset(n);for(size_t i=0;i<n;++i){if(i){nodes[i].parent=rnd()%(uint32_t)i;nodes[nodes[i].parent].kind=(uint8_t)(CHARADE_LAYOUT_ROW+rnd()%2u);}for(unsigned a=0;a<2;++a){nodes[i].axis[a].min=rnd()%12u;nodes[i].axis[a].max=nodes[i].axis[a].min+rnd()%40u;nodes[i].axis[a].align=(uint8_t)(rnd()%4u);nodes[i].gap[a]=rnd()%8u;}for(unsigned a=0;a<4;++a){nodes[i].padding[a]=rnd()%5u;nodes[i].border[a]=rnd()%2u;nodes[i].margin[a]=rnd()%5u;}nodes[i].flow=(charade_layout_track){rnd()%5u,5+rnd()%30u,rnd()%4u};}
        charade_rect root={rnd()%8u,rnd()%8u,rnd()%150u,rnd()%90u};CHECK(charade_layout_run(nodes,n,root,result,&work,NULL)==CHARADE_OK);
        for(size_t i=0;i<n;++i){CHECK(contains(result[i].box,result[i].content));CHECK(contains(result[i].box,result[i].clip));CHECK(contains(result[i].clip,result[i].content_clip));if(i)CHECK(contains(result[nodes[i].parent].content,result[i].box));}
        memcpy(old,result,n*sizeof(*result));CHECK(charade_layout_run(nodes,n,root,result,&work,NULL)==CHARADE_OK);
        for(size_t i=0;i<n;++i)CHECK(charade_layout_rect_equal(result[i].box,old[i].box)&&charade_layout_rect_equal(result[i].clip,old[i].clip));
    }
    /* Random explicit grids including spans, caps and impossible minima. */
    for(unsigned t=0;t<2000;++t){reset(12);nodes[0].kind=CHARADE_LAYOUT_GRID;charade_layout_track ts[2][8];
        for(unsigned a=0;a<2;++a){unsigned k=1+rnd()%8u;nodes[0].track_count[a]=k;nodes[0].tracks[a]=ts[a];nodes[0].gap[a]=rnd()%5u;
            for(unsigned j=0;j<k;++j){uint32_t min=rnd()%8u;ts[a][j]=(charade_layout_track){min,min+rnd()%25u,rnd()%5u};}
            for(unsigned j=1;j<12;++j){nodes[j].start[a]=rnd()%k;nodes[j].span[a]=1+rnd()%(k-nodes[j].start[a]);nodes[j].axis[a].preferred=rnd()%50u;}}
        CHECK(charade_layout_run(nodes,12,(charade_rect){0,0,rnd()%120u,rnd()%60u},result,&work,NULL)==CHARADE_OK);
        for(unsigned j=1;j<12;++j)CHECK(contains(result[0].content,result[j].box)&&contains(result[j].box,result[j].content));
    }
    /* Generation gate skips all layout callbacks only with explicit version. */
    reset(1);nodes[0].measure=wrapped;nodes[0].ctx=&len;calls=0;charade_layout_plan plan={0};
    CHECK(charade_layout_run_plan(&plan,1,nodes,1,(charade_rect){0,0,14,20},result,&work,NULL)==CHARADE_OK&&calls==2);
    CHECK(charade_layout_run_plan(&plan,1,nodes,1,(charade_rect){0,0,14,20},result,&work,NULL)==CHARADE_OK&&calls==2);
    ++nodes[0].revision;CHECK(charade_layout_run_plan(&plan,2,nodes,1,(charade_rect){0,0,14,20},result,&work,NULL)==CHARADE_OK&&calls==4);
    nodes[0].measure=broken;CHECK(charade_layout_run_plan(&plan,3,nodes,1,(charade_rect){0,0,14,20},result,&work,NULL)==CHARADE_ERR_IO&&plan.generation==2);
    /* Deep tree: no recursion. Max geometry with oversized insets. */
    reset(1024);for(unsigned i=0;i<1023;++i){nodes[i].kind=CHARADE_LAYOUT_COLUMN;nodes[i+1].parent=i;}
    CHECK(charade_layout_run(nodes,1024,(charade_rect){0,0,1,1},result,&work,NULL)==CHARADE_OK);
    reset(2);nodes[0].kind=CHARADE_LAYOUT_ROW;nodes[0].padding[0]=UINT32_MAX;nodes[0].border[0]=UINT32_MAX;
    CHECK(charade_layout_run(nodes,2,(charade_rect){0,0,UINT32_MAX,UINT32_MAX},result,&work,NULL)==CHARADE_OK);
    CHECK(result[1].box.x==UINT32_MAX&&result[1].box.w==0);
    return 0;
}
static charade_cell inline_cells[96],expanded[96];static charade_cell8 compact_cells[96];
static int paint(void)
{
    charade_canvas a,e;charade_compact_canvas b;charade_compact p;charade_style styles[16];charade_glyph_entry glyphs[16];uint32_t ss[32],gs[32];charade_paint x,y,u,v;
    CHECK(charade_compact_init(&p,styles,16,ss,32,glyphs,16,gs,32)==CHARADE_OK);
    CHECK(charade_canvas_init(&a,inline_cells,12,8,0)==CHARADE_OK&&charade_canvas_init(&e,expanded,12,8,0)==CHARADE_OK);
    CHECK(charade_compact_canvas_init(&b,&p,compact_cells,96,12,8,0)==CHARADE_OK);
    CHECK(charade_paint_init_inline(&x,&a)==CHARADE_OK&&charade_paint_init(&y,&b)==CHARADE_OK);
    charade_style st=charade_style_new();CHECK(charade_paint_fill(&x,x.clip," ",1,st)==CHARADE_OK&&charade_paint_fill(&y,y.clip," ",1,st)==CHARADE_OK);
    const char *txt[]={"界abc\tZ\r\nq","e\xcc\x81xyz",("\xff" "foo"),"AB\nCD","界界界"};
    for(unsigned k=0;k<3000;++k){charade_rect r={rnd()%13u,rnd()%9u,rnd()%13u,rnd()%9u};CHECK(charade_paint_clip(&u,&x,r)==CHARADE_OK&&charade_paint_clip(&v,&y,r)==CHARADE_OK);
        st=charade_style_fg(charade_style_new(),charade_color_ansi((uint8_t)(rnd()%8u)));
        if(k%4u==0){const char *g=k%8u==0?"界":"X";CHECK(charade_paint_fill(&u,r,g,strlen(g),st)==CHARADE_OK&&charade_paint_fill(&v,r,g,strlen(g),st)==CHARADE_OK);}
        else {const char *t=txt[rnd()%5u];uint32_t xx=rnd()%13u,yy=rnd()%9u;CHECK(charade_paint_text(&u,xx,yy,t,strlen(t),st,NULL)==CHARADE_OK&&charade_paint_text(&v,xx,yy,t,strlen(t),st,NULL)==CHARADE_OK);}
        CHECK(charade_compact_canvas_expand(&b,&e)==CHARADE_OK);
        for(unsigned i=0;i<96;++i){charade_cell *c=inline_cells+i,*d=expanded+i;CHECK(c->len==d->len&&c->width==d->width&&c->continuation==d->continuation&&charade_style_equal(c->style,d->style)&&!memcmp(c->text,d->text,c->len));}
    }return 0;
}
typedef struct island {marionette_solver solver;double d[500],e[500];uint32_t b[5],c[5];} island;
static charade_status arrange(void *ctx,unsigned axis,uint32_t avail,charade_layout_slot *s,uint32_t n)
{
    island *i=ctx;if(n!=2)return CHARADE_ERR_INVALID_ARGUMENT;
    if(axis){for(unsigned j=0;j<n;++j){s[j].offset=0;s[j].size=avail;}return CHARADE_OK;}
    if(marionette_edit_rhs(&i->solver,3,(double)avail-1.0)!=MARIONETTE_OK)return CHARADE_ERR_BOUNDS;
    double left;if(marionette_value(&i->solver,0,&left)!=MARIONETTE_OK)return CHARADE_ERR_STATE;
    charade_status st=charade_layout_snap(0.0,left,avail,&s[0].offset,&s[0].size);if(st!=CHARADE_OK)return st;
    return charade_layout_snap(left+1.0,(double)avail,avail,&s[1].offset,&s[1].size);
}
static int constraints(void)
{
    island i;double a[]={1,0},b[]={0,1},c[]={1,1};marionette_constraint rows[]={{a,16,MARIONETTE_GE,MARIONETTE_REQUIRED,0},{a,40,MARIONETTE_LE,MARIONETTE_REQUIRED,0},{b,24,MARIONETTE_GE,MARIONETTE_REQUIRED,0},{c,99,MARIONETTE_EQ,MARIONETTE_REQUIRED,0},{a,28,MARIONETTE_EQ,MARIONETTE_STRONG,1}};
    CHECK(marionette_init(&i.solver,2,5,i.d,i.e,500,i.b,i.c,5,1000)==MARIONETTE_OK&&marionette_build(&i.solver,rows,5)==MARIONETTE_OK);
    reset(3);nodes[0].kind=CHARADE_LAYOUT_ISLAND;nodes[0].island=arrange;nodes[0].ctx=&i;
    for(unsigned t=0;t<2000;++t){uint32_t w=41+rnd()%160u;double preferred=(double)(rnd()%80u)-20.0;
        CHECK(marionette_edit_rhs(&i.solver,4,preferred)==MARIONETTE_OK);
        CHECK(charade_layout_run(nodes,3,(charade_rect){0,0,w,20},result,&work,NULL)==CHARADE_OK);
        double expect=fmax(16.0,fmin(40.0,fmin(preferred,(double)w-25.0)));
        CHECK(result[1].box.w==(uint32_t)expect&&result[2].box.x==result[1].box.w+1u&&result[2].box.w+result[2].box.x==w);
    }
    double before,after;CHECK(marionette_value(&i.solver,0,&before)==MARIONETTE_OK);memcpy(old,result,3*sizeof(*result));
    CHECK(charade_layout_run(nodes,3,(charade_rect){0,0,40,20},result,&work,NULL)==CHARADE_ERR_BOUNDS);
    CHECK(marionette_value(&i.solver,0,&after)==MARIONETTE_OK&&before==after&&!memcmp(old,result,3*sizeof(*result)));
    CHECK(marionette_edit_rhs(&i.solver,4,NAN)==MARIONETTE_INVALID);
    /* Lex priority: a thousand weak units cannot override a strong target. */
    double one[]={1};marionette_constraint lex[]={{one,-10,MARIONETTE_GE,MARIONETTE_REQUIRED,0},{one,10,MARIONETTE_LE,MARIONETTE_REQUIRED,0},{one,-3,MARIONETTE_EQ,MARIONETTE_STRONG,1},{one,7,MARIONETTE_EQ,MARIONETTE_WEAK,1000000}};
    CHECK(marionette_init(&i.solver,1,4,i.d,i.e,500,i.b,i.c,5,1000)==MARIONETTE_OK&&marionette_build(&i.solver,lex,4)==MARIONETTE_OK);
    CHECK(marionette_value(&i.solver,0,&after)==MARIONETTE_OK&&fabs(after+3.0)<1e-8);
    CHECK(marionette_edit_rhs(&i.solver,2,-20)==MARIONETTE_OK&&marionette_value(&i.solver,0,&after)==MARIONETTE_OK&&fabs(after+10.0)<1e-8);
    CHECK(marionette_edit_rhs(&i.solver,0,20)==MARIONETTE_INFEASIBLE&&marionette_value(&i.solver,0,&after)==MARIONETTE_OK&&fabs(after+10.0)<1e-8);
    marionette_constraint tied[]={{one,1,MARIONETTE_EQ,MARIONETTE_REQUIRED,0},{one,1,MARIONETTE_EQ,MARIONETTE_REQUIRED,0}};
    CHECK(marionette_init(&i.solver,1,2,i.d,i.e,500,i.b,i.c,5,1000)==MARIONETTE_OK&&marionette_build(&i.solver,tied,2)==MARIONETTE_OK);
    CHECK(marionette_edit_rhs(&i.solver,0,2)==MARIONETTE_INFEASIBLE);
    const size_t ids[]={0,1};const double vals[]={2,2};
    CHECK(marionette_edit_rhs_many(&i.solver,ids,vals,2)==MARIONETTE_OK&&marionette_value(&i.solver,0,&after)==MARIONETTE_OK&&fabs(after-2.0)<1e-8);
    CHECK(marionette_edit_rhs_many(&i.solver,NULL,NULL,0)==MARIONETTE_OK);
    uint32_t pos,size;CHECK(charade_layout_snap(0,100.0/3,100,&pos,&size)==CHARADE_OK&&pos==0&&size==33);
    CHECK(charade_layout_snap(100.0/3,200.0/3,100,&pos,&size)==CHARADE_OK&&pos==33&&size==34);
    CHECK(charade_layout_snap(NAN,4,100,&pos,&size)==CHARADE_ERR_BOUNDS);
    CHECK(charade_layout_snap(0,(double)UINT32_MAX,UINT32_MAX,&pos,&size)==CHARADE_OK&&size==UINT32_MAX);
    return 0;
}
int main(void){if(layout()||paint()||constraints())return EXIT_FAILURE;puts("P3 layout/paint/islands OK");return EXIT_SUCCESS;}
