#include "charade_scene.h"
#include "charade_compact_program.h"
#include "charade_components.h"
#include "marionette.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x);return 1;}}while(0)
#define W 32u
#define H 12u
static charade_cell8 front[W*H],back[W*H];
static charade_cell reference[W*H],expanded[W*H];
static charade_style styles[64];static charade_glyph_entry glyphs[32];static uint32_t ss[128],gs[64];
static uint64_t scene_words[32],present_words[32],ref_words[32];static char output[65536];
static charade_compact pool;static charade_damage scene,present,refdamage;static charade_compact_screen screen;
static size_t bytes;
static charade_status sink(void *ctx,const char *data,size_t n){(void)ctx;(void)data;bytes+=n;return CHARADE_OK;}
static charade_status setup(void){
    charade_status st=charade_compact_init(&pool,styles,64,ss,128,glyphs,32,gs,64);if(st!=CHARADE_OK)return st;
    if(!charade_damage_init(&scene,W,H,scene_words,32)||!charade_damage_init(&present,W,H,present_words,32)||!charade_damage_init(&refdamage,W,H,ref_words,32))return CHARADE_ERR_CAPACITY;
    charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;caps.utf8=true;
    return charade_compact_screen_init(&screen,&pool,front,W*H,back,W*H,W,H,0,&present,output,sizeof output,caps,sink,NULL);
}
static charade_status panel(void *ctx,charade_paint *p,const charade_layout_result *g){
    const char *text=ctx;charade_style st=charade_style_fg(charade_style_new(),charade_color_ansi((uint8_t)(text[0]%8)));
    charade_status rc=charade_paint_fill(p,g->box," ",1,st);if(rc!=CHARADE_OK)return rc;
    return charade_paint_text(p,g->box.x,g->box.y,text,strlen(text),st,NULL);
}
static charade_status fail(void *ctx,charade_paint *p,const charade_layout_result *g){(void)ctx;(void)p;(void)g;return CHARADE_ERR_IO;}
static charade_layout_result geometry(charade_rect r){charade_layout_result g={0};g.valid=true;g.box=g.clip=g.content=g.content_clip=r;return g;}
static uint32_t rng=42;
static uint32_t rnd(void){rng=rng*1664525u+1013904223u;return rng;}
static int scene_test(void){
    CHECK(setup()==CHARADE_OK);charade_canvas a,b;charade_paint p,q;
    CHECK(charade_canvas_init(&a,reference,W,H,0)==CHARADE_OK&&charade_canvas_init(&b,expanded,W,H,0)==CHARADE_OK);
    CHECK(charade_paint_init(&p,&screen.back)==CHARADE_OK&&charade_paint_init_inline(&q,&a)==CHARADE_OK);
    charade_layout_result g[3]={geometry((charade_rect){0,0,W,H}),geometry((charade_rect){1,1,14,5}),geometry((charade_rect){4,2,12,3})};
    charade_scene_node nodes[]={{g,panel,"base界\n界界"},{g+1,panel,"界hello\nsecond line"},{g+2,panel,"overlay界"}};
    charade_style bg=charade_style_new();CHECK(charade_damage_mark(&scene,0,0,W,H));
    for(unsigned i=0;i<2000;++i){
        unsigned k=1u+rnd()%2u;CHECK(charade_layout_invalidate(&g[k],&scene)==CHARADE_OK);
        uint32_t x=rnd()%W,y=rnd()%H,w=rnd()%(W-x+1u),h=rnd()%(H-y+1u);g[k]=geometry((charade_rect){x,y,w,h});
        CHECK(charade_layout_invalidate(&g[k],&scene)==CHARADE_OK);
        CHECK(charade_damage_mark(&refdamage,0,0,W,H));
        CHECK(charade_scene_repaint(&q,&refdamage,nodes,3,bg)==CHARADE_OK);
        CHECK(charade_scene_repaint(&p,&scene,nodes,3,bg)==CHARADE_OK&&charade_damage_empty(&scene));
        CHECK(charade_compact_canvas_expand(&screen.back,&b)==CHARADE_OK);
        for(unsigned j=0;j<W*H;++j){charade_cell *c=reference+j,*d=expanded+j;CHECK(c->len==d->len&&c->width==d->width&&c->continuation==d->continuation&&charade_style_equal(c->style,d->style)&&!memcmp(c->text,d->text,c->len));}
        CHECK(charade_compact_screen_present(&screen)==CHARADE_OK);
    }
    CHECK(charade_damage_mark(&scene,0,0,W,H));nodes[2].paint=fail;
    CHECK(charade_scene_repaint(&p,&scene,nodes,3,bg)==CHARADE_ERR_IO&&!charade_damage_empty(&scene));
    nodes[2].paint=panel;CHECK(charade_scene_repaint(&p,&scene,nodes,3,bg)==CHARADE_OK);
    CHECK(charade_scene_repaint(&p,&present,nodes,3,bg)==CHARADE_ERR_INVALID_ARGUMENT);
    return 0;
}
typedef struct model{unsigned updates,views;charade_spinner spinner;} model;
static charade_status update(void *v,const charade_msg *msg,charade_cmd_queue *q,void *ctx){(void)msg;(void)q;(void)ctx;model *m=v;++m->updates;return charade_spinner_step(&m->spinner,100);}
static charade_status view(void *v,charade_paint *p,void *ctx){(void)ctx;model *m=v;++m->views;return charade_spinner_paint(&m->spinner,p,0,0);}
static int program_test(void){
    CHECK(setup()==CHARADE_OK);model m={0};CHECK(charade_spinner_default(&m.spinner)==CHARADE_OK);
    charade_compact_program p;charade_program_config config={0};charade_msg events[2],msg={0};charade_cmd commands[2];
    config.model=&m;config.update=update;config.events=events;config.event_cap=2;config.commands=commands;config.command_cap=2;
    CHECK(charade_compact_program_init(&p,&config,&screen,view,false)==CHARADE_OK);
    CHECK(p.loop.screen.front.cells==NULL&&p.loop.screen.back.cells==NULL);
    bytes=0;CHECK(charade_program_step(&p.loop,0)==CHARADE_OK&&m.views==1&&bytes>0);
    size_t before=bytes;CHECK(charade_program_step(&p.loop,0)==CHARADE_OK&&m.views==1&&before==bytes);
    msg.type=CHARADE_MSG_KEY;CHECK(charade_program_send(&p.loop,msg)==CHARADE_OK);
    CHECK(charade_program_step(&p.loop,0)==CHARADE_OK&&m.updates==1&&m.views==2);
    CHECK(charade_compact_program_resize(&p,front,W*H,back,W*H,W,H,0,&present)==CHARADE_OK);
    CHECK(charade_program_step(&p.loop,0)==CHARADE_OK&&m.updates==2&&m.views==3);
    charade_program_quit(&p.loop);CHECK(charade_program_run(&p.loop)==CHARADE_OK);
    return 0;
}
static int anchor_test(void){
    charade_layout_node n[3];charade_layout_result r[3]={0};charade_layout_item items[3];charade_layout_slot slots[3];charade_layout_work work={items,3,slots,3};
    for(unsigned i=0;i<3;++i)n[i]=charade_layout_node_new();
    n[0].kind=CHARADE_LAYOUT_ANCHOR;n[1].parent=n[2].parent=0;
    n[1].anchor_end[0]=(charade_layout_anchor){5000,-1};n[2].anchor_start[0]=(charade_layout_anchor){5000,0};
    n[2].anchor_end[1]=(charade_layout_anchor){10000,-1};
    for(uint32_t w=2;w<300;++w){CHECK(charade_layout_run(n,3,(charade_rect){4,7,w,20},r,&work,NULL)==CHARADE_OK);
        CHECK(r[1].box.x==4&&r[1].box.w==w/2-1&&r[2].box.x==4+w/2&&r[2].box.w==w-w/2&&r[2].box.h==19);}
    n[2].anchor_start[0].basis_points=10001;CHECK(charade_layout_run(n,3,(charade_rect){4,7,80,20},r,&work,NULL)==CHARADE_ERR_INVALID_ARGUMENT&&r[2].box.x==4+299/2);
    return 0;
}
static int diagnostics_test(void){
    double x[]={1.0},a[256],b[256],values[1];uint32_t ba[3],bb[3];marionette_solver s;
    marionette_constraint rows[]={{x,10,MARIONETTE_EQ,MARIONETTE_REQUIRED,0},{x,12,MARIONETTE_EQ,MARIONETTE_STRONG,2},{x,7,MARIONETTE_GE,MARIONETTE_WEAK,1}};
    CHECK(marionette_init(&s,1,3,a,b,256,ba,bb,3,100)==MARIONETTE_OK&&marionette_build(&s,rows,3)==MARIONETTE_OK);
    marionette_diagnostics d;CHECK(marionette_residuals(&s,rows,3,values,1,&d)==MARIONETTE_OK);
    CHECK(values[0]==10&&d.max_required_abs==0&&d.soft_cost[0]==4&&d.soft_cost[1]==0&&d.soft_cost[2]==0);
    CHECK(marionette_edit_rhs(&s,0,5)==MARIONETTE_OK);
    CHECK(marionette_residuals(&s,rows,3,values,1,&d)==MARIONETTE_INVALID&&d.soft_cost[0]==4);
    rows[0].rhs=5;CHECK(marionette_residuals(&s,rows,3,values,1,&d)==MARIONETTE_OK&&d.soft_cost[0]==14&&d.soft_cost[2]==2);
    return 0;
}
int main(void){if(scene_test()||program_test()||anchor_test()||diagnostics_test())return 1;puts("P3 final: 2000 scene frames, failure retry, compact event loop");return 0;}
