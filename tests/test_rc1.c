#include "charade_x.h"
#include <stdio.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%d: %s\n",__LINE__,#x);return 1;}}while(0)
#define W 33u
#define H 17u
#define N (W*H)
static charade_x_receiver a,b;
static charade_cell8 grids[4][N];
static charade_x_style styles[4][4];
static uint64_t words[64];
static const charade_x_limits limits={CHARADE_X_FEATURES_P5,N,32768,4,0,0,128,W,H,CHARADE_CELL_TEXT_CAP};
static int setup(size_t cap){
    charade_x_bank ba[2]={{.styles=styles[0],.style_cap=4},{.styles=styles[1],.style_cap=4}};
    charade_x_bank bb[2]={{.styles=styles[2],.style_cap=4},{.styles=styles[3],.style_cap=4}};
    CHECK(charade_x_receiver_init(&a,limits,grids[0],grids[1],N,ba)==CHARADE_OK);
    CHECK(charade_x_receiver_init(&b,limits,grids[2],grids[3],N,bb)==CHARADE_OK);
    CHECK(charade_x_receiver_enable_sparse(&b,words,cap)==CHARADE_OK);
    return 0;
}
static int record(uint8_t op,const uint8_t *p,size_t n,charade_status expected){
    CHECK(charade_x_receive(&a,op,p,n)==expected);CHECK(charade_x_receive(&b,op,p,n)==expected);
    CHECK(a.epoch==b.epoch&&a.seq==b.seq&&a.width==b.width&&a.height==b.height&&a.open==b.open&&a.failed==b.failed);
    CHECK(a.styles==b.styles&&a.glyphs==b.glyphs&&a.paints==b.paints);
    if(a.seq){size_t bytes=(size_t)a.width*a.height*sizeof(*a.front);CHECK(!memcmp(a.front,b.front,bytes));
        if(!b.open&&b.dirty.levels)CHECK(!memcmp(b.front,b.stage,bytes));}
    return 0;
}
static int begin(uint32_t ep,uint16_t w,uint16_t h){uint8_t p[12];charade_x_u32(p,ep);charade_x_u32(p+4,a.seq+1);charade_x_u16(p+8,w);charade_x_u16(p+10,h);return record(CHARADE_X_BEGIN,p,sizeof p,CHARADE_OK);}
static int end(uint8_t op,charade_status st){uint8_t p[4];charade_x_u32(p,a.seq+1);return record(op,p,sizeof p,st);}
static int style(void){uint8_t p[45]={0};charade_x_style s=charade_x_style_plain(charade_style_new());charade_x_style_write(p+2,&s);return record(CHARADE_X_STYLE,p,sizeof p,CHARADE_OK);}
static int rect(uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint32_t c){uint8_t p[16];charade_x_u16(p,x);charade_x_u16(p+2,y);charade_x_u16(p+4,w);charade_x_u16(p+6,h);charade_x_cell_write(p+8,(charade_cell8){c,0,1,0});return record(CHARADE_X_FILL_RECT,p,sizeof p,CHARADE_OK);}
static int run(uint16_t x,uint16_t y,charade_cell8 c,charade_cell8 d,unsigned count,charade_status st){uint8_t p[23];charade_x_u16(p,x);charade_x_u16(p+2,y);charade_x_u16(p+4,(uint16_t)count);p[6]=0;charade_x_cell_write(p+7,c);charade_x_cell_write(p+15,d);return record(CHARADE_X_RUN,p,7u+8u*count,st);}
static int keyframe(uint32_t ep,uint16_t w,uint16_t h){CHECK(!begin(ep,w,h));CHECK(!style());CHECK(!rect(0,0,w,h,' '));CHECK(!end(CHARADE_X_COMMIT,CHARADE_OK));return 0;}
static uint32_t rng=42;static uint32_t rnd(void){rng=rng*1664525u+1013904223u;return rng>>16u;}
static int randomized(size_t cap){CHECK(!setup(cap));CHECK(!keyframe(1,W,H));
    for(unsigned i=0;i<2500u;++i){CHECK(!begin(a.epoch,a.width,a.height));
        if(i%17u==0)CHECK(!rect(0,0,a.width,a.height,'D'));
        else for(unsigned j=0;j<1u+i%11u;++j){uint16_t x=(uint16_t)(rnd()%a.width),y=(uint16_t)(rnd()%a.height);CHECK(!rect(x,y,1,1,'A'+rnd()%26u));}
        CHECK(!end(i%7u==0?CHARADE_X_ABORT:CHARADE_X_COMMIT,CHARADE_OK));
        if(i%113u==0){CHECK(!begin(a.epoch+1u,7,3));CHECK(!style());CHECK(!rect(0,0,7,3,'X'));CHECK(!end(CHARADE_X_ABORT,CHARADE_OK));}
        if(i%251u==0){CHECK(!keyframe(a.epoch+1u,7,3));CHECK(!keyframe(a.epoch+1u,W,H));}
    }return 0;}
static int invalid(void){charade_cell8 wide={0x754cu,0,2,0},cont={0,0,0,CHARADE_CELL8_CONT},normal={'X',0,1,0},bad={0,99,1,0};
    for(unsigned which=0;which<5u;++which){CHECK(!setup(64));CHECK(!keyframe(1,W,H));CHECK(!begin(1,W,H));CHECK(!run(7,8,wide,cont,2,CHARADE_OK));CHECK(!end(CHARADE_X_COMMIT,CHARADE_OK));
        CHECK(!begin(1,W,H));
        if(which<2u){CHECK(!run((uint16_t)(7u+which),8,normal,normal,1,CHARADE_OK));CHECK(!end(CHARADE_X_COMMIT,CHARADE_ERR_INVALID_ARGUMENT));}
        else if(which==2u){CHECK(!run(4,4,normal,bad,2,CHARADE_ERR_INVALID_ARGUMENT));}
        else if(which==3u){CHECK(!rect(0,0,W,H,'R'));CHECK(!end(CHARADE_X_ABORT,CHARADE_OK));}
        else{CHECK(!run(4,4,normal,normal,1,CHARADE_OK));charade_x_parser p;CHECK(charade_x_parser_init(&p,&b,CHARADE_X_MODE_DCS)==CHARADE_OK);size_t used;CHECK(charade_x_feed(&p,"!",1,&used)==CHARADE_ERR_INVALID_ARGUMENT&&used==1);CHECK(!memcmp(b.front,b.stage,N*sizeof(*b.front)));}
        CHECK(b.front[8u*W+7u].width==2&&b.front[8u*W+8u].flags==CHARADE_CELL8_CONT&&b.front[4u*W+4u].glyph==' ');
    }return 0;}
int main(void){CHECK(!randomized(64));CHECK(!randomized(1));CHECK(!invalid());puts("RC1: 5000 differential transactions, abort/reset, dense fallback, wide and framing failures");return 0;}
