/* Matched mixed-glyph/high-style-entropy retained frame workloads.
 * Native compact cached token and checked cell encoding paths vs inline. */
#define _POSIX_C_SOURCE 200809L
#define CHARADE_IMPLEMENTATION
#include "charade_compact_screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <inttypes.h>
#define W 240u
#define H 80u
#define N (W*H)
#define K 1024u
#define REPS 9u
#define OK(e) do{if(!(e)){fprintf(stderr,"%d: %s\n",__LINE__,#e);exit(1);}}while(0)
static charade_cell f[N],b[N],samples[K];static charade_cell8 cf[N],cb[N],tokens[K];
static charade_style styles[K+1];static charade_glyph_entry glyphs[8];static uint32_t ss[2*(K+1)],gs[16];static charade_compact p;
static charade_screen s;static charade_compact_screen c;static charade_damage d;static uint64_t words[512];static char out[2*1024*1024];
static uint32_t rng;static uint64_t bytes,hash;
static uint32_t rnd(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static uint64_t ns(void){struct timespec t;OK(clock_gettime(CLOCK_MONOTONIC,&t)==0);return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;}
static int cmp(const void *a,const void *b0){uint64_t x=*(const uint64_t*)a,y=*(const uint64_t*)b0;return(x>y)-(x<y);}
static charade_status sink(void *ctx,const char *v,size_t n){(void)ctx;bytes+=n;hash+=n+(unsigned char)v[0]+(unsigned char)v[n-1u];return CHARADE_OK;}
static void setup_samples(void){charade_canvas cv;charade_cell scratch[2];OK(charade_canvas_init(&cv,scratch,2,1,0)==CHARADE_OK);const char *t[]={"X","界","e\xcc\x81","\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb"};for(unsigned i=0;i<K;++i){charade_style st=charade_style_fg(charade_style_new(),charade_color_rgb((uint8_t)i,(uint8_t)(i>>8u),77));OK(charade_canvas_clear(&cv,st)==CHARADE_OK&&charade_canvas_put(&cv,0,0,t[i%4],strlen(t[i%4]),st)==CHARADE_OK);samples[i]=scratch[0];}}
static void reset(unsigned mode){charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;OK(charade_damage_init(&d,W,H,words,512));if(mode){OK(charade_compact_init(&p,styles,K+1,ss,2*(K+1),glyphs,8,gs,16)==CHARADE_OK);OK(charade_compact_screen_init(&c,&p,cf,N,cb,N,W,H,0,&d,out,sizeof out,caps,sink,NULL)==CHARADE_OK);if(mode==1)for(unsigned i=0;i<K;++i)OK(charade_compact_encode(&p,samples+i,tokens+i)==CHARADE_OK);OK(charade_compact_screen_present(&c)==CHARADE_OK);}else{OK(charade_screen_init(&s,f,b,W,H,0,out,sizeof out,caps,sink,NULL)==CHARADE_OK&&charade_screen_set_retained(&s,true)==CHARADE_OK&&charade_canvas_bind_damage(&s.back,&d)==CHARADE_OK&&charade_screen_present(&s)==CHARADE_OK);}rng=0x1234579;bytes=hash=0;}
static void frame(unsigned mode,unsigned n){for(unsigned j=0;j<n;++j){uint32_t x=rnd()%(W-1u),y=rnd()%H,k=rnd()%K;const charade_cell *q=samples+k;if(mode==0)OK(charade_canvas_put(&s.back,x,y,q->text,q->len,q->style)==CHARADE_OK);else if(mode==1)OK(charade_compact_canvas_put_token(&c.back,x,y,tokens[k])==CHARADE_OK);else OK(charade_compact_canvas_put(&c.back,x,y,q)==CHARADE_OK);}OK((mode?charade_compact_screen_present(&c):charade_screen_present_tracked(&s))==CHARADE_OK);}
int main(void){setup_samples();puts("marks,mode,iterations,median_ns,max_batch_ns,bytes_per_op,checksum");for(unsigned z=0;z<2;++z){unsigned marks=z?512u:64u,n=z?60u:200u;uint64_t times[3][REPS],bs[3],hs[3];for(unsigned r=0;r<REPS;++r)for(unsigned step=0;step<3;++step){unsigned m=(r+step)%3;reset(m);for(unsigned i=0;i<20;++i)frame(m,marks);bytes=hash=0;rng=0x13579abc;uint64_t t=ns();for(unsigned i=0;i<n;++i)frame(m,marks);times[m][r]=ns()-t;bs[m]=bytes;hs[m]=hash;}for(unsigned m=0;m<3;++m){OK(bs[m]==bs[0]&&hs[m]==hs[0]);qsort(times[m],REPS,sizeof(uint64_t),cmp);printf("%u,%s,%u,%.2f,%.2f,%.2f,%" PRIu64 "\n",marks,m==0?"inline":m==1?"compact-cached":"compact-intern",n,(double)times[m][REPS/2]/n,(double)times[m][REPS-1]/n,(double)bs[m]/n,hs[m]);}}return 0;}
