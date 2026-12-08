#include "charade_x_screen.h"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x);return 1;}}while(0)
#define W 31u
#define H 11u
#define N (W*H)
static charade_cell8 front[N+H],back[N+H],rf[N],rs[N];
static charade_style styles[64];static charade_glyph_entry glyphs[32],rg[2][32];
static charade_x_style ext[64],rstyles[2][64];static charade_x_paint paints[4],rp[2][4];
static uint32_t ss[128],gs[64];static uint64_t dw[64],rdw[64];static char output[32768],capture[32768];
static charade_compact pool;static charade_damage damage;static charade_compact_screen screen;
static charade_x_receiver receiver;static charade_x_parser parser;static charade_x_sender sender;
static charade_x_limits limits={CHARADE_X_FEATURES,N,32768,64,32,4,128,W,H,CHARADE_CELL_TEXT_CAP};
static charade_x_bank banks[2]={{rstyles[0],rg[0],rp[0],64,32,4},{rstyles[1],rg[1],rp[1],64,32,4}};
static size_t bytes,fragment,fail_at;static uint32_t rng=42;static bool capture_only,sparse_mode;
static uint32_t rnd(void){rng=rng*1664525u+1013904223u;return rng;}
static charade_status sink(void *ctx,const char *p,size_t n){(void)ctx;if(n>sizeof capture)return CHARADE_ERR_CAPACITY;memcpy(capture,p,n);bytes=n;
    if(capture_only)return CHARADE_OK;
    size_t end=n<fail_at?n:fail_at;
    for(size_t i=0;i<end;){size_t k=1u+rnd()%fragment;if(k>end-i)k=end-i;size_t used=0;
        charade_status st=charade_x_feed(&parser,p+i,k,&used);if(st!=CHARADE_OK)return st;if(used!=k)return CHARADE_ERR_IO;i+=k;}
    return end==n?CHARADE_OK:CHARADE_ERR_IO;}
static int setup(charade_x_mode mode,uint32_t features){
    limits.features=features;bytes=0;fragment=13;fail_at=SIZE_MAX;capture_only=false;
    CHECK(charade_compact_init(&pool,styles,64,ss,128,glyphs,32,gs,64)==CHARADE_OK);
    CHECK(charade_damage_init(&damage,W,H,dw,64));charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;caps.utf8=true;
    CHECK(charade_compact_screen_init(&screen,&pool,front,N+H,back,N+H,W,H,W+1,&damage,output,sizeof output,caps,sink,NULL)==CHARADE_OK);
    CHECK(charade_x_receiver_init(&receiver,limits,rf,rs,N,banks)==CHARADE_OK);
    if(sparse_mode)CHECK(charade_x_receiver_enable_sparse(&receiver,rdw,64)==CHARADE_OK);
    CHECK(charade_x_parser_init(&parser,&receiver,mode)==CHARADE_OK);
    CHECK(charade_x_sender_init(&sender,&screen,limits,mode)==CHARADE_OK);return 0;}
static int equal_grid(void){
    CHECK(receiver.seq==sender.seq&&receiver.epoch==sender.epoch&&receiver.width==screen.back.width&&receiver.height==screen.back.height);
    CHECK(receiver.styles==pool.styles_used&&receiver.glyphs==pool.glyphs_used);
    const charade_x_bank *b=receiver.bank+receiver.active;
    for(size_t i=0;i<receiver.styles;++i)CHECK(charade_style_equal(b->styles[i].base,pool.styles[i]));
    for(size_t i=0;i<receiver.glyphs;++i)CHECK(b->glyphs[i].len==pool.glyphs[i].len&&b->glyphs[i].width==pool.glyphs[i].width&&!memcmp(b->glyphs[i].text,pool.glyphs[i].text,pool.glyphs[i].len));
    for(uint32_t y=0;y<receiver.height;++y)for(uint32_t x=0;x<receiver.width;++x)CHECK(charade_compact_cell_equal(receiver.front[y*receiver.width+x],screen.back.cells[y*screen.back.stride+x]));
    CHECK(charade_x_cursor_equal(receiver.cursor,sender.cursor));
    if(sparse_mode)CHECK(!memcmp(receiver.front,receiver.stage,(size_t)receiver.width*receiver.height*sizeof(*rf)));
    return 0;}
static int negotiation(void){uint8_t buf[32];charade_x_limits a=limits,b=limits,c;
    b.max_cells=100;b.max_width=10;b.features=CHARADE_X_BINARY;b.glyph_bytes=8;
    CHECK(charade_x_hello_encode(b,buf)==CHARADE_OK);CHECK(charade_x_hello_decode(buf,&c)==CHARADE_OK);
    CHECK(c.max_cells==100&&c.features==CHARADE_X_BINARY&&c.glyph_bytes==8);
    CHECK(charade_x_negotiate(a,c,&c)==CHARADE_OK&&c.max_width==10&&c.max_cells==100);
    buf[31]=1;CHECK(charade_x_hello_decode(buf,&c)!=CHARADE_OK);buf[31]=0;buf[3]=2;CHECK(charade_x_hello_decode(buf,&c)==CHARADE_ERR_UNSUPPORTED);
    a.features=CHARADE_X_DCS;CHECK(charade_x_negotiate(a,b,&c)==CHARADE_ERR_UNSUPPORTED);return 0;}
static int randomized(charade_x_mode mode,uint32_t features){
    CHECK(!setup(mode,features));charade_paint p;CHECK(charade_paint_init(&p,&screen.back)==CHARADE_OK);
    charade_style style=charade_style_fg(charade_style_new(),charade_color_rgb(21,120,220));
    CHECK(charade_paint_text(&p,1,1,"界e\xcc\x81",6,style,NULL)==CHARADE_OK);
    paints[0]=(charade_x_paint){.kind=1,.scope=2,.count=2,.angle=4500,.stops={{0,{0,0,255,255}},{65535,{255,0,0,255}}}};
    for(size_t i=0;i<pool.styles_used;++i)ext[i]=charade_x_style_plain(pool.styles[i]);
    ext[1].fg_paint=0;ext[1].glow=16;ext[1].glow_rgba[2]=255;ext[1].glow_rgba[3]=255;ext[1].rotation=1200;ext[1].baseline=-250;ext[1].animation=2;ext[1].period_ms=1200;
    CHECK(charade_x_sender_resources(&sender,paints,1,ext,pool.styles_used)==CHARADE_OK);
    CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK&&!equal_grid());
    CHECK(receiver.bank[receiver.active].styles[1].baseline==-250&&receiver.bank[receiver.active].styles[1].period_ms==1200);
    CHECK(receiver.bank[receiver.active].paints[0].stops[1].rgba[0]==255);
    CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK&&sender.last_bytes==0);
    const char *text[]={"A","B","界","e\xcc\x81","👩‍💻"," "};
    for(unsigned i=0;i<1000u;++i){
        for(unsigned j=0;j<1u+i%17u;++j){unsigned k=(rnd()>>16u)%6u;uint32_t x=(rnd()>>16u)%W,y=(rnd()>>16u)%H;
            charade_style st=charade_style_fg(charade_style_new(),charade_color_ansi((uint8_t)((rnd()>>16u)%16u)));
            CHECK(charade_paint_put(&p,x,y,text[k],strlen(text[k]),st)==CHARADE_OK);}
        CHECK(charade_compact_screen_set_cursor(&screen,(rnd()>>16u)%W,(rnd()>>16u)%H,i%3u==0,CHARADE_CURSOR_BAR)==CHARADE_OK);
        if(i%127u==0)charade_x_sender_request_reset(&sender);
        CHECK(charade_x_sender_present(&sender,i%19u==0)==CHARADE_OK&&!equal_grid());
    }
    CHECK(charade_x_finish(&parser)==CHARADE_OK);
    CHECK(charade_x_sender_resize(&sender,front,N+H,back,N+H,20,9,0,NULL)==CHARADE_OK);
    CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK&&!equal_grid());
    return 0;}
static int truncation(charade_x_mode mode){
    CHECK(!setup(mode,CHARADE_X_FEATURES));capture_only=true;CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK);size_t n=bytes;
    for(size_t k=0;k<n;++k){CHECK(charade_x_receiver_init(&receiver,limits,rf,rs,N,banks)==CHARADE_OK);if(sparse_mode)CHECK(charade_x_receiver_enable_sparse(&receiver,rdw,64)==CHARADE_OK);CHECK(charade_x_parser_init(&parser,&receiver,mode)==CHARADE_OK);
        size_t used=0;CHECK(charade_x_feed(&parser,capture,k,&used)==CHARADE_OK&&used==k);CHECK(receiver.seq==0);
        if(k){CHECK(charade_x_finish(&parser)!=CHARADE_OK);}
        CHECK(receiver.seq==0);}
    return 0;}
static int failures(charade_x_mode mode){
    CHECK(!setup(mode,CHARADE_X_FEATURES));CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK);uint32_t seq=sender.seq;
    CHECK(charade_compact_canvas_put_token(&screen.back,4,5,(charade_cell8){'X',0,1,0})==CHARADE_OK);
    size_t cap=screen.terminal.output_cap;screen.terminal.output_cap=1;CHECK(charade_x_sender_present(&sender,false)==CHARADE_ERR_CAPACITY);
    CHECK(sender.seq==seq&&receiver.seq==seq&&!charade_damage_empty(&damage));screen.terminal.output_cap=cap;
    fail_at=5;CHECK(charade_x_sender_present(&sender,false)==CHARADE_ERR_IO&&sender.failed);CHECK(sender.seq==seq&&receiver.seq==seq&&!charade_damage_empty(&damage));
    CHECK(charade_x_sender_present(&sender,false)==CHARADE_ERR_STATE);CHECK(charade_x_finish(&parser)!=CHARADE_OK);
    return 0;}
static int malformed(void){
    CHECK(!setup(CHARADE_X_MODE_BINARY,CHARADE_X_FEATURES));CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK);uint32_t seq=receiver.seq;
    uint8_t p[64]={0};charade_x_u32(p,receiver.epoch);charade_x_u32(p+4,seq+1);charade_x_u16(p+8,W);charade_x_u16(p+10,H);
    CHECK(charade_x_receive(&receiver,CHARADE_X_BEGIN,p,12)==CHARADE_OK);
    charade_x_u16(p,0);charade_x_u16(p+2,0);charade_x_u16(p+4,1);p[6]=0;charade_x_cell_write(p+7,(charade_cell8){0,0,0,CHARADE_CELL8_CONT});
    CHECK(charade_x_receive(&receiver,CHARADE_X_RUN,p,15)==CHARADE_OK);charade_x_u32(p,seq+1);CHECK(charade_x_receive(&receiver,CHARADE_X_ABORT,p,4)==CHARADE_OK);
    CHECK(receiver.seq==seq&&!receiver.open&&receiver.front[0].glyph==' ');
    charade_x_u32(p,receiver.epoch);charade_x_u32(p+4,seq+1);charade_x_u16(p+8,W);charade_x_u16(p+10,H);CHECK(charade_x_receive(&receiver,CHARADE_X_BEGIN,p,12)==CHARADE_OK);
    charade_x_u16(p,0);charade_x_u16(p+2,0);charade_x_u16(p+4,1);p[6]=0;charade_x_cell_write(p+7,(charade_cell8){0,0,0,CHARADE_CELL8_CONT});
    CHECK(charade_x_receive(&receiver,CHARADE_X_RUN,p,15)==CHARADE_OK);charade_x_u32(p,seq+1);CHECK(charade_x_receive(&receiver,CHARADE_X_COMMIT,p,4)!=CHARADE_OK);
    CHECK(receiver.failed&&receiver.seq==seq&&receiver.front[0].glyph==' ');
    /* Explicit bad resource and control glyph; no committed bank modification. */
    CHECK(!setup(CHARADE_X_MODE_BINARY,CHARADE_X_FEATURES));charade_x_u32(p,1);charade_x_u32(p+4,1);charade_x_u16(p+8,W);charade_x_u16(p+10,H);
    CHECK(charade_x_receive(&receiver,CHARADE_X_BEGIN,p,12)==CHARADE_OK);p[0]=p[1]=0;p[2]=1;p[3]=1;p[4]=27;
    CHECK(charade_x_receive(&receiver,CHARADE_X_GLYPH,p,5)==CHARADE_ERR_INVALID_UTF8&&receiver.seq==0);
    return 0;}
static int budgets(void){
    CHECK(!setup(CHARADE_X_MODE_BINARY,CHARADE_X_FEATURES));CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK);
    uint8_t p[64]={0};uint32_t seq=receiver.seq;charade_x_u32(p,receiver.epoch);charade_x_u32(p+4,seq+1);charade_x_u16(p+8,W);charade_x_u16(p+10,H);
    CHECK(charade_x_receive(&receiver,CHARADE_X_BEGIN,p,12)==CHARADE_OK);
    charade_x_u16(p,0);charade_x_u16(p+2,0);charade_x_u16(p+4,W);p[6]=1;charade_x_cell_write(p+7,(charade_cell8){'X',0,1,0});
    for(unsigned i=0;i<H;++i)CHECK(charade_x_receive(&receiver,CHARADE_X_RUN,p,15)==CHARADE_OK);
    CHECK(charade_x_receive(&receiver,CHARADE_X_RUN,p,15)==CHARADE_ERR_CAPACITY);
    CHECK(receiver.seq==seq&&receiver.front[0].glyph==' ');
    CHECK(!setup(CHARADE_X_MODE_BINARY,CHARADE_X_FEATURES));CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK);
    capture_only=true;charade_x_sender_request_reset(&sender);CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK);size_t n=bytes;
    size_t used=0;CHECK(charade_x_feed(&parser,capture,n-1,&used)==CHARADE_OK&&receiver.epoch==1&&receiver.seq==1);
    CHECK(charade_x_finish(&parser)==CHARADE_ERR_IO&&receiver.epoch==1&&receiver.seq==1&&receiver.front[0].glyph==' ');
    CHECK(!setup(CHARADE_X_MODE_DCS,CHARADE_X_FEATURES));CHECK(charade_x_sender_present(&sender,false)==CHARADE_OK);
    const char bad[]="\033[>777;1;4294967296~";CHECK(charade_x_feed(&parser,bad,sizeof bad-1,&used)!=CHARADE_OK&&receiver.seq==1);
    CHECK(!setup(CHARADE_X_MODE_BINARY,CHARADE_X_BINARY));charade_x_style st=charade_x_style_plain(pool.styles[0]);st.glow=16;
    CHECK(charade_x_sender_resources(&sender,NULL,0,&st,1)==CHARADE_OK);
    CHECK(charade_x_sender_present(&sender,false)==CHARADE_ERR_INVALID_ARGUMENT&&receiver.seq==0&&sender.seq==0);
    return 0;
}
typedef struct xmodel {unsigned updates,views;} xmodel;
static charade_status update(void *v,const charade_msg *m,charade_cmd_queue *q,void *ctx){(void)m;(void)q;(void)ctx;++((xmodel*)v)->updates;return CHARADE_OK;}
static charade_status view(void *v,charade_paint *p,void *ctx){(void)ctx;xmodel *m=v;++m->views;char c=(char)('A'+m->updates%26u);return charade_paint_put(p,1,1,&c,1,charade_style_new());}
static int driven(void){CHECK(!setup(CHARADE_X_MODE_BINARY,CHARADE_X_FEATURES));xmodel m={0};charade_x_program prog;
    charade_program_config cfg={0};charade_msg events[2],msg={0};charade_cmd commands[2];cfg.model=&m;cfg.update=update;cfg.events=events;cfg.event_cap=2;cfg.commands=commands;cfg.command_cap=2;
    CHECK(charade_x_program_init(&prog,&cfg,&sender,view,false)==CHARADE_OK);
    CHECK(charade_program_step(&prog.loop,0)==CHARADE_OK&&m.views==1&&receiver.seq==1);
    CHECK(prog.loop.screen.front.cells==NULL&&prog.loop.screen.back.cells==NULL);
    msg.type=CHARADE_MSG_KEY;CHECK(charade_program_send(&prog.loop,msg)==CHARADE_OK);
    CHECK(charade_program_step(&prog.loop,0)==CHARADE_OK&&receiver.front[W+1].glyph=='B');
    CHECK(charade_x_program_resize(&prog,front,N+H,back,N+H,W,H,W+1,&damage)==CHARADE_OK);
    CHECK(charade_program_step(&prog.loop,0)==CHARADE_OK&&receiver.epoch==2&&!equal_grid());
    charade_program_quit(&prog.loop);CHECK(charade_program_run(&prog.loop)==CHARADE_OK);return 0;}
int main(void){CHECK(!negotiation());for(unsigned pass=0;pass<2u;++pass){sparse_mode=pass!=0;CHECK(!randomized(CHARADE_X_MODE_BINARY,CHARADE_X_FEATURES));CHECK(!randomized(CHARADE_X_MODE_DCS,CHARADE_X_FEATURES));
    CHECK(!randomized(CHARADE_X_MODE_DCS,CHARADE_X_FEATURES&~(CHARADE_X_CSI|CHARADE_X_RLE)));
    CHECK(!randomized(CHARADE_X_MODE_BINARY,CHARADE_X_FEATURES_P5));
    CHECK(!randomized(CHARADE_X_MODE_DCS,CHARADE_X_FEATURES_P5));
    CHECK(!truncation(CHARADE_X_MODE_BINARY));CHECK(!truncation(CHARADE_X_MODE_DCS));CHECK(!failures(CHARADE_X_MODE_BINARY));CHECK(!failures(CHARADE_X_MODE_DCS));CHECK(!malformed());CHECK(!budgets());CHECK(!driven());}
    puts("P4/RC1: negotiation, 10000 fragmented frames, truncation, abort, failure and epoch tests passed");return 0;}
