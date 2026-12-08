/* Compact-first Layout 2.0 example, using no inline framebuffer. */
#define CHARADE_IMPLEMENTATION
#include "charade_paint.h"
#include <stdio.h>
#define W 80u
#define H 24u
static charade_cell8 front[W*H],back[W*H];
static charade_style styles[16];static charade_glyph_entry glyphs[16];
static uint32_t ss[32],gs[32];static uint64_t damage_words[64];static char output[65536];
static charade_layout_node nodes[5];static charade_layout_result result[5];
static charade_layout_item items[5];static charade_layout_slot slots[5];
static charade_status sink(void *ctx,const char *data,size_t len)
{return fwrite(data,1,len,(FILE*)ctx)==len?CHARADE_OK:CHARADE_ERR_IO;}
#define TRY(x) do{charade_status st=(x);if(st!=CHARADE_OK){fprintf(stderr,"layout demo: %d at line %d\n",st,__LINE__);return 1;}}while(0)
int main(void)
{
    charade_compact pool;charade_damage damage;charade_compact_screen screen;charade_paint paint,clipped;
    charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;caps.utf8=true;
    TRY(charade_compact_init(&pool,styles,16,ss,32,glyphs,16,gs,32));
    if(!charade_damage_init(&damage,W,H,damage_words,64))return 1;
    TRY(charade_compact_screen_init(&screen,&pool,front,W*H,back,W*H,W,H,0,&damage,output,sizeof output,caps,sink,stdout));
    TRY(charade_paint_init(&paint,&screen.back));
    for(unsigned i=0;i<5;++i){nodes[i]=charade_layout_node_new();if(i)nodes[i].parent=0;}
    nodes[0].kind=CHARADE_LAYOUT_GRID;nodes[0].gap[0]=nodes[0].gap[1]=1;
    const charade_layout_track cols[]={{21,21,0},{0,UINT32_MAX,1}},rows[]={{1,1,0},{0,UINT32_MAX,1},{1,1,0}};
    nodes[0].tracks[0]=cols;nodes[0].tracks[1]=rows;nodes[0].track_count[0]=2;nodes[0].track_count[1]=3;
    nodes[1].span[0]=2;nodes[2].start[1]=1;nodes[3].start[0]=nodes[3].start[1]=1;nodes[4].span[0]=2;nodes[4].start[1]=2;
    nodes[2].padding[0]=nodes[3].padding[0]=1;nodes[2].padding[1]=nodes[3].padding[1]=1;
    charade_layout_work work={items,5,slots,5};TRY(charade_layout_run(nodes,5,(charade_rect){0,0,W,H},result,&work,NULL));
    const char *text[]={""," CHARADE / LAYOUT 2.0","Explorer\n\n> charade_layout.h\n  charade_paint.h\n  marionette.h","Compact-first renderer\n\nGrid layout, caller-owned storage.\nUTF-8: π  界  é\n\nNo expanded framebuffer."," v0.1 | 8 bytes per cell | P3"};
    for(unsigned i=1;i<5;++i){charade_style style=charade_style_fg(charade_style_new(),charade_color_rgb(225,235,245));
        style=charade_style_bg(style,i==1||i==4?charade_color_rgb(39,70,95):i==2?charade_color_rgb(27,35,49):charade_color_rgb(20,27,39));
        TRY(charade_paint_clip(&clipped,&paint,result[i].clip));TRY(charade_paint_fill(&clipped,result[i].box," ",1,style));
        TRY(charade_paint_clip(&clipped,&paint,result[i].content_clip));TRY(charade_paint_text(&clipped,result[i].content.x,result[i].content.y,text[i],strlen(text[i]),style,NULL));}
    TRY(charade_compact_screen_present(&screen));TRY(charade_compact_screen_shutdown(&screen));return 0;
}
