/* SPDX-License-Identifier: MIT */
#include "charade_x_screen.h"
#include "charade_fx.h"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x);return 1;}}while(0)
#define OK(x) CHECK((x)==CHARADE_OK)
#define W 12u
#define H 6u
#define CW 8u
#define CH 12u
#define N (W*H)
#define PW (W*CW)
#define PH (H*CH)
#define PN (PW*PH)
static charade_cell8 front[N],back[N],rf[N],rs[N],old[N];
static charade_style styles[64];static charade_glyph_entry glyphs[16],rg[2][16];
static charade_x_style ext[64],rstyles[2][64];static charade_x_paint paints[2],rp[2][2];
static uint32_t ss[128],gs[32];static uint64_t dw[32];static char output[32768];
static charade_compact pool;static charade_damage damage;static charade_compact_screen screen;
static charade_x_receiver receiver;static charade_x_parser parser;static charade_x_sender sender;
static charade_fx_pixel a[PN],b[PN];
static charade_fx_surface sa={a,PW,PH,PW,PN},sb={b,PW,PH,PW,PN};
static charade_fx_rect full={0,0,PW,PH};
static charade_x_limits limits={CHARADE_X_FEATURES_P5,N,32768,64,16,2,512,W,H,CHARADE_CELL_TEXT_CAP};
static charade_x_bank banks[2]={{rstyles[0],rg[0],rp[0],64,16,2},{rstyles[1],rg[1],rp[1],64,16,2}};
static bool bad_mask;static unsigned calls;static uint32_t rng=31;
static uint32_t rnd(void){rng=rng*1664525u+1013904223u;return rng;}
static charade_status mask(void *ctx,charade_str text,uint8_t cols,uint16_t attrs,charade_fx_mask *out)
{
    (void)ctx;(void)cols;(void)attrs;++calls;
    static const uint8_t ink[]={255,0,0,255,128,0,255,255,0};
    static const uint8_t solid[]={255};
    if(bad_mask){*out=(charade_fx_mask){ink,3,3,3,2};return CHARADE_OK;}
    *out=text.len==1u&&text.data[0]=='#'?(charade_fx_mask){solid,1,1,1,1}:(charade_fx_mask){ink,3,3,3,9};return CHARADE_OK;
}
static uint64_t scratch[16384];
static charade_fx_config cfg={CW,CH,{255,255,255},{0,0,0},mask,NULL,scratch,16384};
static charade_status sink(void *ctx,const char *p,size_t n){(void)ctx;for(size_t i=0;i<n;){size_t k=1u+rnd()%17u;if(k>n-i)k=n-i;size_t used=0;charade_status st=charade_x_feed(&parser,p+i,k,&used);if(st!=CHARADE_OK)return st;if(used!=k)return CHARADE_ERR_IO;i+=k;}return CHARADE_OK;}
static int setup(void)
{
    OK(charade_compact_init(&pool,styles,64,ss,128,glyphs,16,gs,32));CHECK(charade_damage_init(&damage,W,H,dw,32));
    charade_caps caps={0};caps.utf8=true;caps.color=CHARADE_PROFILE_TRUECOLOR;
    OK(charade_compact_screen_init(&screen,&pool,front,N,back,N,W,H,W,&damage,output,sizeof output,caps,sink,NULL));
    OK(charade_x_receiver_init(&receiver,limits,rf,rs,N,banks));OK(charade_x_parser_init(&parser,&receiver,CHARADE_X_MODE_BINARY));
    OK(charade_x_sender_init(&sender,&screen,limits,CHARADE_X_MODE_BINARY));OK(charade_x_sender_enable_variants(&sender,ext,64));
    paints[0]=(charade_x_paint){.kind=1,.scope=2,.count=2,.stops={{0,{255,0,0,255}},{65535,{0,0,255,255}}}};
    paints[1]=(charade_x_paint){.kind=2,.scope=0,.count=2,.stops={{0,{255,255,255,255}},{65535,{0,255,0,0}}}};
    OK(charade_x_sender_resources(&sender,paints,2,NULL,0));return 0;
}
static int scalar_math(void)
{
    CHECK(fabsf(charade_fx_srgb_to_linear(0.5f)-0.21404114f)<1e-6f);
    charade_fx_pixel red={1,0,0,0.5f},blue={0,0,1,1};
    charade_fx_pixel p=charade_fx_over(blue,red,1,0);CHECK(p.r==0.5f&&p.b==0.5f&&p.a==1.0f);
    uint8_t out[4];charade_fx_export(p,out);CHECK(out[0]==188&&out[1]==0&&out[2]==188&&out[3]==255);
    p=charade_fx_over((charade_fx_pixel){0.1f,0.2f,0.3f,0.5f},(charade_fx_pixel){0.4f,0.5f,0.6f,0.5f},1,1);
    CHECK(fabsf(p.r-0.17f)<1e-6f&&fabsf(p.a-0.75f)<1e-6f);
    CHECK(fabsf(charade_fx_blend(0.2f,0.5f,2)-0.6f)<1e-6f);CHECK(fabsf(charade_fx_blend(0.2f,0.5f,3)-0.2f)<1e-6f);CHECK(charade_fx_blend(0.8f,0.5f,4)==1.0f);
    charade_x_paint paint={.kind=1,.count=2,.stops={{0,{255,0,0,255}},{65535,{0,0,255,0}}}};
    charade_fx_brush brush=charade_fx_brush_make(&paint,blue,&cfg,PW,PH,0,0,8,12,0);
    p=charade_fx_brush_sample(&brush,4,6);CHECK(p.r==1.0f&&p.b==0.0f&&p.a==0.5f);
    charade_x_style s=charade_x_style_plain(charade_style_new());s.animation=1;s.period_ms=1000;
    CHECK(charade_fx_phase(&s,(charade_fx_time){1500,false})==0.5);CHECK(charade_fx_pulse(0.5)==0.0f);CHECK(charade_fx_phase(&s,(charade_fx_time){1500,true})==0.0);
    s.mirror=1;s.rotation=9000;s.baseline=250;
    charade_fx_transform t=charade_fx_transform_make(&cfg,&s,1,1,1);double u,v;charade_fx_local(t,t.cx,t.cy,&u,&v);CHECK(u==0.5&&v==0.5&&t.cy==15.0);
    /* Compare every integral-box sample to a naive independently enumerated box. */
    const uint8_t sample[]={0,32,255,128,220,16};charade_fx_mask gm={sample,3,2,3,6};
    t=charade_fx_transform_make(&cfg,&s,1,1,1);charade_fx_integral shape=charade_fx_integral_shape(t);CHECK(charade_fx_integral_words(shape)<=16384u);
    charade_fx_integral_build(&shape,gm,t,scratch);
    for(uint32_t y=2;y<30;++y)for(uint32_t x=2;x<30;++x)for(unsigned rad=1;rad<5;++rad){float sum=0.0f;
        for(int j=-(int)rad;j<=(int)rad;++j)for(int i=-(int)rad;i<=(int)rad;++i)sum+=charade_fx_sample(gm,t,(double)x+i+0.5,(double)y+j+0.5);
        float d=(float)(2u*rad+1u);CHECK(fabsf(charade_fx_box(&shape,x,y,rad)-sum/(d*d))<1e-6f);}
    return 0;
}
static int variants(void)
{
    CHECK(!setup());charade_x_style s=charade_x_style_plain(charade_style_new());s.glow=16;s.glow_rgba[0]=255;s.glow_rgba[3]=255;
    uint16_t red,blue,repeated;OK(charade_x_sender_variant(&sender,&s,&red));s.glow_rgba[0]=0;s.glow_rgba[2]=255;OK(charade_x_sender_variant(&sender,&s,&blue));OK(charade_x_sender_variant(&sender,&s,&repeated));CHECK(red!=blue&&blue==repeated&&pool.variant_count==2u);
    charade_cell8 token;OK(charade_x_variant_token(&pool,red,"#",1,&token));OK(charade_compact_canvas_put_token(&screen.back,2,2,token));OK(charade_x_variant_token(&pool,blue,"#",1,&token));OK(charade_compact_canvas_put_token(&screen.back,5,2,token));
    OK(charade_x_sender_present(&sender,false));CHECK(receiver.front[2*W+2].style==red&&receiver.front[2*W+5].style==blue);CHECK(receiver.bank[receiver.active].styles[red].glow_rgba[0]==255&&receiver.bank[receiver.active].styles[blue].glow_rgba[2]==255);
    charade_cell c;OK(charade_cell_make(&c,"A",1,s.base));OK(charade_compact_encode(&pool,&c,&token));CHECK(token.style!=red&&token.style!=blue);
    OK(charade_fx_render(&receiver,&cfg,sa,full,(charade_fx_time){0,false}));
    size_t need;OK(charade_fx_scratch_words(&receiver,&cfg,&need));CHECK(need>0&&need<=16384u);
    charade_fx_config tiny=cfg;tiny.scratch_words=need-1u;CHECK(charade_fx_render(&receiver,&tiny,sb,full,(charade_fx_time){0,false})==CHARADE_ERR_CAPACITY);
    CHECK(a[(2*CH+CH/2)*PW+2*CW-1].r>0.0f);CHECK(a[(2*CH+CH/2)*PW+5*CW-1].b>0.0f);
    /* Fallback-only migration must not silently collapse variants. */
    charade_compact next={0};CHECK(charade_compact_migrate(&pool,&next,&token,old,1,N)==CHARADE_ERR_UNSUPPORTED);
    s.glow=65;CHECK(charade_x_sender_variant(&sender,&s,&repeated)==CHARADE_ERR_INVALID_ARGUMENT);
    /* New plain styles after first presentation get synchronized automatically. */
    OK(charade_cell_make(&c,"B",1,charade_style_fg(s.base,charade_color_rgb(1,2,3))));OK(charade_compact_canvas_put(&screen.back,0,0,&c));OK(charade_x_sender_present(&sender,false));CHECK(receiver.styles==pool.styles_used);
    return 0;
}
static int randomized(void)
{
    CHECK(!setup());uint16_t ids[20];
    for(unsigned i=0;i<20;++i){charade_x_style s=charade_x_style_plain(charade_style_new());s.fg_paint=(uint16_t)(i%2u);s.bg_paint=i%4u==0u?0u:CHARADE_X_PAINT_NONE;s.rotation=(uint16_t)(i*1800u);s.scale=(uint16_t)(500u+i*110u);s.baseline=(int16_t)((int)i*100-950);s.mirror=(uint8_t)(i%4u);s.glow=(uint8_t)(i%4u*8u);s.glow_rgba[0]=120;s.glow_rgba[2]=255;s.glow_rgba[3]=160;s.blend=(uint8_t)(i%5u);s.decoration=(uint8_t)(i%6u);s.opacity=(uint8_t)(100u+i*7u);s.animation=(uint8_t)(i%4u);s.period_ms=s.animation?1000u+i*32u:0;OK(charade_x_sender_variant(&sender,&s,ids+i));}
    OK(charade_x_sender_present(&sender,false));charade_fx_time prev={0,false};OK(charade_fx_render(&receiver,&cfg,sa,full,prev));memcpy(old,receiver.front,sizeof old);
    for(unsigned frame=1;frame<=250;++frame){
        if(frame%3u){for(unsigned j=0;j<1u+frame%4u;++j){unsigned kind=(rnd()>>16u)%4u;const char *g=kind==0u?"界":kind==1u?"e\xcc\x81":kind==2u?"X":" ";charade_cell8 t;OK(charade_x_variant_token(&pool,ids[(rnd()>>16u)%20u],g,strlen(g),&t));OK(charade_compact_canvas_put_token(&screen.back,(rnd()>>16u)%W,(rnd()>>16u)%H,t));}}
        OK(charade_x_sender_present(&sender,false));charade_fx_time now={frame*37u,frame%13u==0u};charade_fx_rect clip;
        OK(charade_fx_damage(&receiver,&cfg,old,N,receiver.epoch,W,H,prev,now,false,&clip));
        OK(charade_fx_render(&receiver,&cfg,sa,clip,now));OK(charade_fx_render(&receiver,&cfg,sb,full,now));CHECK(!memcmp(a,b,sizeof a));
        for(size_t i=0;i<PN;++i){CHECK(isfinite(a[i].r)&&a[i].r>=-1e-6f&&a[i].r<=a[i].a+1e-6f);CHECK(a[i].a>=0.99999f&&a[i].a<=1.00001f);}
        memcpy(old,receiver.front,sizeof old);prev=now;
    }
    charade_fx_rect clip;OK(charade_fx_damage(&receiver,&cfg,old,N,receiver.epoch,W,H,prev,prev,false,&clip));CHECK(!clip.w&&!clip.h);
    OK(charade_fx_damage(&receiver,&cfg,NULL,0,0,0,0,prev,prev,false,&clip));CHECK(clip.w==PW&&clip.h==PH);
    CHECK(charade_fx_render(&receiver,&cfg,(charade_fx_surface){a,PW,PH,PW,PN-1},full,prev)==CHARADE_ERR_CAPACITY);
    bad_mask=true;charade_cell8 t;OK(charade_x_variant_token(&pool,ids[0],"X",1,&t));OK(charade_compact_canvas_put_token(&screen.back,0,0,t));OK(charade_x_sender_present(&sender,false));CHECK(charade_fx_render(&receiver,&cfg,sa,full,prev)==CHARADE_ERR_INVALID_ARGUMENT);bad_mask=false;
    return 0;
}
static int client_adapter(void)
{
    CHECK(!setup());OK(charade_x_sender_present(&sender,false));charade_fx_client client;OK(charade_fx_client_init(&client,old,N));charade_fx_rect rect;
    OK(charade_fx_client_present(&client,&receiver,&cfg,sa,(charade_fx_time){0,false},false,&rect));CHECK(rect.w==PW&&rect.h==PH);
    OK(charade_fx_client_present(&client,&receiver,&cfg,sa,(charade_fx_time){100,false},false,&rect));CHECK(!rect.w&&!rect.h);
    charade_x_style s=charade_x_style_plain(charade_style_new());s.animation=1;s.period_ms=1000;uint16_t id;OK(charade_x_sender_variant(&sender,&s,&id));
    charade_cell8 t;OK(charade_x_variant_token(&pool,id,"#",1,&t));OK(charade_compact_canvas_put_token(&screen.back,3,3,t));OK(charade_x_sender_present(&sender,false));
    OK(charade_fx_client_present(&client,&receiver,&cfg,sa,(charade_fx_time){0,false},false,&rect));CHECK(rect.w&&rect.w<PW);
    OK(charade_x_sender_present(&sender,false));CHECK(!sender.last_bytes);uint32_t seq=receiver.seq;
    OK(charade_fx_client_present(&client,&receiver,&cfg,sa,(charade_fx_time){500,false},false,&rect));CHECK(rect.w&&receiver.seq==seq);
    CHECK(a[(3u*CH+1u)*PW+3u*CW+1u].r==0.0f);
    OK(charade_fx_client_present(&client,&receiver,&cfg,sa,(charade_fx_time){500,true},false,&rect));CHECK(a[(3u*CH+1u)*PW+3u*CW+1u].r==1.0f);
    bad_mask=true;CHECK(charade_fx_client_present(&client,&receiver,&cfg,sa,(charade_fx_time){0,false},true,&rect)==CHARADE_ERR_INVALID_ARGUMENT&&!client.valid);bad_mask=false;
    OK(charade_fx_client_present(&client,&receiver,&cfg,sa,(charade_fx_time){0,false},false,&rect));CHECK(rect.w==PW&&rect.h==PH);
    charade_x_receiver another=receiver;
    OK(charade_fx_client_present(&client,&another,&cfg,sa,(charade_fx_time){0,false},false,&rect));CHECK(rect.w==PW&&rect.h==PH);
    return 0;
}
static int wire(void)
{
    CHECK(!setup());OK(charade_x_sender_present(&sender,false));
    CHECK(sender.last_bytes==98u+2u*(5u+CHARADE_X_PAINT_BYTES)); /* begin, two PAINTs, default STYLE, FILL_RECT, cursor, commit */
    charade_paint p;OK(charade_paint_init(&p,&screen.back));OK(charade_paint_text(&p,0,0,"HELLO WORLD",11,charade_style_new(),NULL));
    OK(charade_x_sender_present(&sender,false));CHECK(sender.last_bytes==65u); /* two ASCII runs separated by unchanged space */
    for(unsigned i=0;i<11u;++i)CHECK(receiver.front[i].glyph==(uint8_t)"HELLO WORLD"[i]);
    uint8_t rec[16]={0};charade_x_u32(rec,1);charade_x_u32(rec+4,3);charade_x_u16(rec+8,W);charade_x_u16(rec+10,H);
    OK(charade_x_receive(&receiver,CHARADE_X_BEGIN,rec,12));memset(rec,0,sizeof rec);charade_x_u16(rec+4,1);rec[6]=2;rec[9]=27;
    CHECK(charade_x_receive(&receiver,CHARADE_X_RUN,rec,10)==CHARADE_ERR_INVALID_ARGUMENT&&receiver.seq==2);
    CHECK(!setup());OK(charade_x_sender_present(&sender,false));charade_x_limits l=limits,l2=limits;l2.features=CHARADE_X_FEATURES;OK(charade_x_negotiate(l,l2,&l));CHECK(l.features==CHARADE_X_FEATURES);
    receiver.limits.features=CHARADE_X_FEATURES;memset(rec,0,sizeof rec);charade_x_u32(rec,1);charade_x_u32(rec+4,2);charade_x_u16(rec+8,W);charade_x_u16(rec+10,H);OK(charade_x_receive(&receiver,CHARADE_X_BEGIN,rec,12));
    memset(rec,0,sizeof rec);charade_x_u16(rec+4,W);charade_x_u16(rec+6,H);charade_x_cell_write(rec+8,(charade_cell8){' ',0,1,0});
    CHECK(charade_x_receive(&receiver,CHARADE_X_FILL_RECT,rec,16)==CHARADE_ERR_INVALID_ARGUMENT&&receiver.seq==1);
    return 0;
}
int main(void){CHECK(!scalar_math());CHECK(!variants());CHECK(!randomized());CHECK(!wire());CHECK(!client_adapter());printf("P5: variants, analytic compositing, 250 exact raster damage comparisons; %u glyph callbacks\n",calls);return 0;}
