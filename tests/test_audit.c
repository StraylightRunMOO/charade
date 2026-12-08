/* Regression checks for issues identified in the v0.2.0 audit. */
#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_compose.h"
#include "charade_flex.h"
#include "charade_components.h"
#include <stdio.h>
static unsigned fails;
#define CHECK(name, expr) do { bool ok = (expr); printf("%s: %s\n",name,ok?"PASS":"FAIL"); fails += !ok; } while (0)
static int poll_timeout;
static bool pending;
static unsigned updates;
static charade_status poll_fn(void *ctx,int ms){(void)ctx;poll_timeout=ms;return pending?CHARADE_OK:CHARADE_AGAIN;}
static charade_status read_fn(void *ctx,char *p,size_t cap,size_t *n){(void)ctx;if(cap<17)return CHARADE_ERR_CAPACITY;memset(p,'a',17);*n=17;pending=false;return CHARADE_OK;}
static charade_status update_fn(void *m,const charade_msg *msg,charade_cmd_queue *q,void *ctx){(void)m;(void)msg;(void)q;(void)ctx;++updates;return CHARADE_OK;}
static charade_status view_fn(void *m,charade_canvas *c,void *ctx){(void)m;(void)c;(void)ctx;return CHARADE_OK;}
int main(void){
 charade_style s=charade_style_new(); charade_cell cells[8], other[8]; charade_canvas c,w,d; charade_status st;
 charade_canvas_init(&c,cells,8,1,0); charade_canvas_init(&d,other,8,1,0); charade_canvas_clear(&c,s); charade_canvas_clear(&d,s);
 charade_canvas_draw_text(&c,0,0,"\xff",1,s,NULL);
 CHECK("malformed byte becomes U+FFFD",cells[0].len==3 && memcmp(cells[0].text,"\xef\xbf\xbd",3)==0);
 charade_canvas_clear(&c,s); charade_canvas_draw_text(&c,0,0,"A\xe2\x80\x8d\x1b",5,s,NULL);
 CHECK("control byte never stored in cell",memchr(cells[0].text,27,cells[0].len)==NULL);
 charade_canvas_clear(&c,s); charade_canvas_put(&c,0,0,"界",3,s); charade_canvas_window(&w,&c,(charade_rect){1,0,3,1}); charade_canvas_put(&w,0,0,"x",1,s);
 CHECK("window preserves parent wide owner invariant",cells[0].width!=2 || cells[1].continuation);
 charade_canvas_clear(&c,s); charade_canvas_put(&c,0,0,"界",3,s);
 charade_layer layers[2]={{&c,0,0,0,10,true},{&d,0,0,1,20,false}}; uint32_t order[2],x,y; uint64_t id; charade_compositor comp;
 charade_compositor_init(&comp,layers,2,order,2); st=charade_compositor_hit(&comp,1,0,&id,&x,&y);
 CHECK("wide glyph continuation is hittable",st==CHARADE_OK && id==10);
 charade_canvas_clear(&c,s); charade_canvas_clear(&d,s); charade_canvas_put(&c,0,0,"a",1,s); charade_canvas_put(&d,0,0,"b",1,s);
 charade_cell outcells[8]; charade_canvas out; charade_canvas_init(&out,outcells,8,1,0); charade_canvas_clear(&out,s);
 layers[1].visible=true; layers[0].z=2; layers[1].z=1; charade_compositor_compose(&comp,&out); layers[0].z=1; charade_compositor_compose(&comp,&out); charade_compositor_hit(&comp,0,0,&id,&x,&y);
 CHECK("composition and hit agree on tied z after change",outcells[0].text[0]=='b' && id==20);
 charade_canvas_clear(&c,s); charade_viewport vp; charade_viewport_init(&vp,3,1); charade_viewport_set_content(&vp,"界abc",6); charade_viewport_scroll(&vp,1,0); charade_viewport_view(&vp,&c,0,0);
 CHECK("scroll through wide glyph still draws following text",cells[1].text[0]=='a' || cells[0].text[0]=='a');
 charade_canvas_clear(&c,s); charade_canvas_draw_text(&c,0,0,"a\tb",3,s,&x);
 CHECK("tab measurement agrees with drawing",charade_text_width("a\tb",3)==x);
 charade_flex_node nodes[3]; charade_flex_item items[2]; uint32_t stack[3]; charade_flex_work work={items,2,stack,3};
 for(unsigned i=0;i<3;i++)charade_flex_node_init(&nodes[i]);
 nodes[1].grow=1;nodes[2].grow=1;charade_flex_add_child(nodes,3,0,1);charade_flex_add_child(nodes,3,0,2);charade_flex_layout(nodes,3,0,(charade_rect){0,0,5,1},&work);
 CHECK("equal grow fills odd-width container",nodes[1].rect.w+nodes[2].rect.w==5);
 charade_program p; charade_msg events[32], msg={0}; charade_cmd cmds[2]; char readbuf[32], output[1024]; charade_program_config cfg={0};
 cfg.update=update_fn;cfg.view=view_fn;cfg.backend.poll=poll_fn;cfg.backend.read=read_fn;cfg.front_cells=cells;cfg.back_cells=other;cfg.width=8;cfg.height=1;cfg.output=output;cfg.output_cap=sizeof output;cfg.events=events;cfg.event_cap=32;cfg.commands=cmds;cfg.command_cap=2;cfg.read_buffer=readbuf;cfg.read_cap=sizeof readbuf;
 charade_program_init(&p,&cfg);msg.type=CHARADE_MSG_USER;charade_program_send(&p,msg);charade_program_step(&p,-1);
 CHECK("queued event does not poll with infinite timeout",poll_timeout==0);
 updates=0;pending=true;st=charade_program_step(&p,0);CHECK("17 input keys delivered without overflow",st==CHARADE_OK && updates==17);
 /* A one-message queue must handle a full read over successive steps. */
 cfg.event_cap=1; charade_program_init(&p,&cfg); updates=0; pending=true;
 for(unsigned k=0;k<17;k++) { st=charade_program_step(&p,-1); if(st!=CHARADE_OK) break; }
 CHECK("one-slot event queue preserves batch",st==CHARADE_OK && updates==17 && p.read_pending==0);
 /* A malformed multibyte prefix produces a replacement, then reprocesses ASCII. */
 charade_input_parser parser; charade_msg event; size_t used,n;
 charade_input_init(&parser);
 st=charade_input_feed_ex(&parser,"\xe2" "a",2,&used,&event,1,&n);
 CHECK("backpressure preserves invalid UTF8 retry byte",st==CHARADE_AGAIN && used==1 && n==1 && event.as.key.rune==0xfffd);
 st=charade_input_feed_ex(&parser,"a",1,&used,&event,1,&n);
 CHECK("retry emits original ASCII",st==CHARADE_OK && used==1 && n==1 && event.as.key.rune=='a');
 /* Test both boundaries and nested views, including bulk clear. */
 charade_canvas inner; charade_canvas_clear(&c,s);
 charade_canvas_put(&c,1,0,"界",3,s); charade_canvas_put(&c,4,0,"界",3,s);
 charade_canvas_window(&w,&c,(charade_rect){1,0,5,1});
 charade_canvas_window(&inner,&w,(charade_rect){1,0,3,1});
 charade_canvas_clear_transparent(&inner);
 CHECK("nested clear repairs both outside partners",cells[1].width==1 && cells[5].continuation==0);
 charade_canvas_put(&c,1,0,"界",3,s); charade_canvas_put(&c,4,0,"界",3,s);
 charade_canvas_clear(&d,s); charade_canvas_window(&w,&d,(charade_rect){0,0,3,1});
 charade_canvas_clone(&w,&inner);
 CHECK("clone normalizes clipped wide glyphs",other[0].continuation==0 && other[2].width==1);
 charade_canvas_clear(&c,s); charade_canvas_put(&c,0,0,"\x1b",1,s);
 CHECK("direct control character not placed",cells[0].text[0]==' ');
 printf("sizeof cell=%zu canvas=%zu alignof canvas=%zu msg=%zu\n",sizeof(charade_cell),sizeof(charade_canvas),_Alignof(charade_canvas),sizeof(charade_msg));
 return fails?1:0;
}
