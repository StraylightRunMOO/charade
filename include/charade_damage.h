/* SPDX-License-Identifier: MIT
 * Caller-owned, single-threaded damage maps. No allocation or global state.
 * Include standalone or through charade.h. Natural uint64_t alignment suffices.
 */
#ifndef CHARADE_DAMAGE_H_INCLUDED
#define CHARADE_DAMAGE_H_INCLUDED
#include <stdbool.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CHARADE_DAMAGE_LEVELS ((sizeof(size_t)*CHAR_BIT+5u)/6u+1u)
typedef struct charade_damage {
    uint64_t *words;
    size_t count, tiles_x, tiles_y, levels, row_offset, dirty_tiles;
    size_t offset[CHARADE_DAMAGE_LEVELS], length[CHARADE_DAMAGE_LEVELS];
    uint32_t width, height;
    uint64_t dirty_cells;
} charade_damage;

static inline size_t charade_damage_ceil(size_t n, size_t d)
{ return n/d + (n%d != 0u); }

/* Query exact word count (including row index). Returns false on overflow.
 * Zero-area maps need no words. out must be nonnull. */
static inline bool charade_damage_words(uint32_t w, uint32_t h, size_t *out)
{
    size_t x=charade_damage_ceil(w,8u), y=charade_damage_ceil(h,8u), n,total=0;
    if (!out) return false;
    if (!w || !h) { *out=0; return true; }
    if (x>SIZE_MAX/y) return false;
    n=x*y;
    for (;;) {
        if (n>SIZE_MAX-total) return false;
        total+=n;
        if (n==1u) break;
        n=charade_damage_ceil(n,64u);
    }
    n=charade_damage_ceil(h,64u);
    if (n>SIZE_MAX-total || total+n>SIZE_MAX/sizeof(uint64_t)) return false;
    *out=total+n; return true;
}

/* Bind disjoint caller-owned storage for the map lifetime; clears it. Failure
 * leaves descriptor and storage unchanged. Do not mutate descriptor or words. */
static inline bool charade_damage_init(charade_damage *d, uint32_t w, uint32_t h,
                                      uint64_t *storage, size_t cap)
{
    size_t n,total=0,need; charade_damage v={0};
    if (!d || !charade_damage_words(w,h,&need) || cap<need || (need && !storage)) return false;
    v.width=w; v.height=h; v.words=storage; v.count=need;
    if (need) {
        v.tiles_x=charade_damage_ceil(w,8u); v.tiles_y=charade_damage_ceil(h,8u);
        n=v.tiles_x*v.tiles_y;
        for (;;) {
            v.offset[v.levels]=total; v.length[v.levels++]=n; total+=n;
            if (n==1u) break;
            n=charade_damage_ceil(n,64u);
        }
        v.row_offset=total; memset(storage,0,need*sizeof(*storage));
    }
    *d=v; return true;
}

/* Initialized map required for all remaining operations. Clear consumes all
 * marks; empty is O(1). Map is independent of the canvas and never owns it. */
static inline bool charade_damage_empty(const charade_damage *d)
{ return !d->levels || d->words[d->offset[d->levels-1u]]==0; }
static inline void charade_damage_clear(charade_damage *d)
{ if (!charade_damage_empty(d)) memset(d->words,0,d->count*sizeof(*d->words)); d->dirty_tiles=0; d->dirty_cells=0; }

/* Number of set bits; portable fallback. */
static inline unsigned charade_damage_popcount(uint64_t v)
{
#if defined(__GNUC__) || defined(__clang__)
    return (unsigned)__builtin_popcountll((unsigned long long)v);
#else
    unsigned n=0;while(v){v&=v-1u;++n;}return n;
#endif
}
static inline void charade_damage_or_tile(charade_damage *d,size_t tile,uint64_t mask)
{
    for (size_t l=0;l<d->levels;++l) {
        uint64_t *p=d->words+d->offset[l]+tile,old=*p;
        *p=old|mask;
        if (!l) {
            if (!old && mask) ++d->dirty_tiles;
            d->dirty_cells+=charade_damage_popcount(mask&~old);
        }
        if (old || !mask) break;
        mask=UINT64_C(1)<<(tile%64u); tile/=64u;
    }
}

/* Mark a half-open in-bounds rectangle. Out-of-bounds fails without mutation.
 * Marks are idempotent; no per-cell loop for rectangular updates. */
static inline bool charade_damage_mark(charade_damage *d,uint32_t x,uint32_t y,uint32_t w,uint32_t h)
{
    if (x>d->width || y>d->height || w>d->width-x || h>d->height-y) return false;
    if (!w || !h) return true;
    uint32_t ex=x+w,ey=y+h;
    for (uint32_t ty=y/8u;ty<=(ey-1u)/8u;++ty) {
        unsigned lo_y=ty==y/8u?y%8u:0u,hi_y=ty==(ey-1u)/8u?(ey-1u)%8u+1u:8u;
        for (uint32_t tx=x/8u;tx<=(ex-1u)/8u;++tx) {
            unsigned lo_x=tx==x/8u?x%8u:0u,hi_x=tx==(ex-1u)/8u?(ex-1u)%8u+1u:8u;
            uint64_t row=((UINT64_C(1)<<hi_x)-1u)^((UINT64_C(1)<<lo_x)-1u),mask=0;
            for (unsigned r=lo_y;r<hi_y;++r) mask|=row<<(8u*r);
            charade_damage_or_tile(d,(size_t)ty*d->tiles_x+tx,mask);
        }
    }
    for (size_t i=y/64u;i<=(ey-1u)/64u;++i) {
        unsigned lo=i==y/64u?y%64u:0u,hi=i==(ey-1u)/64u?(ey-1u)%64u+1u:64u;
        uint64_t mask=(~UINT64_C(0)<<lo)&(~UINT64_C(0)>>(64u-hi));
        d->words[d->row_offset+i]|=mask;
    }
    return true;
}

/* Conservative rectangle expansion for wide-cell repairs. Supply actual
 * footprint in root coordinates; expands one column on either side. */
static inline bool charade_damage_mark_wide(charade_damage *d,uint32_t x,uint32_t y,uint32_t w,uint32_t h)
{
    if (x>d->width || y>d->height || w>d->width-x || h>d->height-y) return false;
    if (!w || !h) return true;
    uint32_t left=x?x-1u:x,end=x+w;
    if (end<d->width) ++end;
    return charade_damage_mark(d,left,y,end-left,h);
}

/* Point marking fast path. Returns false for out-of-bounds coordinates. */
static inline bool charade_damage_point(charade_damage *d,uint32_t x,uint32_t y)
{
    if (x>=d->width || y>=d->height) return false;
    charade_damage_or_tile(d,(size_t)(y/8u)*d->tiles_x+x/8u,UINT64_C(1)<<((y%8u)*8u+x%8u));
    d->words[d->row_offset+y/64u]|=UINT64_C(1)<<(y%64u); return true;
}
/* Exact membership query; false outside the screen. */
static inline bool charade_damage_test(const charade_damage *d,uint32_t x,uint32_t y)
{
    if (x>=d->width || y>=d->height) return false;
    return (d->words[(size_t)(y/8u)*d->tiles_x+x/8u]&(UINT64_C(1)<<((y%8u)*8u+x%8u)))!=0;
}
/* Nonzero input only. Portable fallback for compilers without builtins. */
static inline unsigned charade_damage_ctz(uint64_t v)
{
#if defined(__GNUC__) || defined(__clang__)
    return (unsigned)__builtin_ctzll((unsigned long long)v);
#else
    unsigned n=0; while (!(v&1u)) {v>>=1u;++n;} return n;
#endif
}
/* First marked row >= start, or height if none. Includes no-op root check. */
static inline uint32_t charade_damage_next_row(const charade_damage *d,uint32_t start)
{
    if (start>=d->height || charade_damage_empty(d)) return d->height;
    size_t i=start/64u,n=charade_damage_ceil(d->height,64u);
    uint64_t v=d->words[d->row_offset+i]&(~UINT64_C(0)<<(start%64u));
    while (!v && ++i<n) v=d->words[d->row_offset+i];
    return v?(uint32_t)(i*64u+charade_damage_ctz(v)):d->height;
}
/* Return the next maximal marked horizontal interval [first,end), starting
 * at or after start. No padded cells, no per-cell scan of clean tiles.
 * Output pointers must be distinct and nonnull. False leaves them unchanged. */
static inline bool charade_damage_next_run(const charade_damage *d,uint32_t y,
    uint32_t start,uint32_t *first,uint32_t *end)
{
    if (y>=d->height || start>=d->width || charade_damage_empty(d)) return false;
    const uint64_t *row=d->words+(size_t)(y/8u)*d->tiles_x;
    unsigned shift=(y%8u)*8u;
    size_t t=start/8u;
    unsigned bits=(unsigned)((row[t]>>shift)&255u)&(255u<<(start%8u));
    while (!bits && ++t<d->tiles_x) bits=(unsigned)((row[t]>>shift)&255u);
    if (!bits) return false;
    unsigned lo=charade_damage_ctz(bits);
    uint32_t x=(uint32_t)(t*8u+lo);
    bits=(unsigned)((row[t]>>shift)&255u)|((1u<<lo)-1u);
    while (bits==255u && ++t<d->tiles_x) bits=(unsigned)((row[t]>>shift)&255u);
    uint64_t e=t==d->tiles_x ? d->width : (uint64_t)t*8u+charade_damage_ctz((~bits)&255u);
    *first=x; *end=e>d->width?d->width:(uint32_t)e; return true;
}
/* Switch to full comparison at 25% marked logical cells. Conservative
 * marks count towards density; this is a tunable performance heuristic. */
static inline bool charade_damage_dense(const charade_damage *d)
{ uint64_t n=(uint64_t)d->width*d->height; return n && d->dirty_cells>=n/4u+(n%4u!=0); }

/* Visit nonempty 8x8 tiles in row-major tile order. Bit 8*y+x is local cell.
 * Callback may return false to stop. No map mutation/reentry during traversal.
 * ctx borrowed for call only. Edge tile masks never contain padded cells. */
typedef bool (*charade_damage_tile_fn)(void *ctx,uint32_t x,uint32_t y,uint64_t mask);
static inline bool charade_damage_walk(const charade_damage *d,size_t l,size_t i,
                                       charade_damage_tile_fn fn,void *ctx)
{
    uint64_t v=d->words[d->offset[l]+i];
    if (!l) return !v || fn(ctx,(uint32_t)(i%d->tiles_x)*8u,(uint32_t)(i/d->tiles_x)*8u,v);
    while (v) {
        size_t child=i*64u+charade_damage_ctz(v); v&=v-1u;
        if (!charade_damage_walk(d,l-1u,child,fn,ctx)) return false;
    }
    return true;
}
static inline bool charade_damage_visit(const charade_damage *d,charade_damage_tile_fn fn,void *ctx)
{ return fn && (charade_damage_empty(d) || charade_damage_walk(d,d->levels-1u,0,fn,ctx)); }
/* Closed Moore traversal for one 8x8 tile, starts at (3,3). Each entry
 * is a row-major bit index. Optional traversal only: storage stays row-major.
 * Caller may filter the returned positions against a tile's mask. */
static inline uint8_t charade_damage_moore(unsigned rank)
{
    static const uint8_t lut[64]={
        27,26,18,19,11,3,2,10,9,1,0,8,16,17,25,24,
        32,33,41,40,48,56,57,49,50,58,59,51,43,42,34,35,
        36,37,45,44,52,60,61,53,54,62,63,55,47,46,38,39,
        31,30,22,23,15,7,6,14,13,5,4,12,20,21,29,28};
    return rank<64u?lut[rank]:UINT8_MAX;
}
/* Convert a row-major tile mask to Moore-rank bits without scanning clean
 * positions. Enumerate returned bits with ctz and map ranks through the LUT. */
static inline uint64_t charade_damage_moore_bits(uint64_t row_mask)
{
    static const uint8_t inverse[64]={
        10,9,6,5,58,57,54,53,11,8,7,4,59,56,55,52,
        12,13,2,3,60,61,50,51,15,14,1,0,63,62,49,48,
        16,17,30,31,32,33,46,47,19,18,29,28,35,34,45,44,
        20,23,24,27,36,39,40,43,21,22,25,26,37,38,41,42,
    };
    uint64_t v=0;
    while (row_mask) {
        unsigned bit=charade_damage_ctz(row_mask); row_mask&=row_mask-1u;
        v|=UINT64_C(1)<<inverse[bit];
    }
    return v;
}
/* Optional spatial tile enumeration using caller scratch (one record per
 * dirty tile). Backing grid remains row-major. Recursive fixed-orientation
 * Moore order is NOT a globally continuous Hilbert/Moore curve; only the
 * local 8x8 LUT is closed. No padding storage, no hidden allocation. */
typedef enum charade_damage_order { CHARADE_DAMAGE_MORTON, CHARADE_DAMAGE_MOORE_TILES } charade_damage_order;
typedef struct charade_damage_record { uint64_t key,mask; uint32_t x,y; } charade_damage_record;
static inline uint64_t charade_damage_tile_key(uint32_t tx,uint32_t ty,charade_damage_order order)
{
    uint64_t key=0;
    if (order==CHARADE_DAMAGE_MORTON) {
        for(unsigned b=0;b<32u;++b) key|=((uint64_t)((tx>>b)&1u)<<(2u*b))|((uint64_t)((ty>>b)&1u)<<(2u*b+1u));
    } else {
        /* Tile coordinates are at most 29 bits for uint32_t cell extents. */
        for(unsigned b=0;b<30u;b+=3u) {
            unsigned bit=(((ty>>b)&7u)*8u)+((tx>>b)&7u);
            key|=(uint64_t)charade_damage_ctz(charade_damage_moore_bits(UINT64_C(1)<<bit))<<(2u*b);
        }
    }
    return key;
}
typedef struct charade_damage_gather { charade_damage_record *records; size_t n; charade_damage_order order; } charade_damage_gather;
static inline bool charade_damage_gather_tile(void *ctx,uint32_t x,uint32_t y,uint64_t mask)
{
    charade_damage_gather *g=ctx;
    g->records[g->n++]=(charade_damage_record){charade_damage_tile_key(x/8u,y/8u,g->order),mask,x,y};
    return true;
}
static inline void charade_damage_sift(charade_damage_record *a,size_t root,size_t n)
{
    while (root<n/2u) {
        size_t child=root*2u+1u;
        if (child+1u<n && a[child].key<a[child+1u].key) ++child;
        if (a[root].key>=a[child].key) break;
        charade_damage_record t=a[root];a[root]=a[child];a[child]=t;root=child;
    }
}
/* False for insufficient scratch, invalid order or callback cancellation.
 * On capacity error no callbacks occur. Scratch disjoint from map, callback
 * context and other live storage. O(k log k) heapsort; k=dirty tile count.
 * Prefer normal visit for ANSI; use this to experiment with raster locality. */
static inline bool charade_damage_visit_ordered(const charade_damage *d,charade_damage_order order,
    charade_damage_record *scratch,size_t cap,charade_damage_tile_fn fn,void *ctx)
{
    if (!fn || (order!=CHARADE_DAMAGE_MORTON && order!=CHARADE_DAMAGE_MOORE_TILES) ||
        cap<d->dirty_tiles || (d->dirty_tiles&&!scratch)) return false;
    charade_damage_gather g={scratch,0,order};
    if (!charade_damage_visit(d,charade_damage_gather_tile,&g)) return false;
    for(size_t i=g.n/2u;i>0;) {--i;charade_damage_sift(scratch,i,g.n);}
    for(size_t i=g.n;i>1u;) {--i;charade_damage_record t=scratch[0];scratch[0]=scratch[i];scratch[i]=t;charade_damage_sift(scratch,0,i);}
    for(size_t i=0;i<g.n;++i) if (!fn(ctx,scratch[i].x,scratch[i].y,scratch[i].mask)) return false;
    return true;
}
#endif
