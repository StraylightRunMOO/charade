/* SPDX-License-Identifier: MIT
 * Self-contained CHARADE-X loopback demo. No escape sequences are written to
 * stdout by default; --binary/--dcs write capture bytes to stdout for tools.
 */
#define CHARADE_IMPLEMENTATION
#include "charade_x_screen.h"
#include <stdio.h>
#define W 40u
#define H 6u
#define N (W*H)
static charade_cell8 front[N],back[N],rf[N],rs[N];
static charade_style styles[8];static charade_glyph_entry glyphs[8],rg[2][8];
static charade_x_style rstyles[2][8],ext[8];static charade_x_paint paints[2],rp[2][2];
static uint32_t ss[16],gs[16];static uint64_t dw[32];static char output[16384];
static charade_x_receiver receiver;static charade_x_parser parser;static bool raw;
static charade_status sink(void *ctx,const char *p,size_t n){(void)ctx;size_t used=0;
    charade_status st=charade_x_feed(&parser,p,n,&used);
    if(st!=CHARADE_OK||used!=n)return CHARADE_ERR_IO;
    if(raw&&fwrite(p,1,n,stdout)!=n)return CHARADE_ERR_IO;
    return CHARADE_OK;}
#define TRY(x) do{charade_status st_=(x);if(st_!=CHARADE_OK){fprintf(stderr,"%s: %d\n",#x,st_);return 1;}}while(0)
int main(int argc,char **argv){
    charade_x_mode mode=CHARADE_X_MODE_BINARY;bool p5=false;
    if(argc>2)return 1;
    if(argc==2){if(!strcmp(argv[1],"--dcs")||!strcmp(argv[1],"--dcs-p5"))mode=CHARADE_X_MODE_DCS;else if(strcmp(argv[1],"--binary")&&strcmp(argv[1],"--binary-p5"))return 1;p5=strstr(argv[1],"-p5")!=NULL;raw=true;}
    charade_x_limits l={p5?CHARADE_X_FEATURES_P5:CHARADE_X_FEATURES,N,8192,8,8,2,512,W,H,CHARADE_CELL_TEXT_CAP},neg;
    uint8_t hello[32];TRY(charade_x_hello_encode(l,hello));TRY(charade_x_hello_decode(hello,&neg));TRY(charade_x_negotiate(l,neg,&neg));
    charade_x_bank bank[2]={{rstyles[0],rg[0],rp[0],8,8,2},{rstyles[1],rg[1],rp[1],8,8,2}};
    TRY(charade_x_receiver_init(&receiver,neg,rf,rs,N,bank));TRY(charade_x_parser_init(&parser,&receiver,mode));
    charade_compact pool;charade_damage d;charade_compact_screen screen;charade_x_sender sender;charade_paint paint;
    TRY(charade_compact_init(&pool,styles,8,ss,16,glyphs,8,gs,16));if(!charade_damage_init(&d,W,H,dw,32))return 1;
    charade_caps caps={0};caps.utf8=true;caps.color=CHARADE_PROFILE_TRUECOLOR;
    TRY(charade_compact_screen_init(&screen,&pool,front,N,back,N,W,H,0,&d,output,sizeof output,caps,sink,NULL));
    TRY(charade_paint_init(&paint,&screen.back));TRY(charade_x_sender_init(&sender,&screen,neg,mode));
    charade_style title=charade_style_fg(charade_style_new(),charade_color_rgb(160,220,255));
    TRY(charade_paint_text(&paint,2,1,"ENCHANTED SWORD",15,title,NULL));
    TRY(charade_paint_text(&paint,2,3,"界 e\xcc\x81",7,charade_style_new(),NULL));
    paints[0]=(charade_x_paint){.kind=1,.scope=1,.count=3,.angle=0,.x=2,.y=1,.w=15,.h=1,
        .stops={{0,{56,189,248,255}},{32768,{167,139,250,255}},{65535,{244,114,182,255}}}};
    for(size_t i=0;i<pool.styles_used;++i)ext[i]=charade_x_style_plain(pool.styles[i]);
    ext[1].fg_paint=0;ext[1].glow=24;ext[1].glow_rgba[0]=167;ext[1].glow_rgba[1]=139;ext[1].glow_rgba[2]=250;ext[1].glow_rgba[3]=192;
    ext[1].animation=2;ext[1].period_ms=1800;
    TRY(charade_x_sender_resources(&sender,paints,1,ext,pool.styles_used));TRY(charade_x_sender_present(&sender,false));size_t first=sender.last_bytes;
    TRY(charade_paint_text(&paint,2,4,"HP: 99",6,charade_style_new(),NULL));TRY(charade_x_sender_present(&sender,false));size_t delta=sender.last_bytes;
    TRY(charade_x_sender_present(&sender,false));TRY(charade_x_finish(&parser));
    if(!raw)printf("CHARADE-X v1: %u committed frames, epoch %u, %u x %u, %zu styles, %zu paints, %zu glyphs\nkeyframe: %zu B, delta: %zu B, idle: %zu B\n",receiver.seq,receiver.epoch,receiver.width,receiver.height,receiver.styles,receiver.paints,receiver.glyphs,first,delta,sender.last_bytes);
    return 0;
}
