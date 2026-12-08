#define _POSIX_C_SOURCE 200809L
#define CHARADE_IMPLEMENTATION
#include "charade_x_screen.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define W 240u
#define H 80u
#define N (W*H)
#define BATCH 128u
#define REPS 9u
static charade_cell8 front[N],back[N],rf[N],rs[N];
static charade_style styles[64];static charade_glyph_entry glyphs[32],rg[2][32];
static charade_x_style rstyles[2][64];static charade_x_paint rp[2][4];static uint32_t ss[128],gs[64];static uint64_t dw[512],rdw[512];static char output[524288];
static charade_compact pool;static charade_damage damage;static charade_compact_screen screen;
static charade_x_receiver receiver;static charade_x_parser parser;static charade_x_sender sender;
static charade_x_limits limits={CHARADE_X_FEATURES,N,262144,64,32,4,4096,W,H,CHARADE_CELL_TEXT_CAP};
static charade_x_bank banks[2]={{rstyles[0],rg[0],rp[0],64,32,4},{rstyles[1],rg[1],rp[1],64,32,4}};
static size_t bytes;static bool receive;static uint32_t rng;
static uint32_t rnd(void){rng=rng*1664525u+1013904223u;return rng;}
static void ck(charade_status s){if(s!=CHARADE_OK){fprintf(stderr,"status %d\n",s);exit(1);}}
static charade_status sink(void *ctx,const char *p,size_t n){(void)ctx;bytes+=n;if(!receive)return CHARADE_OK;size_t used=0;charade_status st=charade_x_feed(&parser,p,n,&used);return st==CHARADE_OK&&used!=n?CHARADE_ERR_IO:st;}
static double ns(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))exit(1);return (double)t.tv_sec*1e9+(double)t.tv_nsec;}
static int cmp(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static void setup(unsigned mode){
    receive=true;limits.features=CHARADE_X_FEATURES_P5;ck(charade_compact_init(&pool,styles,64,ss,128,glyphs,32,gs,64));if(!charade_damage_init(&damage,W,H,dw,512))exit(1);
    charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;caps.utf8=true;
    ck(charade_compact_screen_init(&screen,&pool,front,N,back,N,W,H,0,&damage,output,sizeof output,caps,sink,NULL));
    {charade_x_mode m=CHARADE_X_MODE_BINARY;
        ck(charade_x_receiver_init(&receiver,limits,rf,rs,N,banks));if(mode)ck(charade_x_receiver_enable_sparse(&receiver,rdw,512));ck(charade_x_parser_init(&parser,&receiver,m));ck(charade_x_sender_init(&sender,&screen,limits,m));ck(charade_x_sender_present(&sender,false));}
    bytes=0;rng=42;
}
static void frame(unsigned mode,unsigned marks,unsigned i){
    charade_cell8 t={(uint32_t)('A'+i%26u),0,1,0};
    if(marks==N+1u){for(unsigned y=0;y<H;++y)for(unsigned x=0;x<W;++x)back[y*W+x]=(charade_cell8){(uint32_t)('A'+(i+x+y)%26u),0,1,0};if(!charade_damage_mark(&damage,0,0,W,H))exit(1);}
    else if(marks==N)ck(charade_compact_canvas_fill(&screen.back,(charade_rect){0,0,W,H},t));
    else if(marks==400u)ck(charade_compact_canvas_fill(&screen.back,(charade_rect){10,10,40,10},t));
    else for(unsigned j=0;j<marks;++j){uint32_t x=(rnd()>>16u)%W,y=(rnd()>>16u)%H;ck(charade_compact_canvas_put_token(&screen.back,x,y,t));}
    (void)mode;ck(charade_x_sender_present(&sender,false));
}
int main(void){unsigned marks[]={0,1,8,64,512,400,N,N+1u};const char *name[]={"idle","point","8_points","64_points","512_points","rectangle","uniform_full","ascii_full"};
    const char *modes[]={"full_receiver","sparse_receiver"};
    puts("workload,mode,median_ns,bytes_per_frame");
    for(unsigned w=0;w<8u;++w){double a[2][REPS];size_t sums[2]={0,0};
        for(unsigned r=0;r<REPS;++r)for(unsigned j=0;j<2u;++j){unsigned m=(r+j)%2u;
            setup(m);for(unsigned i=0;i<16u;++i)frame(m,marks[w],i);bytes=0;double start=ns();
            for(unsigned i=0;i<BATCH;++i)frame(m,marks[w],i+16u);
            a[m][r]=(ns()-start)/BATCH;sums[m]+=bytes;
            if(memcmp(receiver.front,back,sizeof back)||memcmp(front,back,sizeof back)||(m&&memcmp(receiver.stage,receiver.front,sizeof back))){fprintf(stderr,"snapshot mismatch\n");return 1;}
        }
        if(sums[0]!=sums[1]){fprintf(stderr,"wire bytes mismatch\n");return 1;}
        for(unsigned m=0;m<2u;++m){qsort(a[m],REPS,sizeof *a[m],cmp);printf("%s,%s,%.2f,%.3f\n",name[w],modes[m],a[m][REPS/2u],(double)sums[m]/(REPS*BATCH));}
    }return 0;}
