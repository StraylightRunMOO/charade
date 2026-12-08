/* Matched P2.1 retained renderer workloads. BASELINE builds against P2. */
#define _POSIX_C_SOURCE 200809L
#define CHARADE_IMPLEMENTATION
#ifdef BASELINE
#include "charade_compact.h"
#else
#include "charade_compact_screen.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <inttypes.h>
#define W 240u
#define H 80u
#define N (W*H)
#define REPS 9
#define OK(e) do{if(!(e)){fprintf(stderr,"%d: %s\n",__LINE__,#e);exit(1);}}while(0)
static charade_cell f[N],b[N];static char out[2*1024*1024];static uint64_t words[512];static charade_damage d;static charade_screen s;
#ifndef BASELINE
static charade_cell8 cf[N],cb[N],tokens[2];static charade_compact_screen c;
static charade_style styles[32];static charade_glyph_entry glyphs[4];static uint32_t ss[64],gs[8];static charade_compact p;
#endif
static uint32_t rng;static uint64_t bytes,hash;
static uint32_t rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static uint64_t ns(void){struct timespec t;OK(clock_gettime(CLOCK_MONOTONIC,&t)==0);return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;}
static int cmp(const void *a,const void *b0){uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b0;return (x>y)-(x<y);}
/* Cheap per-write checksum, exact output verified in separate test suite. */
static charade_status sink(void *ctx,const char *buf,size_t n){(void)ctx;bytes+=n;hash+=n+(unsigned char)buf[0]+(unsigned char)buf[n-1];return CHARADE_OK;}
static void reset(unsigned mode){charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;OK(charade_damage_init(&d,W,H,words,512));
#ifndef BASELINE
 if(mode==2){OK(charade_compact_init(&p,styles,32,ss,64,glyphs,4,gs,8)==CHARADE_OK);OK(charade_compact_screen_init(&c,&p,cf,N,cb,N,W,H,0,&d,out,sizeof out,caps,sink,NULL)==CHARADE_OK);for(unsigned i=0;i<2;++i){charade_cell one={0};one.style=charade_style_new();one.text[0]=i?'X':'Y';one.len=one.width=1;OK(charade_compact_encode(&p,&one,tokens+i)==CHARADE_OK);}OK(charade_compact_screen_present(&c)==CHARADE_OK);}
 else
#endif
 {OK(charade_screen_init(&s,f,b,W,H,0,out,sizeof out,caps,sink,NULL)==CHARADE_OK);OK(charade_screen_set_retained(&s,true)==CHARADE_OK);
#ifndef BASELINE
 if(mode==1)OK(charade_canvas_bind_damage(&s.back,&d)==CHARADE_OK);
#else
 (void)mode;
#endif
 OK(charade_screen_present(&s)==CHARADE_OK);}
 rng=0x1377abc;bytes=hash=0;}
static void point(unsigned mode,uint32_t x,uint32_t y,unsigned v){
#ifndef BASELINE
 if(mode==2){OK(charade_compact_canvas_put_token(&c.back,x,y,tokens[v])==CHARADE_OK);return;}
#endif
 OK(charade_canvas_put(&s.back,x,y,v?"X":"Y",1,charade_style_new())==CHARADE_OK);
#ifdef BASELINE
 if(mode)OK(charade_damage_mark_wide(&d,x,y,1,1));
#else
 (void)mode;
#endif
}
static void rect(unsigned mode,uint32_t x,uint32_t y,uint32_t w,uint32_t h,unsigned v){
#ifndef BASELINE
 if(mode==2){OK(charade_compact_canvas_fill(&c.back,(charade_rect){x,y,w,h},tokens[v])==CHARADE_OK);return;}
#endif
 OK(charade_canvas_fill(&s.back,(charade_rect){x,y,w,h},v?"X":"Y",1,charade_style_new())==CHARADE_OK);
#ifdef BASELINE
 if(mode)OK(charade_damage_mark_wide(&d,x,y,w,h));
#else
 (void)mode;
#endif
}
static void frame(unsigned mode,unsigned kind,unsigned i){unsigned counts[]={0,1,8,64,512,2048};if(kind<6){for(unsigned j=0;j<counts[kind];++j){uint32_t x=rnd()%W,y=rnd()%H;point(mode,x,y,i&1u);}}
 else {uint32_t w=kind==6?40:W,h=kind==6?10:H;uint32_t x=rnd()%(W-w+1),y=rnd()%(H-h+1);rect(mode,x,y,w,h,i&1u);}
#ifndef BASELINE
 if(mode==2){OK(charade_compact_screen_present(&c)==CHARADE_OK);return;}
#endif
 OK((mode?charade_screen_present_damage(&s,&d):charade_screen_present(&s))==CHARADE_OK);}
int main(void){const char *names[]={"noop","one-point","eight-points","64-points","512-points","2048-points","40x10-box","full-screen"};puts("workload,mode,iterations,median_ns,max_batch_ns,bytes_per_op,checksum");
#ifdef BASELINE
 unsigned modes=2;
#else
 unsigned modes=3;
#endif
 for(unsigned k=0;k<8;++k){unsigned n=k==0?2000:k>=4?80:500;uint64_t bs[3]={0},hs[3]={0};uint64_t times[3][REPS];for(unsigned r=0;r<REPS;++r){for(unsigned step=0;step<modes;++step){unsigned mode=(step+r)%modes;reset(mode);for(unsigned i=0;i<10;++i)frame(mode,k,i);reset(mode);uint64_t t=ns();for(unsigned i=0;i<n;++i)frame(mode,k,i);times[mode][r]=ns()-t;bs[mode]=bytes;hs[mode]=hash;}}
 for(unsigned mode=0;mode<modes;++mode){OK(bs[mode]==bs[0]&&hs[mode]==hs[0]);qsort(times[mode],REPS,sizeof(uint64_t),cmp);printf("%s,%s,%u,%.2f,%.2f,%.2f,%" PRIu64 "\n",names[k],mode==0?"full":mode==1?"damage":"compact",n,(double)times[mode][REPS/2]/n,(double)times[mode][REPS-1]/n,(double)bs[mode]/n,hs[mode]);}}
 return 0;}
