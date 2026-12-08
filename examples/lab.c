/* SPDX-License-Identifier: MIT
 * Compact interactive smoke-test application. Fixed 80x24 logical viewport;
 * no runtime allocation. Use Tab, +/- (or Up/Down), Ctrl-Q or Esc.
 */
#define CHARADE_IMPLEMENTATION
#include "charade_compact_program.h"
#include "charade_components.h"
#include "charade_layout.h"
#define CHARADE_POSIX_IMPLEMENTATION
#include "charade_posix.h"
#include <stdio.h>
#include <unistd.h>
#define W 80u
#define H 24u
#define N (W*H)
#define TRY(call) do{charade_status st_=(call);if(st_!=CHARADE_OK)return st_;}while(0)
#define STR(s) {s,sizeof(s)-1u}
static charade_cell8 front[N],back[N];
static charade_style styles[128];static charade_glyph_entry glyphs[512];
static uint32_t ss[256],gs[1024];static uint64_t dw[64];static char out[131072],in[512],edit[256];
static charade_msg events[64];static charade_cmd commands[16];static charade_timer timers[8];
static const charade_str names[]={STR("Overview"),STR("Editor"),STR("Protocol")};
static charade_layout_node nodes[5];static charade_layout_result geo[5];static charade_layout_item items[5];static charade_layout_slot slots[5];
typedef struct model{charade_tabs tabs;charade_progress progress;charade_spinner spinner;charade_textinput input;bool repaint;const char *notice;} model;
static charade_style color(uint8_t r,uint8_t g,uint8_t b,uint8_t br,uint8_t bg,uint8_t bb){return charade_style_bg(charade_style_fg(charade_style_new(),charade_color_rgb(r,g,b)),charade_color_rgb(br,bg,bb));}
static charade_status text(charade_paint *p,uint32_t x,uint32_t y,const char *s,charade_style st){return charade_paint_text(p,x,y,s,strlen(s),st,NULL);}
static charade_status start(void *m,charade_cmd_queue *q,void *ctx){(void)m;(void)ctx;return charade_cmd_push(q,charade_cmd_every(1u,100u));}
static charade_status update(void *ptr,const charade_msg *msg,charade_cmd_queue *q,void *ctx){(void)ctx;model *m=ptr;
    if(msg->type==CHARADE_MSG_TICK){if(m->tabs.active==0u)TRY(charade_spinner_step(&m->spinner,100));else if(m->tabs.active==1u)TRY(charade_cursor_step(&m->input.cursor,100));return CHARADE_OK;}
    if(msg->type==CHARADE_MSG_KEY){if(msg->as.key.code==CHARADE_KEY_ESCAPE||charade_key_is(msg,CHARADE_KEY_RUNE,'q',CHARADE_MOD_CTRL)||charade_key_is(msg,CHARADE_KEY_RUNE,'c',CHARADE_MOD_CTRL))return charade_cmd_push(q,charade_cmd_quit());
        if(msg->as.key.code==CHARADE_KEY_TAB){TRY(charade_tabs_update(&m->tabs,msg));TRY(charade_cursor_focus(&m->input.cursor,m->tabs.active==1u));m->repaint=true;return CHARADE_OK;}
        if(m->tabs.active==0u){double step=0.0;if(msg->as.key.code==CHARADE_KEY_UP||msg->as.key.rune=='+')step=.05;else if(msg->as.key.code==CHARADE_KEY_DOWN||msg->as.key.rune=='-')step=-.05;if(step)TRY(charade_progress_set(&m->progress,m->progress.percent+step));}}
    if(m->tabs.active==1u&&(msg->type==CHARADE_MSG_KEY||msg->type==CHARADE_MSG_PASTE)){charade_status st=charade_textinput_update(&m->input,msg);m->notice=st==CHARADE_OK?"Ready":charade_status_string(st);m->repaint=true;}
    return CHARADE_OK;}
static charade_status view(void *ptr,charade_paint *p,void *ctx){(void)ctx;model *m=ptr;
    charade_style base=color(220,230,245,17,24,39),panel=color(208,226,239,25,36,52),accent=color(103,232,249,25,36,52),muted=color(149,169,190,25,36,52),header=color(245,248,255,38,56,80);
    const charade_rect body=geo[3].box,side=geo[2].box;uint32_t x=body.x+2u,y=body.y+1u;
    if(m->repaint){TRY(charade_paint_fill(p,(charade_rect){0,0,W,H}," ",1,base));
        for(unsigned i=1;i<5u;++i)TRY(charade_paint_fill(p,geo[i].box," ",1,i==1u||i==4u?header:panel));
        TRY(text(p,2,0,"STRAYLIGHT  /  CHARADE LAB  /  0.1.0-rc1",header));
        TRY(text(p,side.x+1u,side.y+1u,"SYSTEM",accent));TRY(text(p,side.x+1u,side.y+3u,"8-byte cells\nRetained ANSI\nFixed storage\nLayout 2.0\nCHX v1",muted));
        TRY(text(p,2,H-1u,"Tab: next page  |  +/-: progress  |  Esc / Ctrl-Q: quit",header));
        m->tabs.active_style=charade_style_attributes(accent,CHARADE_ATTR_BOLD|CHARADE_ATTR_UNDERLINE,true);m->tabs.inactive_style=muted;
        TRY(charade_tabs_paint(&m->tabs,p,x,y));
        if(m->tabs.active==0u){TRY(text(p,x,y+3u,"LIVE COMPONENTS",accent));TRY(text(p,x+3u,y+5u,"Message-driven timer",panel));TRY(text(p,x,y+10u,"┌──────────┬──────────┐\n│   界     │  é   π   │\n└──────────┴──────────┘",accent));TRY(text(p,x,y+14u,"Braille: ⣀⣤⣶⣿⣷⣦⣄⡀",panel));}
        else if(m->tabs.active==1u){TRY(text(p,x,y+3u,"UNICODE INPUT",accent));TRY(text(p,x,y+7u,"Edit, move with arrows, paste a single line.",muted));TRY(text(p,x,y+9u,m->notice,panel));}
        else {TRY(text(p,x,y+3u,"CHARADE-X / TRANSACTIONAL PRESENTATION",accent));TRY(text(p,x,y+5u,"Binary and DCS framing\nSparse commit validation + rollback\nImmutable styles, paints, glyph IDs\nClient-local effects; no timer wire traffic\nUse charade_inspect_x to examine captures.",panel));}
        m->repaint=false;
    }
    if(m->tabs.active==0u){m->spinner.style=accent;TRY(charade_spinner_paint(&m->spinner,p,x,y+5u));m->progress.percent_style=panel;m->progress.full_style=panel;m->progress.empty_style=muted;TRY(charade_progress_paint(&m->progress,p,x,y+7u));}
    else if(m->tabs.active==1u){TRY(charade_paint_fill(p,(charade_rect){x,y+5u,m->input.width,1}," ",1,panel));m->input.text_style=panel;m->input.prompt_style=accent;TRY(charade_textinput_paint(&m->input,p,x,y+5u));}
    return CHARADE_OK;}
static charade_status run(charade_posix_terminal *term){
    uint32_t w,h;TRY(charade_posix_window_size(term,&w,&h));if(w<W||h<H)return CHARADE_ERR_BOUNDS;
    model m={.repaint=true,.notice="Ready"};TRY(charade_tabs_init(&m.tabs,names,3));TRY(charade_spinner_default(&m.spinner));TRY(charade_progress_init(&m.progress,48));m.progress.gradient=true;TRY(charade_progress_set(&m.progress,.65));
    TRY(charade_textinput_init(&m.input,edit,sizeof edit));m.input.width=50;m.input.prompt=(charade_str){"> ",2};TRY(charade_textinput_set(&m.input,"hello 界 é",strlen("hello 界 é")));TRY(charade_cursor_focus(&m.input.cursor,false));
    for(unsigned i=0;i<5u;++i){nodes[i]=charade_layout_node_new();if(i)nodes[i].parent=0;}
    const charade_layout_track cols[]={{19,19,0},{0,UINT32_MAX,1}},rows[]={{1,1,0},{0,UINT32_MAX,1},{1,1,0}};
    nodes[0].kind=CHARADE_LAYOUT_GRID;nodes[0].gap[0]=nodes[0].gap[1]=1;nodes[0].tracks[0]=cols;nodes[0].tracks[1]=rows;nodes[0].track_count[0]=2;nodes[0].track_count[1]=3;
    nodes[1].span[0]=2;nodes[2].start[1]=1;nodes[3].start[0]=nodes[3].start[1]=1;nodes[4].span[0]=2;nodes[4].start[1]=2;
    charade_layout_work work={items,5,slots,5};TRY(charade_layout_run(nodes,5,(charade_rect){0,0,W,H},geo,&work,NULL));
    charade_compact pool;charade_damage d;charade_compact_screen screen;charade_compact_program program;charade_program_config cfg={0};
    TRY(charade_compact_init(&pool,styles,128,ss,256,glyphs,512,gs,1024));if(!charade_damage_init(&d,W,H,dw,64))return CHARADE_ERR_CAPACITY;
    cfg.model=&m;cfg.init=start;cfg.update=update;cfg.backend=charade_posix_backend(term);cfg.caps=term->caps;cfg.events=events;cfg.event_cap=64;cfg.commands=commands;cfg.command_cap=16;cfg.timers=timers;cfg.timer_cap=8;cfg.read_buffer=in;cfg.read_cap=sizeof in;
    TRY(charade_compact_screen_init(&screen,&pool,front,N,back,N,W,H,0,&d,out,sizeof out,cfg.caps,cfg.backend.write,cfg.backend.ctx));
    TRY(charade_compact_screen_set_cursor(&screen,0,0,false,CHARADE_CURSOR_BLOCK));
    TRY(charade_compact_program_init(&program,&cfg,&screen,view,true));return charade_program_run(&program.loop);
}
int main(void){charade_posix_terminal term;charade_status st=charade_posix_init(&term,STDIN_FILENO,STDOUT_FILENO,true);
    if(st==CHARADE_OK){st=run(&term);charade_status restore=charade_posix_restore(&term);if(st==CHARADE_OK)st=restore;}
    if(st!=CHARADE_OK)fprintf(stderr,"charade_lab: %s (requires terminal at least 80x24)\n",charade_status_string(st));
    return st==CHARADE_OK?0:1;}
