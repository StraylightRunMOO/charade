#define _POSIX_C_SOURCE 200809L
#define CHARADE_IMPLEMENTATION
#include "charade_fx.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define W 80u
#define H 24u
#define N (W*H)
#define CW 8u
#define CH 16u
#define PW (W*CW)
#define PH (H*CH)
#define PN (PW*PH)
#define REPS 9u
#define BATCH 12u
static charade_cell8 grid[N],old[N];static charade_x_style styles[3];static charade_x_paint paints[1];
static charade_fx_pixel a[PN],b[PN];static uint64_t scratch[8192];
static charade_x_receiver rx;static charade_fx_config cfg;
static charade_fx_rect full={0,0,PW,PH};static charade_fx_surface sa={a,PW,PH,PW,PN},sb={b,PW,PH,PW,PN};
static charade_status glyph(void *ctx,charade_str g,uint8_t cols,uint16_t attrs,charade_fx_mask *out){(void)ctx;(void)g;(void)cols;(void)attrs;static const uint8_t mask[]={0,220,220,0,220,0,0,220,220,255,255,220,220,0,0,220};*out=(charade_fx_mask){mask,4,4,4,16};return CHARADE_OK;}
static void ck(charade_status s){if(s!=CHARADE_OK){fprintf(stderr,"status %d\n",s);exit(1);}}
static double ns(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))exit(1);return (double)t.tv_sec*1e9+(double)t.tv_nsec;}
static int cmp(const void *a0,const void *b0){double x=*(const double*)a0,y=*(const double*)b0;return (x>y)-(x<y);}
static void setup(unsigned kind){
    styles[0]=charade_x_style_plain(charade_style_new());styles[1]=styles[0];styles[1].fg_paint=0;styles[1].glow=12;styles[1].glow_rgba[2]=255;styles[1].glow_rgba[3]=180;styles[1].rotation=33000;styles[1].scale=1300;
    styles[2]=styles[1];styles[2].animation=2;styles[2].period_ms=1600;
    paints[0]=(charade_x_paint){.kind=1,.scope=2,.count=2,.stops={{0,{20,220,255,255}},{65535,{255,80,160,255}}}};
    memset(&rx,0,sizeof rx);rx.front=grid;rx.width=W;rx.height=H;rx.styles=3;rx.paints=1;rx.epoch=1;rx.seq=1;rx.bank[0]=(charade_x_bank){styles,NULL,paints,3,0,1};
    cfg=(charade_fx_config){CW,CH,{210,220,235},{16,24,38},glyph,NULL,scratch,8192};
    for(unsigned i=0;i<N;++i)grid[i]=(charade_cell8){kind==2u?'X':i%3u?'X':' ',0,1,0};
    if(kind==1u)for(unsigned x=10;x<26;++x)grid[10u*W+x]=(charade_cell8){'X',2,1,0};
    if(kind==2u)for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x)grid[y*W+x].style=2;
}
static double frame(unsigned kind,bool dirty,unsigned i,charade_fx_time prev){
    charade_fx_time now={i*17u,false};if(!kind)grid[10u*W+10u].glyph=i%2u?'X':' ';
    charade_fx_rect rect=full;double start=ns();if(dirty)ck(charade_fx_damage(&rx,&cfg,old,N,1,W,H,prev,now,false,&rect));
    ck(charade_fx_render(&rx,&cfg,sa,rect,now));if(dirty)memcpy(old,grid,sizeof old);return ns()-start;}
int main(void){const char *names[]={"plain_single_cell","16_animated_glyphs","all_animated_glyphs"};puts("workload,mode,median_ns,checksum");
    for(unsigned k=0;k<3u;++k)for(unsigned mode=0;mode<2u;++mode){double samples[REPS];uint64_t hash=0;unsigned batch=k==2u?4u:BATCH;
        for(unsigned rep=0;rep<REPS;++rep){setup(k);memcpy(old,grid,sizeof old);ck(charade_fx_render(&rx,&cfg,sa,full,(charade_fx_time){0,false}));double total=0;
            for(unsigned i=1;i<=batch;++i)total+=frame(k,mode!=0u,i,(charade_fx_time){(i-1u)*17u,false});
            samples[rep]=total/batch;ck(charade_fx_render(&rx,&cfg,sb,full,(charade_fx_time){batch*17u,false}));if(memcmp(a,b,sizeof a)){fprintf(stderr,"raster mismatch\n");return 1;}
            for(size_t i=0;i<PN;++i){uint8_t c[4];charade_fx_export(a[i],c);hash=hash*UINT64_C(1099511628211)+(uint64_t)c[0]+((uint64_t)c[1]<<8u)+((uint64_t)c[2]<<16u);}}
        qsort(samples,REPS,sizeof *samples,cmp);printf("%s,%s,%.2f,%llu\n",names[k],mode?"damage":"full",samples[REPS/2u],(unsigned long long)hash);fflush(stdout);
    }return 0;}
