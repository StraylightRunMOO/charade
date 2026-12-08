/* P2: exact damage membership, stable snapshots, codec round trips. */
#include "charade_compact.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#e); return 1; } } while (0)
static uint32_t rng=UINT32_C(0x5e7a91c3);
static uint32_t rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
enum {W=137,H=67,N=W*H};
static uint8_t expected[N],visited[N];
static bool tile(void *ctx,uint32_t x,uint32_t y,uint64_t bits)
{
    (void)ctx;
    while(bits){unsigned k=charade_damage_ctz(bits);bits&=bits-1u;uint32_t xx=x+k%8u,yy=y+k/8u;
        if(xx>=W || yy>=H || visited[yy*W+xx]) return false;
        visited[yy*W+xx]=1;
    }
    return true;
}
static int damage_test(void)
{
    charade_damage d;uint64_t mem[256];size_t need;
    CHECK(charade_damage_words(W,H,&need) && need+2<=256);
    mem[0]=mem[need+1]=UINT64_MAX;
    CHECK(!charade_damage_init(&d,W,H,mem+1,need-1));
    CHECK(charade_damage_init(&d,W,H,mem+1,need));
    CHECK(d.levels>=3 && charade_damage_empty(&d));
    for(unsigned it=0;it<1000;++it){
        charade_damage_clear(&d);memset(expected,0,sizeof expected);memset(visited,0,sizeof visited);
        unsigned n=rnd()%35u;
        for(unsigned i=0;i<n;++i){uint32_t x=rnd()%W,y=rnd()%H,w=rnd()%(W-x+1u),h=rnd()%(H-y+1u);
            if(i%3u==0){w=h=1;CHECK(charade_damage_point(&d,x,y));CHECK(charade_damage_point(&d,x,y));}
            else CHECK(charade_damage_mark(&d,x,y,w,h));
            for(uint32_t yy=y;yy<y+h;++yy)for(uint32_t xx=x;xx<x+w;++xx)expected[yy*W+xx]=1;
        }
        CHECK(!charade_damage_mark(&d,W,0,1,1));
        CHECK(charade_damage_visit(&d,tile,NULL));CHECK(!memcmp(visited,expected,sizeof expected));
        uint32_t next=charade_damage_next_row(&d,0);
        for(uint32_t y=0;y<H;++y){bool dirty=false;for(uint32_t x=0;x<W;++x){CHECK(charade_damage_test(&d,x,y)==(expected[y*W+x]!=0));dirty|=expected[y*W+x]!=0;}
            CHECK(dirty==(next==y));if(dirty)next=charade_damage_next_row(&d,y+1u);
        }
        CHECK(next==H && mem[0]==UINT64_MAX && mem[need+1]==UINT64_MAX);
    }
    charade_damage_clear(&d); CHECK(charade_damage_mark_wide(&d,7,0,2,1));
    CHECK(charade_damage_test(&d,6,0)&&charade_damage_test(&d,9,0)&&!charade_damage_test(&d,10,0));
    CHECK(charade_damage_init(&d,0,UINT32_MAX,NULL,0)&&charade_damage_empty(&d));
    CHECK(charade_damage_next_row(&d,0)==UINT32_MAX);
    uint64_t seen=0;
    for(unsigned i=0;i<64;++i){unsigned a=charade_damage_moore(i),b=charade_damage_moore((i+1u)%64u);
        CHECK(a<64 && !(seen&(UINT64_C(1)<<a)));seen|=UINT64_C(1)<<a;
        CHECK(abs((int)(a%8u)-(int)(b%8u))+abs((int)(a/8u)-(int)(b/8u))==1);
    }
    CHECK(seen==UINT64_MAX && charade_damage_moore(64)==UINT8_MAX);
    for(unsigned i=0;i<64;++i) CHECK(charade_damage_moore_bits(UINT64_C(1)<<charade_damage_moore(i))==(UINT64_C(1)<<i));
    return 0;
}
static bool equal(const charade_cell *a,const charade_cell *b)
{ return a->len==b->len && a->width==b->width && a->continuation==b->continuation && charade_style_equal(a->style,b->style) && !memcmp(a->text,b->text,a->len); }
static charade_cell f[N],b[N],rf[N],rb[N];
static char out[256*1024],rout[256*1024];
typedef struct capture{size_t len;unsigned calls;bool fail;char bytes[256*1024];}capture;
static capture a,z;
static charade_status sink(void *ctx,const char *data,size_t len){capture *c=ctx;++c->calls;if(c->fail)return CHARADE_ERR_IO;if(len>sizeof c->bytes)return CHARADE_ERR_CAPACITY;memcpy(c->bytes,data,len);c->len=len;return CHARADE_OK;}
static int retained_test(void)
{
    charade_screen s,r;charade_damage d;uint64_t words[256];charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;
    CHECK(charade_damage_init(&d,W,H,words,256));
    CHECK(charade_screen_init(&s,f,b,W,H,0,out,sizeof out,caps,sink,&a)==CHARADE_OK);
    CHECK(charade_screen_init(&r,rf,rb,W,H,0,rout,sizeof rout,caps,sink,&z)==CHARADE_OK);
    CHECK(charade_screen_present_damage(&s,&d)==CHARADE_ERR_STATE);
    CHECK(charade_screen_set_retained(&s,true)==CHARADE_OK && charade_screen_set_retained(&r,true)==CHARADE_OK);
    for(unsigned it=0;it<2000;++it){
        unsigned n=rnd()%8u;for(unsigned i=0;i<n;++i){uint32_t x=rnd()%(W-1),y=rnd()%H;
            const char *t=(rnd()%3u)?"X":"界";size_t len=strlen(t);charade_style style=charade_style_fg(charade_style_new(),charade_color_ansi((uint8_t)(rnd()%16u)));
            CHECK(charade_canvas_put(&s.back,x,y,t,len,style)==CHARADE_OK && charade_canvas_put(&r.back,x,y,t,len,style)==CHARADE_OK);
            CHECK(charade_damage_mark_wide(&d,x,y,len==1?1u:2u,1));
        }
        if(it%7u==0){uint32_t x=rnd()%W,y=rnd()%H;CHECK(charade_screen_set_cursor(&s,x,y,true,CHARADE_CURSOR_BAR)==CHARADE_OK && charade_screen_set_cursor(&r,x,y,true,CHARADE_CURSOR_BAR)==CHARADE_OK);}
        if(it%127u==0){CHECK(charade_screen_invalidate(&s)==CHARADE_OK && charade_screen_invalidate(&r)==CHARADE_OK);}
        a.len=z.len=0;a.calls=z.calls=0;
        CHECK(charade_screen_present_damage(&s,&d)==CHARADE_OK && charade_screen_present(&r)==CHARADE_OK);
        CHECK(charade_damage_empty(&d) && s.back.cells==b && s.front.cells==f);
        CHECK(a.calls==z.calls && a.len==z.len && !memcmp(a.bytes,z.bytes,a.len));
        for(size_t k=0;k<N;++k)CHECK(equal(f+k,b+k)&&equal(f+k,rf+k));
    }
    CHECK(charade_canvas_put(&s.back,0,0,"Y",1,charade_style_new())==CHARADE_OK);CHECK(charade_damage_point(&d,0,0));
    a.fail=true;CHECK(charade_screen_present_damage(&s,&d)==CHARADE_ERR_IO && !charade_damage_empty(&d) && s.stream_uncertain);
    CHECK(charade_screen_present_damage(&s,&d)==CHARADE_ERR_STATE);
    a.fail=false;CHECK(charade_screen_recover(&s)==CHARADE_OK && charade_screen_present_damage(&s,&d)==CHARADE_OK && charade_damage_empty(&d));
    b[0].text[0]='\033';CHECK(charade_damage_point(&d,0,0));CHECK(charade_screen_present_damage(&s,&d)==CHARADE_ERR_INVALID_ARGUMENT && !charade_damage_empty(&d));
    return 0;
}
static int compact_test(void)
{
    charade_compact p;charade_style styles[32];charade_glyph_entry glyphs[16];uint32_t ss[64],gs[32];
    charade_cell cells[16],decoded;charade_canvas cv;charade_cell8 v,again;charade_cell16 v16;uint32_t packed;
    CHECK(charade_compact_init(&p,styles,32,ss,64,glyphs,16,gs,32)==CHARADE_OK);
    CHECK(charade_canvas_init(&cv,cells,16,1,0)==CHARADE_OK);
    CHECK(charade_canvas_clear_transparent(&cv)==CHARADE_OK);
    const char *text[]={"A","界","e\xcc\x81","\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb"," "};
    for(unsigned i=0;i<10000;++i){unsigned t=rnd()%5u;uint32_t x=rnd()%14u;charade_style s=charade_style_fg(charade_style_new(),charade_color_ansi((uint8_t)(rnd()%16u)));
#if CHARADE_CELL_TEXT_CAP < 11u
        if(t==3u)t=2u;
#endif
        CHECK(charade_canvas_put(&cv,x,0,text[t],strlen(text[t]),s)==CHARADE_OK);
        for(unsigned j=0;j<16;++j){CHECK(charade_compact_encode(&p,cells+j,&v)==CHARADE_OK);CHECK(charade_compact_encode(&p,cells+j,&again)==CHARADE_OK && !memcmp(&v,&again,8));
            CHECK(charade_compact_decode(&p,v,&decoded)==CHARADE_OK && equal(cells+j,&decoded));
            CHECK(charade_cell4_pack(v,&packed)==CHARADE_OK);again=charade_cell4_unpack(packed);CHECK(!memcmp(&v,&again,8));
            CHECK(charade_compact_encode16(&p,cells+j,&v16)==CHARADE_OK && charade_compact_decode16(&p,v16,&decoded)==CHARADE_OK && equal(cells+j,&decoded));}
    }
    CHECK(p.styles_used==16 && p.glyphs_used>=1 && p.glyphs_used<=2);
    CHECK(charade_cell4_pack((charade_cell8){0x100000,0,1,0},&packed)==CHARADE_ERR_CAPACITY);
    CHECK(charade_compact_decode(&p,(charade_cell8){0xd800,0,1,0},&decoded)==CHARADE_ERR_INVALID_ARGUMENT);
    CHECK(charade_compact_decode(&p,(charade_cell8){CHARADE_GLYPH_POOL|99u,0,1,0},&decoded)==CHARADE_ERR_BOUNDS);
    CHECK(charade_compact_init(&p,styles,1,ss,2,glyphs,1,gs,2)==CHARADE_OK);
    CHECK(charade_canvas_put(&cv,0,0,"A",1,charade_style_new())==CHARADE_OK && charade_compact_encode(&p,cells,&v)==CHARADE_OK);
    CHECK(charade_canvas_put(&cv,0,0,"e\xcc\x81",3,charade_style_fg(charade_style_new(),charade_color_ansi(1)))==CHARADE_OK);
    again=v;CHECK(charade_compact_encode(&p,cells,&v)==CHARADE_ERR_CAPACITY && !memcmp(&v,&again,8) && p.glyphs_used==0);
    return 0;
}
static int compact_canvas_test(void)
{
    enum {CW=31,CH=5,CS=35};
    charade_style styles[32];charade_glyph_entry glyphs[8];uint32_t ss[64],gs[16];charade_compact p;
    charade_cell8 tokens[CS*CH],t;charade_cell inline_cells[CS*CH],expanded[CS*CH],one[2];charade_canvas ref,dst,scratch;charade_compact_canvas cv;
    CHECK(charade_compact_init(&p,styles,32,ss,64,glyphs,8,gs,16)==CHARADE_OK);
    CHECK(charade_compact_canvas_init(&cv,&p,tokens,CS*CH,CW,CH,CS)==CHARADE_OK);
    CHECK(charade_canvas_init(&ref,inline_cells,CW,CH,CS)==CHARADE_OK && charade_canvas_init(&dst,expanded,CW,CH,CS)==CHARADE_OK && charade_canvas_init(&scratch,one,2,1,0)==CHARADE_OK);
    CHECK(charade_canvas_clear(&ref,charade_style_new())==CHARADE_OK && charade_compact_encode(&p,inline_cells,&t)==CHARADE_OK && charade_compact_canvas_clear(&cv,t)==CHARADE_OK);
    for(unsigned i=0;i<10000;++i){uint32_t x=rnd()%CW,y=rnd()%CH;const char *txt=rnd()%3u==0?"界":rnd()%2u?"A":"e\xcc\x81";charade_style st=charade_style_fg(charade_style_new(),charade_color_ansi((uint8_t)(rnd()%16u)));
        CHECK(charade_canvas_clear(&scratch,st)==CHARADE_OK && charade_canvas_put(&scratch,0,0,txt,strlen(txt),st)==CHARADE_OK);
        CHECK(charade_canvas_put(&ref,x,y,txt,strlen(txt),st)==CHARADE_OK && charade_compact_canvas_put(&cv,x,y,one)==CHARADE_OK);
        if(i%23u==0){CHECK(charade_compact_canvas_expand(&cv,&dst)==CHARADE_OK);for(uint32_t yy=0;yy<CH;++yy)for(uint32_t xx=0;xx<CW;++xx)CHECK(equal(inline_cells+yy*CS+xx,expanded+yy*CS+xx));}
    }
    return 0;
}
int main(void){if(damage_test()||retained_test()||compact_test()||compact_canvas_test())return 1;puts("P2: 1000 exact damage maps; 2000 matched retained frames; 160000 compact cell round trips");return 0;}
