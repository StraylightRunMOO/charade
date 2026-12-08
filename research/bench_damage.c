/* Experimental damage-mask benchmark, not a public API. POSIX timer, C11. */
#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define W 240u
#define H 80u
#define RW ((W+63u)/64u)
#define TW ((W+7u)/8u)
#define TH ((H+7u)/8u)
#define NT (TW*TH)
#define TS ((NT+63u)/64u)
#define RS ((H+63u)/64u)
#define FRAMES 512u
#define MAXMARK 2048u
#define REPS 9u
static uint16_t marks[FRAMES][MAXMARK];
static uint32_t rng=0x6a09e667u;
static uint32_t rand32(void){rng^=rng<<13; rng^=rng>>17; rng^=rng<<5;return rng;}
static unsigned lowbit(uint64_t a){
#if defined(__GNUC__) || defined(__clang__)
 return (unsigned)__builtin_ctzll(a);
#else
 unsigned i=0; while((a&1u)==0u){a>>=1;++i;} return i;
#endif
}
static uint64_t stamp(void){struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t)!=0)exit(2);return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;}
/* Return order-independent count + sum of cell indices (bounded, no carry). */
static uint64_t value(unsigned x,unsigned y){return (UINT64_C(1)<<32)+(uint64_t)y*W+x+1u;}
static uint64_t row_scan(const uint64_t *bits,unsigned y){uint64_t sum=0;for(unsigned w=0;w<RW;w++){uint64_t b=bits[y*RW+w];while(b){unsigned i=lowbit(b);sum+=value(w*64u+i,y);b&=b-1u;}}return sum;}
static uint64_t row_mask(const uint16_t *pts,unsigned n,int hierarchical){uint64_t bits[H*RW]={0},summary[RS]={0},sum=0;for(unsigned i=0;i<n;i++){unsigned y=pts[i]/W,x=pts[i]%W;bits[y*RW+x/64u]|=UINT64_C(1)<<(x%64u);if(hierarchical)summary[y/64u]|=UINT64_C(1)<<(y%64u);}if(!hierarchical){for(unsigned y=0;y<H;y++)sum+=row_scan(bits,y);}else{for(unsigned w=0;w<RS;w++){uint64_t b=summary[w];while(b){unsigned y=w*64u+lowbit(b);sum+=row_scan(bits,y);b&=b-1u;}}}return sum;}
static uint64_t tile_mask(const uint16_t *pts,unsigned n){uint64_t bits[NT]={0},summary[TS]={0},sum=0;for(unsigned i=0;i<n;i++){unsigned y=pts[i]/W,x=pts[i]%W,t=(y/8u)*TW+x/8u;bits[t]|=UINT64_C(1)<<((y%8u)*8u+x%8u);summary[t/64u]|=UINT64_C(1)<<(t%64u);}for(unsigned w=0;w<TS;w++){uint64_t b=summary[w];while(b){unsigned t=w*64u+lowbit(b),tx=(t%TW)*8u,ty=(t/TW)*8u;uint64_t q=bits[t];while(q){unsigned i=lowbit(q);sum+=value(tx+i%8u,ty+i/8u);q&=q-1u;}b&=b-1u;}}return sum;}
static uint64_t oracle(const uint16_t *pts,unsigned n){unsigned char seen[W*H]={0};uint64_t s=0;for(unsigned i=0;i<n;i++)seen[pts[i]]=1;for(unsigned j=0;j<W*H;j++)if(seen[j])s+=value(j%W,j/W);return s;}
static int cmp(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static volatile uint64_t sink;
int main(void){unsigned counts[]={8,64,512,2048};puts("pattern,marks,flat_row_ns,summary_row_ns,summary_tile_ns");for(unsigned pattern=0;pattern<2;pattern++)for(unsigned k=0;k<4;k++){unsigned n=counts[k];double samples[3][REPS];for(unsigned f=0;f<FRAMES;f++){unsigned start=rand32()%(W*H);for(unsigned i=0;i<n;i++)marks[f][i]=(uint16_t)(pattern?(start+i)%(W*H):rand32()%(W*H));uint64_t expected=oracle(marks[f],n);if(row_mask(marks[f],n,0)!=expected||row_mask(marks[f],n,1)!=expected||tile_mask(marks[f],n)!=expected)return 1;}
for(unsigned rep=0;rep<REPS;rep++)for(unsigned m=0;m<3;m++){unsigned method=(m+rep)%3u;uint64_t sum=0,t=stamp();for(unsigned f=0;f<FRAMES;f++){sum+=method==2?tile_mask(marks[f],n):row_mask(marks[f],n,(int)method);}samples[method][rep]=(double)(stamp()-t)/FRAMES;sink=sum;}
for(unsigned m=0;m<3;m++)qsort(samples[m],REPS,sizeof(double),cmp);
printf("%s,%u,%.1f,%.1f,%.1f\n",pattern?"contiguous":"scatter",n,samples[0][REPS/2],samples[1][REPS/2],samples[2][REPS/2]);}return 0;}
