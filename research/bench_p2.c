/* Matched retained-frame and cell-codec benchmarks. POSIX monotonic clock.
 * cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude \
 *    research/bench_p2.c -o bench_p2 && ./bench_p2
 */
#define _POSIX_C_SOURCE 200809L
#define CHARADE_IMPLEMENTATION
#include "charade_compact.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define W 240u
#define H 80u
#define N (W*H)
#define REPS 9u
#define OK(e) do {if(!(e)){fprintf(stderr,"error %s:%d: %s\n",__FILE__,__LINE__,#e);exit(1);}}while(0)
static charade_cell f[N],b[N],restored[N];
static charade_cell8 compact[N],compact2[N];
static charade_cell16 wide[N],wide2[N];
static uint32_t glyph_plane[2][N];static uint16_t style_plane[2][N];static uint8_t width_plane[2][N],flag_plane[2][N];
static uint32_t packed[N],packed2[N];
static charade_style styles[256];static charade_glyph_entry glyphs[16];static uint32_t ss[512],gs[32];
static char out[2*1024*1024];static uint64_t words[512];
static uint64_t bytes,checksum,opsum;
static charade_screen screen;static charade_damage damage;static charade_compact pool;
static uint32_t rng;
static uint32_t rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static uint64_t ns(void){struct timespec t;OK(clock_gettime(CLOCK_MONOTONIC,&t)==0);return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;}
static int cmp(const void *a,const void *b){uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b;return (x>y)-(x<y);}
static charade_status sink(void *ctx,const char *p,size_t n){(void)ctx;bytes+=n;/* cheap sampling checksum, not a correctness oracle */checksum+=n+(unsigned char)p[0]+(unsigned char)p[n-1u];return CHARADE_OK;}
static void reset_screen(void){charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;OK(charade_screen_init(&screen,f,b,W,H,0,out,sizeof out,caps,sink,NULL)==CHARADE_OK);OK(charade_screen_set_retained(&screen,true)==CHARADE_OK);OK(charade_damage_init(&damage,W,H,words,512));OK(charade_screen_present(&screen)==CHARADE_OK);rng=UINT32_C(0x1337abc);bytes=checksum=0;}
static void frame(unsigned kind,bool sparse,unsigned i){charade_style s=charade_style_new();
    if(kind==1 || kind==2 || kind==3){unsigned n=kind==1?1u:kind==2?8u:64u;for(unsigned j=0;j<n;++j){uint32_t x=rnd()%W,y=rnd()%H;OK(charade_canvas_put(&screen.back,x,y,(i&1u)?"X":"Y",1,s)==CHARADE_OK);if(sparse)OK(charade_damage_point(&damage,x,y));}}
    if(kind==4 || kind==5){uint32_t w=kind==4?40u:W,h=kind==4?10u:H;uint32_t x=kind==4?rnd()%(W-w+1u):0,y=kind==4?rnd()%(H-h+1u):0;OK(charade_canvas_fill(&screen.back,(charade_rect){x,y,w,h},(i&1u)?"A":"B",1,s)==CHARADE_OK);if(sparse)OK(charade_damage_mark(&damage,x,y,w,h));}
    OK((sparse?charade_screen_present_damage(&screen,&damage):charade_screen_present(&screen))==CHARADE_OK);
}
static void bench_frames(void){const char *names[]={"noop","one-point","eight-points","64-points","40x10-box","full-screen"};
    for(unsigned kind=0;kind<6;++kind){uint64_t totals[2]={0},sums[2]={0};for(unsigned mode=0;mode<2;++mode){uint64_t t[REPS];unsigned n=kind==5?100u:kind==0?4000u:500u;reset_screen();for(unsigned j=0;j<20;++j)frame(kind,mode!=0,j);
        for(unsigned r=0;r<REPS;++r){reset_screen();uint64_t a=ns();for(unsigned i=0;i<n;++i)frame(kind,mode!=0,i);t[r]=ns()-a;totals[mode]=bytes;sums[mode]=checksum;}
        OK(memcmp(f,b,sizeof f)==0);qsort(t,REPS,sizeof *t,cmp);printf("frame,%s,%s,%u,%.2f,%.2f,%.2f,%" PRIu64 "\n",names[kind],mode?"damage":"full",n,(double)t[REPS/2]/n,(double)t[REPS-1]/n,(double)bytes/n,checksum);
    }OK(totals[0]==totals[1]&&sums[0]==sums[1]);}}
static int (*volatile cmp_bytes)(const void *,const void *,size_t)=memcmp;
static void setup_cells(void){charade_canvas cv;OK(charade_canvas_init(&cv,b,W,H,0)==CHARADE_OK);OK(charade_canvas_clear(&cv,charade_style_new())==CHARADE_OK);
    const char *txt[]={"A","界","e\xcc\x81","\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb"," "};rng=UINT32_C(0x12345abc);
    for(uint32_t y=0;y<H;++y)for(uint32_t x=0;x<W-1;){unsigned k=rnd()%5;charade_style s=charade_style_fg(charade_style_new(),charade_color_ansi((uint8_t)(rnd()%16)));OK(charade_canvas_put(&cv,x,y,txt[k],strlen(txt[k]),s)==CHARADE_OK);x+=(k==1||k==3)?2u:1u;}
    OK(charade_compact_init(&pool,styles,256,ss,512,glyphs,16,gs,32)==CHARADE_OK);for(size_t i=0;i<N;++i){OK(charade_compact_encode(&pool,b+i,compact+i)==CHARADE_OK);OK(charade_cell4_pack(compact[i],packed+i)==CHARADE_OK);OK(charade_compact_decode(&pool,compact[i],restored+i)==CHARADE_OK);}
    for(size_t i=0;i<N;++i)OK(b[i].len==restored[i].len && b[i].width==restored[i].width && b[i].continuation==restored[i].continuation && charade_style_equal(b[i].style,restored[i].style) && !memcmp(b[i].text,restored[i].text,b[i].len));
    for(size_t i=0;i<N;++i){OK(charade_compact_encode16(&pool,b+i,wide+i)==CHARADE_OK);OK(charade_compact_decode16(&pool,wide[i],restored+i)==CHARADE_OK);OK(b[i].len==restored[i].len && !memcmp(b[i].text,restored[i].text,b[i].len) && charade_style_equal(b[i].style,restored[i].style));
        for(unsigned j=0;j<2;++j){glyph_plane[j][i]=compact[i].glyph;style_plane[j][i]=compact[i].style;width_plane[j][i]=compact[i].width;flag_plane[j][i]=compact[i].flags;}}
    memcpy(f,b,sizeof f);memcpy(compact2,compact,sizeof compact);memcpy(packed2,packed,sizeof packed);memcpy(wide2,wide,sizeof wide);
}
static void bench_cells(void){const char *names[]={"inline-equal","cell8-equal","cell4-equal","encode8","decode8","pack4","unpack4","cell16-equal","soa8-equal","encode16","decode16"};setup_cells();
    for(unsigned op=0;op<11;++op){uint64_t t[REPS];unsigned n=(op<3||op==7||op==8)?3000u:100u;opsum=0;
        for(unsigned r=0;r<REPS;++r){uint64_t a=ns();for(unsigned j=0;j<n;++j){switch(op){case 0:opsum+=(unsigned)cmp_bytes(f,b,sizeof f);break;case 1:opsum+=(unsigned)cmp_bytes(compact,compact2,sizeof compact);break;case 2:opsum+=(unsigned)cmp_bytes(packed,packed2,sizeof packed);break;case 3:for(size_t i=0;i<N;++i)OK(charade_compact_encode(&pool,b+i,compact2+i)==CHARADE_OK);opsum+=compact2[j%N].glyph;break;case 4:for(size_t i=0;i<N;++i)OK(charade_compact_decode(&pool,compact[i],restored+i)==CHARADE_OK);opsum+=restored[j%N].len;break;case 5:for(size_t i=0;i<N;++i)OK(charade_cell4_pack(compact[i],packed2+i)==CHARADE_OK);opsum+=packed2[j%N];break;case 6:for(size_t i=0;i<N;++i)compact2[i]=charade_cell4_unpack(packed[i]);opsum+=compact2[j%N].glyph;break;
        case 7:opsum+=(unsigned)cmp_bytes(wide,wide2,sizeof wide);break;
        case 8:opsum+=(unsigned)cmp_bytes(glyph_plane[0],glyph_plane[1],sizeof glyph_plane[0]);opsum+=(unsigned)cmp_bytes(style_plane[0],style_plane[1],sizeof style_plane[0]);opsum+=(unsigned)cmp_bytes(width_plane[0],width_plane[1],sizeof width_plane[0]);opsum+=(unsigned)cmp_bytes(flag_plane[0],flag_plane[1],sizeof flag_plane[0]);break;
        case 9:for(size_t i=0;i<N;++i)OK(charade_compact_encode16(&pool,b+i,wide2+i)==CHARADE_OK);opsum+=wide2[j%N].len;break;
        case 10:for(size_t i=0;i<N;++i)OK(charade_compact_decode16(&pool,wide[i],restored+i)==CHARADE_OK);opsum+=restored[j%N].len;break;default:exit(1);}}t[r]=ns()-a;}
        qsort(t,REPS,sizeof *t,cmp);printf("cell,%s,matched,%u,%.2f,%.2f,0,%" PRIu64 "\n",names[op],n,(double)t[REPS/2]/n,(double)t[REPS-1]/n,opsum);
    }
    OK(!memcmp(compact,compact2,sizeof compact)&&!memcmp(packed,packed2,sizeof packed)&&!memcmp(wide,wide2,sizeof wide));
    printf("# pool: styles=%zu/%zu glyphs=%zu/%zu, allocated=%zu bytes; sizeof inline=%zu, cell8=%zu, cell4=%zu\n",pool.styles_used,pool.style_cap,pool.glyphs_used,pool.glyph_cap,sizeof styles+sizeof glyphs+sizeof ss+sizeof gs,sizeof(charade_cell),sizeof(charade_cell8),sizeof(uint32_t));
}
int main(void){puts("group,workload,mode,iterations,median_ns,p95_batch_ns,bytes_per_op,checksum");bench_frames();bench_cells();return 0;}
