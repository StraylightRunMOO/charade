/* Matched P0/P1 benchmark. Build with -O3 -march=native -std=c11
 * -pedantic -Wall -Wextra -Werror -Iinclude. POSIX monotonic clock. */
#define _POSIX_C_SOURCE 200809L
#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_compose.h"
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <time.h>
#define MAX (240u*80u)
#define REPS 9u
#define OK(e) do { if ((e)!=CHARADE_OK) {fprintf(stderr,"error: %s\n",#e);exit(1);} } while(0)
static charade_cell a[MAX],b[MAX],c[MAX],d[MAX];
static char out[2u*1024u*1024u];
static charade_canvas src,dst,overlay;
static charade_screen screen;
static charade_compositor comp;
static charade_layer layers[2];
static uint32_t order[2];
static uint64_t sum, bytes;
static const char mixed[]="The quick brown fox jumps over 界面 and é 👩‍💻";
static char ascii[4096];
static charade_style style;
static uint32_t w,h;
static uint64_t ns(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t)!=0)exit(1);return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;}
static charade_status sink(void *ctx,const char *p,size_t n){(void)ctx;(void)p;bytes+=n;return CHARADE_OK;}
static int cmp(const void *a0,const void *b0){uint64_t x=*(const uint64_t*)a0,y=*(const uint64_t*)b0;return (x>y)-(x<y);}
static uint64_t hash_cells(const charade_canvas *cv){uint64_t v=UINT64_C(1469598103934665603);for(uint32_t y=0;y<cv->height;++y)for(uint32_t x=0;x<cv->width;++x){const charade_cell *p=cv->cells+(size_t)y*cv->stride+x;v=(v^p->len)*UINT64_C(1099511628211);v=(v^p->width)*UINT64_C(1099511628211);v=(v^p->continuation)*UINT64_C(1099511628211);for(unsigned j=0;j<p->len;++j)v=(v^(unsigned char)p->text[j])*UINT64_C(1099511628211);v=(v^p->style.fg.kind)*UINT64_C(1099511628211);v=(v^p->style.fg.index)*UINT64_C(1099511628211);}return v;}
static void run(unsigned op,size_t n){for(size_t i=0;i<n;++i){switch(op){case 0:sum+=charade_text_width(ascii,sizeof ascii);break;case 1:sum+=charade_text_width(mixed,sizeof mixed-1u);break;case 2:OK(charade_canvas_fill(&dst,(charade_rect){0,0,w,h},"x",1,style));break;case 3:OK(charade_canvas_fill(&dst,(charade_rect){0,0,w,h},"界",3,style));break;case 4:OK(charade_canvas_clear(&dst,style));for(uint32_t y=0;y<h;++y)OK(charade_canvas_draw_text(&dst,0,y,mixed,sizeof mixed-1u,style,NULL));break;case 5:OK(charade_canvas_blit(&dst,&src,0,0));break;case 6:OK(charade_compositor_compose(&comp,&dst));break;case 7:OK(charade_screen_begin(&screen,style));OK(charade_canvas_draw_text(&screen.back,0,0,mixed,sizeof mixed-1u,style,NULL));OK(charade_screen_present(&screen));break;case 8:OK(charade_screen_begin(&screen,style));OK(charade_canvas_draw_text(&screen.back,0,0,mixed,sizeof mixed-1u,style,NULL));OK(charade_canvas_put(&screen.back,w-1u,h-1u,i&1u?"X":"Y",1,style));OK(charade_screen_present(&screen));break;default:exit(1);}}}
static void setup(uint32_t width,uint32_t height){charade_caps caps={0};w=width;h=height;style=charade_style_new();caps.color=CHARADE_PROFILE_TRUECOLOR;OK(charade_canvas_init(&src,a,w,h,0));OK(charade_canvas_init(&dst,b,w,h,0));OK(charade_canvas_init(&overlay,c,w/2,h/2,0));OK(charade_canvas_clear(&src,style));OK(charade_canvas_clear(&dst,style));OK(charade_canvas_clear_transparent(&overlay));for(uint32_t y=0;y<h;++y)OK(charade_canvas_draw_text(&src,0,y,mixed,sizeof mixed-1u,style,NULL));OK(charade_canvas_fill(&overlay,(charade_rect){2,1,w/4,h/4},"X",1,style));layers[0]=(charade_layer){&src,0,0,0,1,true};layers[1]=(charade_layer){&overlay,3,2,1,2,true};OK(charade_compositor_init(&comp,layers,2,order,2));/* screen reuses dst/unused grid only after compose benchmark */OK(charade_screen_init(&screen,b,d,w,h,0,out,sizeof out,caps,sink,NULL));}
int main(void){const char *names[]={"ascii-width-4096","mixed-width","fill-ascii","fill-wide","draw-mixed","blit","compose","unchanged-frame","one-cell-change"};memset(ascii,'a',sizeof ascii);puts("size,workload,iterations,median_ns,p95_batch_ns,bytes_per_op,checksum");for(unsigned dim=0;dim<2;++dim){setup(dim?240u:80u,dim?80u:24u);for(unsigned op=dim?2u:0u;op<9u;++op){uint64_t times[REPS],emitted=0;size_t n=op<2?2000u:dim?100u:400u;run(op,n/10u+2u);sum=0;for(unsigned r=0;r<REPS;++r){bytes=0;uint64_t t=ns();run(op,n);times[r]=ns()-t;emitted+=bytes;}qsort(times,REPS,sizeof times[0],cmp);uint64_t hash=op<2?sum:hash_cells(op>=7?&screen.front:&dst);printf("%ux%u,%s,%zu,%.2f,%.2f,%.2f,%016" PRIx64 "\n",w,h,names[op],n,(double)times[REPS/2]/(double)n,(double)times[REPS-1]/(double)n,(double)emitted/(double)(n*REPS),hash);}}return 0;}
