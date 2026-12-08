/* Matched full vs dirty-row scene reconstruction + direct ANSI output. */
#define _POSIX_C_SOURCE 200809L
#define CHARADE_IMPLEMENTATION
#include "charade_scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define W 240u
#define H 80u
#define N 25u
#define REPS 9u
#define LOOPS 128u
static charade_cell8 front[W*H],back[W*H];
static charade_style styles[64];static charade_glyph_entry glyphs[32];static uint32_t ss[128],gs[64];
static uint64_t pw[512],sw[512];static char output[262144];
static charade_layout_result geometry[N];static charade_scene_node nodes[N];
static uint64_t bytes,hash;
#define TRY(x) do{if(!(x)){fprintf(stderr,"failed line %d\n",__LINE__);exit(1);}}while(0)
static charade_status sink(void *ctx,const char *p,size_t n){(void)ctx;bytes+=n;for(size_t i=0;i<n;++i)hash=(hash^(uint8_t)p[i])*UINT64_C(1099511628211);return CHARADE_OK;}
static uint64_t now(void){struct timespec t;TRY(clock_gettime(CLOCK_MONOTONIC,&t)==0);return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;}
static charade_status panel(void *ctx,charade_paint *p,const charade_layout_result *g){
    unsigned id=*(unsigned*)ctx;charade_style st=charade_style_bg(charade_style_new(),charade_color_rgb((uint8_t)(id*11),20,40));
    charade_status rc=charade_paint_fill(p,g->box," ",1,st);if(rc!=CHARADE_OK)return rc;
    return charade_paint_text(p,g->box.x,g->box.y,"Panel 界 / é",strlen("Panel 界 / é"),st,NULL);
}
static charade_layout_result box(charade_rect r){charade_layout_result g={0};g.valid=true;g.box=g.content=g.clip=g.content_clip=r;return g;}
static void run(unsigned mode,unsigned rows,double *ns,uint64_t *b,uint64_t *h){
    charade_compact pool;charade_damage present,scene;charade_compact_screen screen;charade_paint paint;unsigned ids[N];
    TRY(charade_compact_init(&pool,styles,64,ss,128,glyphs,32,gs,64)==CHARADE_OK);
    TRY(charade_damage_init(&present,W,H,pw,512)&&charade_damage_init(&scene,W,H,sw,512));
    charade_caps caps={0};caps.color=CHARADE_PROFILE_TRUECOLOR;caps.utf8=true;
    TRY(charade_compact_screen_init(&screen,&pool,front,W*H,back,W*H,W,H,0,&present,output,sizeof output,caps,sink,NULL)==CHARADE_OK);
    TRY(charade_paint_init(&paint,&screen.back)==CHARADE_OK);
    for(unsigned i=0;i<N;++i){ids[i]=i;geometry[i]=box((charade_rect){(i%6)*40,(i/6)*20,40,20});nodes[i]=(charade_scene_node){geometry+i,panel,ids+i};}
    geometry[N-1]=box((charade_rect){10,10,45,rows});
    TRY(charade_damage_mark(&scene,0,0,W,H));TRY(charade_scene_repaint(&paint,&scene,nodes,N,charade_style_new())==CHARADE_OK);TRY(charade_compact_screen_present(&screen)==CHARADE_OK);
    bytes=hash=0;uint64_t t=now();
    for(unsigned i=0;i<LOOPS;++i){
        TRY(charade_layout_invalidate(&geometry[N-1],&scene)==CHARADE_OK);
        geometry[N-1]=box((charade_rect){10+i%13,10+i%3,45,rows});
        TRY(charade_layout_invalidate(&geometry[N-1],&scene)==CHARADE_OK);
        if(!mode)TRY(charade_damage_mark(&scene,0,0,W,H));
        TRY(charade_scene_repaint(&paint,&scene,nodes,N,charade_style_new())==CHARADE_OK);TRY(charade_compact_screen_present(&screen)==CHARADE_OK);
    }
    *ns=(double)(now()-t)/LOOPS;*b=bytes;*h=hash;
}
static int compare(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
int main(void){puts("overlay_rows,full_ns,dirty_rows_ns,bytes_per_frame,hash");for(unsigned rows=1;rows<=64;rows*=4){double v[2][REPS];uint64_t b[2],h[2];for(unsigned r=0;r<REPS;++r){unsigned first=r%2;run(first,rows,&v[first][r],&b[first],&h[first]);run(1-first,rows,&v[1-first][r],&b[1-first],&h[1-first]);TRY(b[0]==b[1]&&h[0]==h[1]);}qsort(v[0],REPS,sizeof(double),compare);qsort(v[1],REPS,sizeof(double),compare);printf("%u,%.2f,%.2f,%.2f,%llu\n",rows,v[0][REPS/2],v[1][REPS/2],(double)b[0]/LOOPS,(unsigned long long)h[0]);}return 0;}
