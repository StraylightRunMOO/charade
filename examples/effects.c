/* SPDX-License-Identifier: MIT
 * Real protocol loopback -> software raster gallery. Glyph masks are supplied
 * by the host; tools/effects_gallery.py prepares them from a local font.
 */
#define CHARADE_IMPLEMENTATION
#include "charade_x_screen.h"
#include "charade_fx.h"
#include <stdio.h>
#include <stdlib.h>
#define W 64u
#define H 21u
#define CW 13u
#define CH 22u
#define N (W*H)
#define PW (W*CW)
#define PH (H*CH)
static charade_cell8 f[N],b[N],rf[N],rs[N];
static charade_style styles[96];static charade_glyph_entry glyphs[8],rg[2][8];
static charade_x_style ext[96],rstyles[2][96];static charade_x_paint paints[3],rp[2][3];
static uint32_t ss[192],gs[16];static uint64_t dw[128],scratch[65536];static char output[65536];
static uint8_t atlas[95][CW*CH];static charade_fx_pixel pixels[PW*PH];
static charade_x_receiver receiver;static charade_x_parser parser;static charade_compact pool;
static charade_damage damage;static charade_compact_screen screen;static charade_x_sender sender;static charade_paint paint;
static void ck(charade_status s){if(s!=CHARADE_OK){fprintf(stderr,"status %d\n",s);exit(1);}}
static charade_status sink(void *ctx,const char *p,size_t n){(void)ctx;size_t used=0;charade_status st=charade_x_feed(&parser,p,n,&used);return st==CHARADE_OK&&used!=n?CHARADE_ERR_IO:st;}
static charade_status glyph(void *ctx,charade_str s,uint8_t cols,uint16_t attrs,charade_fx_mask *out)
{(void)ctx;(void)cols;(void)attrs;unsigned ch=s.len==1u?(uint8_t)s.data[0]:'?';if(ch<32u||ch>126u)ch='?';*out=(charade_fx_mask){atlas[ch-32u],CW,CH,CW,CW*CH};return CHARADE_OK;}
static charade_style rgb(unsigned r,unsigned g,unsigned b0,unsigned br,unsigned bg,unsigned bb)
{return charade_style_bg(charade_style_fg(charade_style_new(),charade_color_rgb((uint8_t)r,(uint8_t)g,(uint8_t)b0)),charade_color_rgb((uint8_t)br,(uint8_t)bg,(uint8_t)bb));}
static void text(uint32_t x,uint32_t y,const char *s,charade_style style){ck(charade_paint_text(&paint,x,y,s,strlen(s),style,NULL));}
static void rich(uint32_t x,uint32_t y,const char *s,charade_x_style style){uint16_t id;ck(charade_x_sender_variant(&sender,&style,&id));ck(charade_x_paint_variant_text(&paint,x,y,s,strlen(s),id,NULL));}
static void panel(uint32_t x,uint32_t y,uint32_t w,uint32_t h,charade_style s){ck(charade_paint_fill(&paint,(charade_rect){x,y,w,h}," ",1,s));}
int main(int argc,char **argv)
{
    if(argc!=4){fprintf(stderr,"usage: %s atlas.raw elapsed_ms output.ppm\n",argv[0]);return 1;}
    FILE *in=fopen(argv[1],"rb");if(!in)return 1;size_t got=fread(atlas,1,sizeof atlas,in);int extra=fgetc(in);int close_in=fclose(in);if(got!=sizeof atlas||extra!=EOF||close_in)return 1;
    char *end;uint64_t elapsed=(uint64_t)strtoull(argv[2],&end,10);if(!*argv[2]||*end)return 1;
    charade_x_limits l={CHARADE_X_FEATURES_P5,N,65536,96,8,3,4096,W,H,CHARADE_CELL_TEXT_CAP};
    charade_x_bank banks[2]={{rstyles[0],rg[0],rp[0],96,8,3},{rstyles[1],rg[1],rp[1],96,8,3}};
    ck(charade_x_receiver_init(&receiver,l,rf,rs,N,banks));ck(charade_x_parser_init(&parser,&receiver,CHARADE_X_MODE_BINARY));
    ck(charade_compact_init(&pool,styles,96,ss,192,glyphs,8,gs,16));if(!charade_damage_init(&damage,W,H,dw,128))return 1;
    charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;caps.utf8=true;
    ck(charade_compact_screen_init(&screen,&pool,f,N,b,N,W,H,W,&damage,output,sizeof output,caps,sink,NULL));
    ck(charade_x_sender_init(&sender,&screen,l,CHARADE_X_MODE_BINARY));ck(charade_x_sender_enable_variants(&sender,ext,96));ck(charade_paint_init(&paint,&screen.back));
    paints[0]=(charade_x_paint){.kind=1,.scope=1,.count=3,.x=3,.y=2,.w=31,.h=1,.stops={{0,{70,225,255,255}},{32768,{174,146,255,255}},{65535,{255,100,160,255}}}};
    paints[1]=(charade_x_paint){.kind=1,.scope=1,.count=3,.x=3,.y=17,.w=58,.h=1,.stops={{0,{26,85,150,255}},{32768,{68,215,200,255}},{65535,{235,107,182,255}}}};
    paints[2]=(charade_x_paint){.kind=2,.scope=1,.count=2,.x=34,.y=5,.w=27,.h=4,.stops={{0,{85,115,180,255}},{65535,{20,30,49,255}}}};
    ck(charade_x_sender_resources(&sender,paints,3,NULL,0));
    charade_style body=rgb(205,217,238,16,22,36),sub=rgb(136,155,184,16,22,36),pane=rgb(218,229,247,24,33,51),label=rgb(126,149,182,24,33,51);
    panel(0,0,W,H,body);text(3,0,"STRAYLIGHT LABS  /  CHARADE-X  /  SOFTWARE ORACLE",sub);
    charade_x_style x=charade_x_style_plain(body);x.fg_paint=0;x.glow=12;x.glow_rgba[0]=100;x.glow_rgba[1]=160;x.glow_rgba[2]=255;x.glow_rgba[3]=230;x.scale=1450;
    /* Scale per glyph, so spaces are intentionally inserted between letters. */
    rich(3,2,"C H A R A D E - X",x);text(37,2,"P5 // PRESENTATION",sub);
    panel(3,5,29,7,pane);panel(34,5,27,7,pane);text(4,5,"01 / IMMUTABLE VARIANTS",label);text(35,5,"02 / TRANSFORMS",label);
    x=charade_x_style_plain(pane);x.glow=10;x.glow_rgba[0]=255;x.glow_rgba[1]=70;x.glow_rgba[2]=120;x.glow_rgba[3]=255;x.animation=3;x.period_ms=1600;rich(5,7,"RED GLOW",x);
    x.glow_rgba[0]=50;x.glow_rgba[1]=180;x.glow_rgba[2]=255;rich(18,7,"BLUE GLOW",x);text(5,9,"same ANSI fallback",label);text(5,10,"different 16-bit style IDs",label);
    x=charade_x_style_plain(pane);x.rotation=33000;x.scale=1300;rich(36,7,"T I L T",x);x.rotation=0;x.mirror=1;x.scale=1000;rich(46,7,"MIRROR",x);
    x=charade_x_style_plain(pane);rich(36,9,"x",x);x.scale=650;x.baseline=300;rich(37,9,"2",x);x.scale=1000;x.baseline=0;rich(39,9,"+ H",x);x.scale=650;x.baseline=-250;rich(42,9,"2",x);x.scale=1000;x.baseline=0;rich(43,9,"O",x);
    x.bg_paint=2;x.fg_paint=CHARADE_X_PAINT_NONE;x.opacity=190;rich(36,10,"RADIAL REGION",x);
    panel(3,13,58,3,pane);text(4,13,"03 / DECORATIONS",label);
    const char *names[]={"SINGLE","DOUBLE","DOTTED","DASHED","CURLY"};for(unsigned i=0;i<5u;++i){x=charade_x_style_plain(pane);x.decoration=(uint8_t)(i+1u);x.base.underline_color=charade_color_rgb(90,210,230);rich(4u+11u*i,14,names[i],x);}
    x=charade_x_style_plain(body);x.bg_paint=1;x.animation=2;x.period_ms=2400;rich(3,17,"                                                          ",x);
    text(3,18,"04 / CLIENT-LOCAL GRADIENT PHASE",sub);text(3,20,"8-BYTE CELLS  |  LINEAR LIGHT  |  NO PER-FRAME WIRE DATA",sub);
    ck(charade_x_sender_present(&sender,false));size_t keyframe=sender.last_bytes;ck(charade_x_sender_present(&sender,false));if(sender.last_bytes)return 1;
    charade_fx_config cfg={CW,CH,{205,217,238},{16,22,36},glyph,NULL,scratch,sizeof scratch/sizeof scratch[0]};size_t need;ck(charade_fx_scratch_words(&receiver,&cfg,&need));
    ck(charade_fx_render(&receiver,&cfg,(charade_fx_surface){pixels,PW,PH,PW,PW*PH},(charade_fx_rect){0,0,PW,PH},(charade_fx_time){elapsed,false}));
    FILE *out=fopen(argv[3],"wb");if(!out)return 1;if(fprintf(out,"P6\n%u %u\n255\n",PW,PH)<0)return 1;
    for(size_t i=0;i<PW*PH;++i){uint8_t rgba[4];charade_fx_export(pixels[i],rgba);if(fwrite(rgba,1,3,out)!=3)return 1;}
    if(fclose(out))return 1;
    fprintf(stderr,"frame %llu ms: %zu-byte keyframe, %zu styles, %zu scratch words; idle 0 bytes\n",(unsigned long long)elapsed,keyframe,receiver.styles,need);return 0;
}
