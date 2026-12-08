#define _POSIX_C_SOURCE 200809L
#define CHARADE_IMPLEMENTATION
#include "charade_layout.h"
#include "charade_flex.h"
#include "marionette.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"failed: %s\n",#x);exit(1);}}while(0)
#define MAXN 10001u
static charade_layout_node n[MAXN];static charade_layout_result r[MAXN];static charade_layout_item i[MAXN];static charade_layout_slot s[MAXN];
static charade_flex_node old[MAXN];static charade_flex_item oi[MAXN];static uint32_t os[MAXN];
static volatile uint64_t checksum;
static uint64_t now(void){struct timespec t;CHECK(clock_gettime(CLOCK_MONOTONIC,&t)==0);return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;}
static int cmp(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return x<y?-1:x>y?1:0;}
static double median(double a[9]){qsort(a,9,sizeof *a,cmp);return a[4];}
static unsigned calls;
static charade_status measure(void *ctx,uint32_t w,uint32_t h,charade_extent *out){(void)ctx;(void)w;(void)h;++calls;*out=(charade_extent){2,1};return CHARADE_OK;}
static void bench_layout(uint32_t count,bool deep)
{
    charade_layout_work work={i,MAXN,s,MAXN};charade_flex_work ow={oi,MAXN,os,MAXN};memset(r,0,count*sizeof *r);
    for(uint32_t j=0;j<count;++j){n[j]=charade_layout_node_new();CHECK(charade_flex_node_init(old+j)==CHARADE_OK);if(j){n[j].parent=deep?j-1u:0;CHECK(charade_flex_add_child(old,count,n[j].parent,j)==CHARADE_OK);n[n[j].parent].kind=CHARADE_LAYOUT_ROW;old[j].grow=1;old[j].basis=0;} }
    charade_rect rect={0,0,deep?100u:2u*(count-1u),20};
    CHECK(charade_layout_run(n,count,rect,r,&work,NULL)==CHARADE_OK&&charade_flex_layout(old,count,0,rect,&ow)==CHARADE_OK);
    for(uint32_t j=0;j<count;++j)CHECK(charade_layout_rect_equal(r[j].box,old[j].rect));
    double v[2][9];uint32_t loops=20000u/count;if(!loops)loops=1;if(deep&&count>1000)loops=1;
    for(unsigned k=0;k<9;++k)for(unsigned pass=0;pass<2;++pass){unsigned mode=(k+pass)%2;uint64_t t=now();for(uint32_t q=0;q<loops;++q){if(mode)CHECK(charade_layout_run(n,count,rect,r,&work,NULL)==CHARADE_OK);else CHECK(charade_flex_layout(old,count,0,rect,&ow)==CHARADE_OK);checksum+=mode?r[count-1].box.w:old[count-1].rect.w;}v[mode][k]=(double)(now()-t)/(double)loops;}
    printf("layout,%s,%u,%.2f,%.2f\n",deep?"deep":"flat",count,median(v[0]),median(v[1]));
    if(!deep){for(uint32_t j=1;j<count;++j)n[j].measure=measure;calls=0;CHECK(charade_layout_run(n,count,rect,r,&work,NULL)==CHARADE_OK);unsigned warm=calls;double cold[9],cached[9];for(unsigned k=0;k<9;++k){uint64_t t=now();for(uint32_t q=0;q<loops;++q){for(uint32_t j=1;j<count;++j)++n[j].revision;CHECK(charade_layout_run(n,count,rect,r,&work,NULL)==CHARADE_OK);checksum+=r[count-1].box.w;}cold[k]=(double)(now()-t)/(double)loops;unsigned before=calls;t=now();for(uint32_t q=0;q<loops;++q){CHECK(charade_layout_run(n,count,rect,r,&work,NULL)==CHARADE_OK);checksum+=r[count-1].box.w;}cached[k]=(double)(now()-t)/(double)loops;CHECK(calls==before);}printf("cache,flat,%u,%.2f,%.2f\n",count,median(cold),median(cached));CHECK(warm==2u*(count-1u));}
}
static charade_status (*volatile plan_call)(charade_layout_plan *,uint64_t,const charade_layout_node *,size_t,charade_rect,charade_layout_result *,charade_layout_work *,charade_damage *)=charade_layout_run_plan;
static void bench_plan(void)
{
    charade_layout_plan p={0};charade_layout_work w={i,MAXN,s,MAXN};charade_rect rect={0,0,100,20};
    CHECK(charade_layout_run_plan(&p,1,n,1001,rect,r,&w,NULL)==CHARADE_OK);
    double v[9];for(unsigned k=0;k<9;++k){uint64_t t=now();for(unsigned q=0;q<1000000;++q){CHECK(plan_call(&p,1,n,1001,rect,r,&w,NULL)==CHARADE_OK);checksum+=p.generation;}v[k]=(double)(now()-t)/1000000.0;}
    printf("plan,unchanged,1001,0,%.2f\n",median(v));
}
static void bench_solver(void)
{
    double a[]={1,0},b[]={0,1},c[]={1,1},d[500],e[500];uint32_t bi[5],bs[5];marionette_solver solver;
    marionette_constraint rows[]={{a,16,MARIONETTE_GE,MARIONETTE_REQUIRED,0},{a,40,MARIONETTE_LE,MARIONETTE_REQUIRED,0},{b,24,MARIONETTE_GE,MARIONETTE_REQUIRED,0},{c,100,MARIONETTE_EQ,MARIONETTE_REQUIRED,0},{a,28,MARIONETTE_EQ,MARIONETTE_STRONG,1}};
    CHECK(marionette_init(&solver,2,5,d,e,500,bi,bs,5,1000)==MARIONETTE_OK);double v[2][9];size_t pivots[2]={0,0};unsigned loops=10000;
    for(unsigned k=0;k<9;++k)for(unsigned pass=0;pass<2;++pass){unsigned mode=(k+pass)%2;rows[3].rhs=100;CHECK(marionette_build(&solver,rows,5)==MARIONETTE_OK);uint64_t t=now();for(unsigned q=0;q<loops;++q){double w=40.0+(double)(q%100u);if(mode)CHECK(marionette_edit_rhs(&solver,3,w)==MARIONETTE_OK);else{rows[3].rhs=w;CHECK(marionette_build(&solver,rows,5)==MARIONETTE_OK);}double x;CHECK(marionette_value(&solver,0,&x)==MARIONETTE_OK&&fabs(x-fmax(16.0,fmin(28.0,w-24.0)))<1e-8);checksum+=(uint64_t)x;pivots[mode]+=solver.last_pivots;}v[mode][k]=(double)(now()-t)/(double)loops;}
    printf("solver,split_pane,5,%.2f,%.2f\n",median(v[0]),median(v[1]));fprintf(stderr,"solver mean pivots cold %.3f edit %.3f; two buffers %zu bytes\n",(double)pivots[0]/(9.0*loops),(double)pivots[1]/(9.0*loops),2u*(solver.words*sizeof(double)+solver.m*sizeof(uint32_t)));
}
static void bench_chain(size_t count)
{
    static double coeff[100][100],d[60000],e[60000];static uint32_t bi[100],bs[100];static marionette_constraint rows[100];
    memset(coeff,0,sizeof coeff);for(size_t j=0;j<count;++j){coeff[j][j]=1;if(j)coeff[j][j-1]=-1;rows[j]=(marionette_constraint){coeff[j],1,MARIONETTE_EQ,MARIONETTE_REQUIRED,0};}
    marionette_solver solver;CHECK(marionette_init(&solver,count,count,d,e,60000,bi,bs,100,20000)==MARIONETTE_OK);double v[2][9];unsigned loops=(unsigned)(200u/count);if(!loops)loops=1;
    for(unsigned k=0;k<9;++k)for(unsigned pass=0;pass<2;++pass){unsigned mode=(k+pass)%2;rows[0].rhs=1;CHECK(marionette_build(&solver,rows,count)==MARIONETTE_OK);uint64_t t=now();for(unsigned q=0;q<loops;++q){double value=(double)q-3.0;if(mode)CHECK(marionette_edit_rhs(&solver,0,value)==MARIONETTE_OK);else{rows[0].rhs=value;CHECK(marionette_build(&solver,rows,count)==MARIONETTE_OK);}double x;CHECK(marionette_value(&solver,count-1,&x)==MARIONETTE_OK&&fabs(x-value-(double)(count-1))<1e-8);checksum+=(uint64_t)fabs(x);}v[mode][k]=(double)(now()-t)/(double)loops;}
    printf("solver,chain,%zu,%.2f,%.2f\n",count,median(v[0]),median(v[1]));fprintf(stderr,"chain %zu: two buffers %zu bytes\n",count,2u*(solver.words*sizeof(double)+solver.m*sizeof(uint32_t)));
}
int main(void){puts("kind,shape,count,baseline_ns,new_ns");bench_layout(11,false);bench_layout(101,false);bench_layout(1001,false);bench_layout(101,true);bench_layout(1001,true);bench_plan();bench_solver();bench_chain(10);bench_chain(50);bench_chain(100);fprintf(stderr,"checksum %llu\n",(unsigned long long)checksum);return 0;}
