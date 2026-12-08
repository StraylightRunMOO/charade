/* SPDX-License-Identifier: MIT
 * Layout 2.0: integer terminal geometry, no heap, no recursion.
 * All arrays are caller-owned, naturally aligned, disjoint and live for each
 * call. Single-threaded/no reentry on the same arrays. No callbacks retain
 * scratch pointers. Geometry/cache commit only on success; callbacks may have
 * their own side effects. Coordinates are half-open and relative to root space.
 */
#ifndef CHARADE_LAYOUT_H_INCLUDED
#define CHARADE_LAYOUT_H_INCLUDED
#include "charade.h"
#include <string.h>
#include <math.h>

#define CHARADE_LAYOUT_NIL UINT32_MAX
#define CHARADE_LAYOUT_UNLIMITED UINT32_MAX

typedef enum charade_layout_kind { CHARADE_LAYOUT_LEAF, CHARADE_LAYOUT_ROW,
    CHARADE_LAYOUT_COLUMN, CHARADE_LAYOUT_GRID, CHARADE_LAYOUT_ISLAND, CHARADE_LAYOUT_ANCHOR } charade_layout_kind;
typedef enum charade_layout_align { CHARADE_LAYOUT_STRETCH, CHARADE_LAYOUT_START,
    CHARADE_LAYOUT_CENTER, CHARADE_LAYOUT_END } charade_layout_align;
/* min==max: fixed; weight==0: intrinsic auto; positive weight: fractional.
 * Fractional tracks respect intrinsic contributions before sharing surplus.
 * max is literal (UINT32_MAX for unbounded). Weight sum <= UINT32_MAX. */
typedef struct charade_layout_track { uint32_t min,max,weight; } charade_layout_track;
typedef struct charade_layout_slot {
    charade_layout_track spec;
    uint32_t size,offset;
} charade_layout_slot;
/* Island callback receives direct children in array order. Input size is
 * each child's preferred outer extent (including margins), offset is zero.
 * Set offset and size to an in-bounds slot. Called once per axis (x then y).
 * No reentry or retained scratch pointers; callback owns solver state. */
typedef charade_status (*charade_layout_island_fn)(void *ctx,unsigned axis,
    uint32_t available,charade_layout_slot *slots,uint32_t count);
/* Anchor edge = floor(available * basis_points / 10000) + offset.
 * Clamped to [0,available]. Edges must be ordered after clamping. */
typedef struct charade_layout_anchor { uint16_t basis_points; int32_t offset; } charade_layout_anchor;
typedef struct charade_layout_axis {
    uint32_t min,max,preferred; /* preferred==UINT32_MAX means intrinsic */
    uint8_t align;
} charade_layout_axis;
typedef charade_status (*charade_layout_measure_fn)(void *ctx,uint32_t width,
    uint32_t height,charade_extent *out);
/* Parent-first topology: root index zero, each other parent < index.
 * Row/column children are in array order; their flow track is explicit.
 * Grid children use explicit zero-based start/span in each axis; overlaps
 * allowed (paint order is application-defined). No implicit tracks.
 * Insets: left,top,right,bottom. Root margin and preferred size ignored.
 * revision must change whenever callback content or context changes. */
typedef struct charade_layout_node {
    uint32_t parent;
    uint8_t kind;
    charade_layout_axis axis[2];
    uint32_t margin[4],padding[4],border[4],gap[2];
    charade_layout_track flow;
    const charade_layout_track *tracks[2];
    uint32_t track_count[2],start[2],span[2];
    charade_layout_measure_fn measure;
    charade_layout_island_fn island;
    void *ctx;
    uint64_t revision;
    charade_layout_anchor anchor_start[2],anchor_end[2];
} charade_layout_node;
typedef struct charade_layout_cache {
    charade_layout_measure_fn measure;
    void *ctx;
    uint64_t revision;
    uint32_t w,h;
    charade_extent value;
    bool valid;
} charade_layout_cache;
typedef struct charade_layout_result {
    charade_rect box,content,clip,content_clip;
    charade_layout_cache cache[2];
    uint64_t revision;
    bool valid;
} charade_layout_result;
typedef struct charade_layout_item {
    charade_layout_result result;
    uint32_t first,last,next,ordinal,children;
    uint32_t natural[2];
} charade_layout_item;
typedef struct charade_layout_work {
    charade_layout_item *items;
    size_t item_cap;
    charade_layout_slot *slots;
    size_t slot_cap;
} charade_layout_work;

/* Default automatic, stretch leaf. Set parent for nonroot nodes. */
static inline charade_layout_node charade_layout_node_new(void)
{
    charade_layout_node n={0}; n.parent=CHARADE_LAYOUT_NIL;
    for(unsigned a=0;a<2;++a){n.axis[a].max=n.axis[a].preferred=UINT32_MAX;n.span[a]=1;n.anchor_end[a].basis_points=10000u;}
    n.flow=(charade_layout_track){0,UINT32_MAX,1};return n;
}
static inline uint32_t charade_layout_sat(uint64_t x){return x>UINT32_MAX?UINT32_MAX:(uint32_t)x;}
static inline uint32_t charade_layout_clamp(uint32_t x,uint32_t lo,uint32_t hi){return x<lo?lo:x>hi?hi:x;}
static inline uint32_t charade_layout_min(uint32_t a,uint32_t b){return a<b?a:b;}
static inline uint32_t charade_layout_pos(charade_rect r,unsigned a){return a?r.y:r.x;}
static inline uint32_t charade_layout_size(charade_rect r,unsigned a){return a?r.h:r.w;}
static inline void charade_layout_set(charade_rect *r,unsigned a,uint32_t pos,uint32_t size){if(a){r->y=pos;r->h=size;}else{r->x=pos;r->w=size;}}
/* Snap continuous shared boundaries to half-up integer coordinates.
 * Reject nonfinite, reversed or out-of-bounds edges before rounding. This
 * preserves equal boundaries, NOT arbitrary integer linear constraints. */
static inline charade_status charade_layout_snap(double left,double right,uint32_t available,uint32_t *offset,uint32_t *size)
{
    if(!offset||!size)return CHARADE_ERR_NULL;
    if(!isfinite(left)||!isfinite(right)||left<0.0||right<left||right>(double)available)return CHARADE_ERR_BOUNDS;
    uint32_t a=(uint32_t)floor(left+0.5),b=(uint32_t)floor(right+0.5);*offset=a;*size=b-a;return CHARADE_OK;
}
/* Half-open intersection. Empty results use a bounded anchor in the second
 * rectangle so callers may safely construct an empty canvas view. */
static inline charade_rect charade_layout_intersect(charade_rect a,charade_rect b)
{
    charade_rect r={0};
    for(unsigned k=0;k<2;++k){uint64_t p=charade_layout_pos(a,k),q=charade_layout_pos(b,k),ae=p+charade_layout_size(a,k),be=q+charade_layout_size(b,k);
        uint64_t lo=p>q?p:q,hi=ae<be?ae:be;if(lo>be)lo=be;
        charade_layout_set(&r,k,charade_layout_sat(lo),hi>lo?charade_layout_sat(hi-lo):0);}
    return r;
}
static inline uint32_t charade_layout_anchor_position(charade_layout_anchor edge,uint32_t extent)
{
    int64_t v=(int64_t)((uint64_t)extent*edge.basis_points/10000u)+edge.offset;
    return v<0?0:(uint64_t)v>extent?extent:(uint32_t)v;
}
static inline bool charade_layout_rect_equal(charade_rect a,charade_rect b){return a.x==b.x&&a.y==b.y&&a.w==b.w&&a.h==b.h;}
static inline uint32_t charade_layout_insets(const charade_layout_node *n,unsigned a)
{return charade_layout_sat((uint64_t)n->padding[a]+n->padding[a+2]+n->border[a]+n->border[a+2]);}
static inline void charade_layout_content(const charade_layout_node *n,charade_layout_result *r,unsigned a)
{
    uint32_t w=charade_layout_size(r->box,a),before=charade_layout_min(w,charade_layout_sat((uint64_t)n->padding[a]+n->border[a]));
    uint32_t after=charade_layout_min(w-before,charade_layout_sat((uint64_t)n->padding[a+2]+n->border[a+2]));
    charade_layout_set(&r->content,a,charade_layout_pos(r->box,a)+before,w-before-after);
}
static inline uint32_t charade_layout_axis_value(const charade_layout_node *n,unsigned a,uint32_t natural)
{
    const charade_layout_axis *v=&n->axis[a];return charade_layout_clamp(v->preferred==UINT32_MAX?natural:v->preferred,v->min,v->max);
}
/* Exact cumulative allocation with cap redistribution. No floating-point
 * rounding. Returns unassigned surplus when all tracks saturate. For valid
 * weights the multiplication fits uint64_t. Each repeat saturates a track. */
static inline uint32_t charade_layout_share(charade_layout_slot *s,uint32_t count,uint32_t extra,bool weighted)
{
    while(extra){uint64_t total=0,prev=0,cum=0;uint32_t spent=0;
        for(uint32_t i=0;i<count;++i)if(s[i].size<s[i].spec.max)total+=weighted?s[i].spec.weight:1u;
        if(!total || total>UINT32_MAX)break;
        for(uint32_t i=0;i<count;++i){if(s[i].size==s[i].spec.max)continue;
            cum+=weighted?s[i].spec.weight:1u;uint64_t target=(uint64_t)extra*cum/total;
            uint32_t add=charade_layout_min((uint32_t)(target-prev),s[i].spec.max-s[i].size);prev=target;s[i].size+=add;spent+=add;}
        if(!spent)break;
        extra-=spent;
    }return extra;
}
static inline bool charade_layout_flow(const charade_layout_node *n,unsigned a)
{return (n->kind==CHARADE_LAYOUT_ROW&&a==0)||(n->kind==CHARADE_LAYOUT_COLUMN&&a==1);}
static inline uint32_t charade_layout_count(const charade_layout_node *n,const charade_layout_item *it,unsigned a)
{return n->kind==CHARADE_LAYOUT_GRID?n->track_count[a]:charade_layout_flow(n,a)?it->children:1u;}
static inline void charade_layout_place(const charade_layout_node *n,const charade_layout_node *c,const charade_layout_item *ci,unsigned a,uint32_t *start,uint32_t *span)
{
    *start=n->kind==CHARADE_LAYOUT_GRID?c->start[a]:charade_layout_flow(n,a)?ci->ordinal:0;
    *span=n->kind==CHARADE_LAYOUT_GRID?c->span[a]:1;
}
/* Build intrinsic track preferences, first singles then spanning children.
 * Intrinsic growth cannot exceed track max; undersized content is clipped.
 * The documented spanning policy is equal-share, not CSS Grid conformance. */
static inline charade_status charade_layout_tracks(const charade_layout_node *nodes,charade_layout_work *w,uint32_t i,unsigned a,uint32_t *count,uint32_t *natural)
{
    const charade_layout_node *n=&nodes[i];charade_layout_item *it=&w->items[i];charade_layout_slot *s=w->slots;
    uint32_t k=charade_layout_count(n,it,a);*count=k;if(k>w->slot_cap)return CHARADE_ERR_CAPACITY;
    if(n->kind==CHARADE_LAYOUT_GRID&&k&&!n->tracks[a])return CHARADE_ERR_NULL;
    for(uint32_t j=0;j<k;++j){charade_layout_track spec=n->kind==CHARADE_LAYOUT_GRID?n->tracks[a][j]:(charade_layout_track){0,UINT32_MAX,1};s[j]=(charade_layout_slot){spec,spec.min,0};}
    if(charade_layout_flow(n,a))for(uint32_t j=it->first;j!=CHARADE_LAYOUT_NIL;j=w->items[j].next){charade_layout_track t=nodes[j].flow;s[w->items[j].ordinal]=(charade_layout_slot){t,t.min,0};}
    uint64_t weights=0;
    for(uint32_t j=0;j<k;++j){if(s[j].spec.min>s[j].spec.max)return CHARADE_ERR_INVALID_ARGUMENT;weights+=s[j].spec.weight;if(weights>UINT32_MAX)return CHARADE_ERR_INVALID_ARGUMENT;}
    for(unsigned pass=0;pass<2;++pass)for(uint32_t j=it->first;j!=CHARADE_LAYOUT_NIL;j=w->items[j].next){
        uint32_t start,span;const charade_layout_node *c=&nodes[j];charade_layout_place(n,c,&w->items[j],a,&start,&span);
        if(!span||start>=k||span>k-start)return CHARADE_ERR_BOUNDS;
        if((span==1)!=(pass==0))continue;
        uint32_t need=charade_layout_sat((uint64_t)w->items[j].natural[a]+c->margin[a]+c->margin[a+2]);
        uint64_t have=(uint64_t)(span-1u)*n->gap[a];for(uint32_t z=0;z<span&&have<need;++z)have+=s[start+z].size;
        if(have<need)(void)charade_layout_share(s+start,span,need-(uint32_t)have,false);
    }
    uint64_t sum=k?(uint64_t)(k-1u)*n->gap[a]:0;
    for(uint32_t j=0;j<k&&sum<UINT32_MAX;++j)sum+=s[j].size;
    *natural=charade_layout_sat(sum);return CHARADE_OK;
}
/* Fit intrinsic preferences into available space. Shrink proportional to
 * shrinkable capacity (min is hard at track level). If minima/gaps exceed
 * available space, retain them but clip slot coordinates at the content edge.
 * No geometry arithmetic wraps. Unassigned surplus stays at the trailing edge. */
static inline void charade_layout_fit(charade_layout_slot *s,uint32_t k,uint32_t gap,uint32_t avail)
{
    uint64_t gaps=k?(uint64_t)(k-1u)*gap:0,total=0,room=0;
    uint32_t space=gaps>=avail?0:avail-(uint32_t)gaps;
    for(uint32_t j=0;j<k;++j){total+=s[j].size;room+=s[j].size-s[j].spec.min;}
    if(total>space&&room){uint64_t cut=total-space;if(cut>room)cut=room;
        /* Avoid overflowing cut*capacity for very large totals: shrink in
         * stable order when the total exceeds 32 bits. Normal UI sizes use
         * cumulative exact proportional shrink. */
        uint64_t prev=0,cum=0;
        for(uint32_t j=0;j<k;++j){uint32_t cap=s[j].size-s[j].spec.min;uint64_t take;
            if(room<=UINT32_MAX){cum+=cap;uint64_t q=cut*cum/room;take=q-prev;prev=q;}
            else {take=cut<cap?cut:cap;cut-=take;}s[j].size-=(uint32_t)take;}
    }else if(total<space)(void)charade_layout_share(s,k,space-(uint32_t)total,true);
    uint64_t off=0;for(uint32_t j=0;j<k;++j){s[j].offset=off>avail?avail:(uint32_t)off;off+=(uint64_t)s[j].size+gap;if(off>avail)off=avail;}
}
static inline charade_status charade_layout_measure_cached(const charade_layout_node *n,charade_layout_cache *c,uint32_t w,uint32_t h,charade_extent *v)
{
    if(!n->measure){*v=(charade_extent){0,0};return CHARADE_OK;}
    if(c->valid&&c->measure==n->measure&&c->ctx==n->ctx&&c->revision==n->revision&&c->w==w&&c->h==h){*v=c->value;return CHARADE_OK;}
    charade_extent e={0};charade_status st=n->measure(n->ctx,w,h,&e);if(st!=CHARADE_OK)return st;
    *c=(charade_layout_cache){n->measure,n->ctx,n->revision,w,h,e,true};*v=e;return CHARADE_OK;
}
/* Compute one axis bottom-up and arrange it top-down. Width first; height
 * measurement uses actual assigned content width, enabling wrapped leaves.
 * Width-dependent height is supported; height-dependent width is not. */
static inline charade_status charade_layout_pass(const charade_layout_node *nodes,uint32_t count,charade_rect root,charade_layout_work *w,unsigned a)
{
    for(uint32_t i=count;i--!=0;){const charade_layout_node *n=&nodes[i];charade_layout_item *it=&w->items[i];uint32_t intrinsic=0;
        if(n->kind==CHARADE_LAYOUT_LEAF){charade_extent e;uint32_t mw=a?it->result.content.w:root.w;
            uint32_t inset=charade_layout_insets(n,0);if(!a)mw=mw>inset?mw-inset:0;
            uint32_t mh=charade_layout_insets(n,1);mh=root.h>mh?root.h-mh:0;
            charade_status st=charade_layout_measure_cached(n,&it->result.cache[a],mw,mh,&e);if(st!=CHARADE_OK)return st;intrinsic=a?e.height:e.width;
        }else {uint32_t k;charade_status st=charade_layout_tracks(nodes,w,i,a,&k,&intrinsic);if(st!=CHARADE_OK)return st;}
        it->natural[a]=charade_layout_axis_value(n,a,charade_layout_sat((uint64_t)intrinsic+charade_layout_insets(n,a)));
    }
    charade_layout_set(&w->items[0].result.box,a,charade_layout_pos(root,a),charade_layout_size(root,a));
    for(uint32_t i=0;i<count;++i){const charade_layout_node *n=&nodes[i];charade_layout_item *it=&w->items[i];charade_layout_content(n,&it->result,a);
        if(n->kind==CHARADE_LAYOUT_LEAF)continue;
        uint32_t k,ignored;charade_status st=charade_layout_tracks(nodes,w,i,a,&k,&ignored);if(st!=CHARADE_OK)return st;
        uint32_t avail=charade_layout_size(it->result.content,a),base=charade_layout_pos(it->result.content,a);if(n->kind==CHARADE_LAYOUT_ISLAND||n->kind==CHARADE_LAYOUT_ANCHOR){
            k=it->children;if(k>w->slot_cap)return CHARADE_ERR_CAPACITY;
            for(uint32_t j=it->first;j!=CHARADE_LAYOUT_NIL;j=w->items[j].next){const charade_layout_node *c=&nodes[j];
                uint32_t preferred=charade_layout_sat((uint64_t)w->items[j].natural[a]+c->margin[a]+c->margin[a+2]);
                w->slots[w->items[j].ordinal]=(charade_layout_slot){{0,UINT32_MAX,1},preferred,0};}
            if(n->kind==CHARADE_LAYOUT_ISLAND){st=n->island(n->ctx,a,avail,w->slots,k);if(st!=CHARADE_OK)return st;}
            else for(uint32_t j=it->first;j!=CHARADE_LAYOUT_NIL;j=w->items[j].next){
                const charade_layout_node *c=&nodes[j];
                if(c->anchor_start[a].basis_points>10000u||c->anchor_end[a].basis_points>10000u)return CHARADE_ERR_INVALID_ARGUMENT;
                uint32_t lo=charade_layout_anchor_position(c->anchor_start[a],avail),hi=charade_layout_anchor_position(c->anchor_end[a],avail);
                if(hi<lo)return CHARADE_ERR_BOUNDS;
                w->slots[w->items[j].ordinal].offset=lo;w->slots[w->items[j].ordinal].size=hi-lo;
            }
            for(uint32_t j=0;j<k;++j)if(w->slots[j].offset>avail||w->slots[j].size>avail-w->slots[j].offset)return CHARADE_ERR_BOUNDS;
        }else charade_layout_fit(w->slots,k,n->gap[a],avail);
        for(uint32_t j=it->first;j!=CHARADE_LAYOUT_NIL;j=w->items[j].next){const charade_layout_node *c=&nodes[j];charade_layout_item *ci=&w->items[j];uint32_t start,span;charade_layout_place(n,c,ci,a,&start,&span);if(n->kind==CHARADE_LAYOUT_ISLAND||n->kind==CHARADE_LAYOUT_ANCHOR)start=ci->ordinal;
            uint32_t lo=w->slots[start].offset;charade_layout_slot last=w->slots[start+span-1u];uint32_t hi=charade_layout_min(avail,charade_layout_sat((uint64_t)last.offset+last.size));
            uint32_t before=charade_layout_min(hi-lo,c->margin[a]);lo+=before;hi-=charade_layout_min(hi-lo,c->margin[a+2]);
            uint32_t room=hi-lo;const charade_layout_axis *ax=&c->axis[a];uint32_t size=ci->natural[a];
            if(ax->align==CHARADE_LAYOUT_STRETCH&&ax->preferred==UINT32_MAX)size=room;
            size=charade_layout_min(room,charade_layout_clamp(size,ax->min,ax->max));
            uint32_t shift=ax->align==CHARADE_LAYOUT_CENTER?(room-size)/2u:ax->align==CHARADE_LAYOUT_END?room-size:0;
            charade_layout_set(&ci->result.box,a,base+lo+shift,size);
        }
    }return CHARADE_OK;
}
/* Results must be zero-initialized before first use. Reuse the same stable
 * index for a widget or explicitly clear its cache. Node count <= UINT32_MAX-1.
 * Scratch item count >= node count; slot count >= largest direct-child count
 * or grid track count (at least one for nonleaf containers). Damage, if given,
 * uses root/screen coordinates; old/new clips must fit its extent. Geometry
 * changes mark old+new painted boxes with wide repair halo; host must repaint
 * affected scene regions in z order, not merely present the old framebuffer.
 * Content changes increment node revision, or explicitly invalidate the old
 * painted clip. Removed nodes must have their old clips invalidated by host. */
static inline charade_status charade_layout_run(const charade_layout_node *nodes,size_t count,charade_rect root,
    charade_layout_result *results,charade_layout_work *w,charade_damage *damage)
{
    if(!nodes||!results||!w||!w->items||(w->slot_cap&&!w->slots))return CHARADE_ERR_NULL;
    if(!count||count>=UINT32_MAX||count>w->item_cap)return CHARADE_ERR_CAPACITY;
    if((uint64_t)root.x+root.w>UINT32_MAX||(uint64_t)root.y+root.h>UINT32_MAX)return CHARADE_ERR_BOUNDS;
    if(damage&&((uint64_t)root.x+root.w>damage->width||(uint64_t)root.y+root.h>damage->height))return CHARADE_ERR_BOUNDS;
    for(uint32_t i=0;i<(uint32_t)count;++i){const charade_layout_node *n=&nodes[i];charade_layout_item *it=&w->items[i];
        if(n->kind>CHARADE_LAYOUT_ANCHOR||(n->kind==CHARADE_LAYOUT_ISLAND&&!n->island)||(i?n->parent>=i:n->parent!=CHARADE_LAYOUT_NIL))return CHARADE_ERR_INVALID_ARGUMENT;
        for(unsigned a=0;a<2;++a)if(n->axis[a].min>n->axis[a].max||n->axis[a].align>CHARADE_LAYOUT_END)return CHARADE_ERR_INVALID_ARGUMENT;
        if(damage&&results[i].valid&&((uint64_t)results[i].clip.x+results[i].clip.w>damage->width||(uint64_t)results[i].clip.y+results[i].clip.h>damage->height))return CHARADE_ERR_BOUNDS;
        memset(it,0,sizeof *it);it->first=it->last=it->next=CHARADE_LAYOUT_NIL;
        if(results[i].valid){it->result.cache[0]=results[i].cache[0];it->result.cache[1]=results[i].cache[1];}
        if(i){charade_layout_item *p=&w->items[n->parent];if(nodes[n->parent].kind==CHARADE_LAYOUT_LEAF)return CHARADE_ERR_INVALID_ARGUMENT;
            it->ordinal=p->children++;if(p->last==CHARADE_LAYOUT_NIL)p->first=i;else w->items[p->last].next=i;p->last=i;}
    }
    for(unsigned a=0;a<2;++a){charade_status st=charade_layout_pass(nodes,(uint32_t)count,root,w,a);if(st!=CHARADE_OK)return st;}
    for(uint32_t i=0;i<(uint32_t)count;++i){charade_layout_result *r=&w->items[i].result;
        r->clip=charade_layout_intersect(r->box,i?w->items[nodes[i].parent].result.content_clip:root);
        r->content_clip=charade_layout_intersect(r->content,r->clip);r->valid=true;r->revision=nodes[i].revision;
        if(damage&&(!results[i].valid||results[i].revision!=r->revision||!charade_layout_rect_equal(results[i].box,r->box)||!charade_layout_rect_equal(results[i].clip,r->clip)||!charade_layout_rect_equal(results[i].content,r->content))){
            if(results[i].valid){charade_rect old=results[i].clip;if(old.w&&old.h)(void)charade_damage_mark_wide(damage,old.x,old.y,old.w,old.h);}
            if(r->clip.w&&r->clip.h)(void)charade_damage_mark_wide(damage,r->clip.x,r->clip.y,r->clip.w,r->clip.h);
        }results[i]=*r;
    }return CHARADE_OK;
}
/* Optional generation gate for applications with a retained tree. Initialize
 * plan to zero. The caller must change generation after ANY mutation of
 * nodes, tracks, callbacks, content, solver preferences or results, and reset
 * the plan when rebinding storage/starting a new screen epoch. Reusing a
 * generation with changed inputs is a contract violation. No-op leaves damage
 * unchanged. Commit plan only after successful layout; no allocation. */
typedef struct charade_layout_plan {
    const charade_layout_node *nodes;
    charade_layout_result *results;
    size_t count;
    charade_rect root;
    uint64_t generation;
    bool valid;
} charade_layout_plan;
static inline charade_status charade_layout_run_plan(charade_layout_plan *plan,uint64_t generation,
    const charade_layout_node *nodes,size_t count,charade_rect root,charade_layout_result *results,
    charade_layout_work *w,charade_damage *damage)
{
    if(!plan||!nodes||!results||!w)return CHARADE_ERR_NULL;
    if(damage&&((uint64_t)root.x+root.w>damage->width||(uint64_t)root.y+root.h>damage->height))return CHARADE_ERR_BOUNDS;
    if(plan->valid&&plan->generation==generation&&plan->nodes==nodes&&plan->results==results&&plan->count==count&&charade_layout_rect_equal(plan->root,root))return CHARADE_OK;
    charade_status st=charade_layout_run(nodes,count,root,results,w,damage);
    if(st==CHARADE_OK)*plan=(charade_layout_plan){nodes,results,count,root,generation,true};
    return st;
}
/* Explicit repaint invalidation for a live or removed layout result. Map
 * is borrowed and initialized; bounds failures leave it unchanged. */
static inline charade_status charade_layout_invalidate(const charade_layout_result *r,charade_damage *d)
{
    if(!r||!d)return CHARADE_ERR_NULL;
    if(!r->valid)return CHARADE_ERR_STATE;
    return charade_damage_mark_wide(d,r->clip.x,r->clip.y,r->clip.w,r->clip.h)?CHARADE_OK:CHARADE_ERR_BOUNDS;
}
#endif
