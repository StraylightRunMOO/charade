/* SPDX-License-Identifier: MIT
 * Experimental compact cell codec. Caller-owned immutable interning tables.
 * No allocation; natural alignment; all arrays disjoint and same-thread only.
 * Tables must outlive ALL encoded cells (including snapshots, layers, caches).
 * No recycling/eviction: initialize a new epoch only after all references retire.
 * The optional native compact renderer is in charade_compact_screen.h.
 */
#ifndef CHARADE_COMPACT_H_INCLUDED
#define CHARADE_COMPACT_H_INCLUDED
#include "charade.h"
#include <string.h>

#define CHARADE_GLYPH_POOL UINT32_C(0x80000000)
enum { CHARADE_CELL8_CONT=1, CHARADE_CELL8_TRANSPARENT=2 };
typedef struct charade_cell8 {
    uint32_t glyph;
    uint16_t style;
    uint8_t width, flags;
} charade_cell8;
_Static_assert(sizeof(charade_cell8)==8u,"compact cell ABI");

typedef struct charade_glyph_entry {
    char text[CHARADE_CELL_TEXT_CAP];
    uint8_t len,width;
} charade_glyph_entry;

typedef struct charade_compact {
    charade_style *styles;
    charade_glyph_entry *glyphs;
    uint32_t *style_slots,*glyph_slots; /* 0 empty, index+1 otherwise */
    size_t style_cap,glyph_cap,style_slots_cap,glyph_slots_cap;
    size_t styles_used,glyphs_used;
    size_t variant_count; /* extended IDs are deliberately absent from the plain hash */
} charade_compact;

/* Bind pools; slot counts must be >= 2 * corresponding entry capacities.
 * A zero-capacity glyph pool is legal for scalar-only content. On failure no
 * writes. No reference survives reinitialization. Capacities are entries. */
static inline charade_status charade_compact_init(charade_compact *p,
    charade_style *styles,size_t sc,uint32_t *ss,size_t sn,
    charade_glyph_entry *glyphs,size_t gc,uint32_t *gs,size_t gn)
{
    if (!p || (sc&&!styles) || (gc&&!glyphs) || (sn&&!ss) || (gn&&!gs)) return CHARADE_ERR_NULL;
    if (sc>65536u || gc>CHARADE_GLYPH_POOL || sc>sn/2u || gc>gn/2u ||
        sc>SIZE_MAX/sizeof(*styles) || gc>SIZE_MAX/sizeof(*glyphs) ||
        sn>SIZE_MAX/sizeof(*ss) || gn>SIZE_MAX/sizeof(*gs)) return CHARADE_ERR_CAPACITY;
    *p=(charade_compact){styles,glyphs,ss,gs,sc,gc,sn,gn,0,0,0};
    if (sn) memset(ss,0,sn*sizeof(*ss));
    if (gn) memset(gs,0,gn*sizeof(*gs));
    return CHARADE_OK;
}
static inline uint32_t charade_compact_hash_byte(uint32_t h,uint8_t b)
{ return (h^b)*UINT32_C(16777619); }
static inline uint32_t charade_compact_hash_color(uint32_t h,charade_color c)
{
    h=charade_compact_hash_byte(h,c.kind); h=charade_compact_hash_byte(h,c.index);
    h=charade_compact_hash_byte(h,c.r); h=charade_compact_hash_byte(h,c.g);
    return charade_compact_hash_byte(h,c.b);
}
static inline uint32_t charade_compact_hash_style(charade_style s)
{
    uint32_t h=charade_compact_hash_color(UINT32_C(2166136261),s.fg);
    h=charade_compact_hash_color(h,s.bg); h=charade_compact_hash_color(h,s.underline_color);
    h=charade_compact_hash_byte(h,(uint8_t)s.attrs);
    return charade_compact_hash_byte(h,(uint8_t)(s.attrs>>8u));
}
static inline uint32_t charade_compact_hash_glyph(const charade_cell *c)
{
    uint32_t h=charade_compact_hash_byte(UINT32_C(2166136261),c->width);
    for (size_t i=0;i<c->len;++i) h=charade_compact_hash_byte(h,(uint8_t)c->text[i]);
    return h;
}
/* Internal lookup; slot table load <= 50%, so an empty slot always exists
 * for an initialized nonempty table. No unbounded probing. */
static inline bool charade_compact_style_find(const charade_compact *p,charade_style style,size_t *slot,uint32_t *id)
{
    if (!p->style_slots_cap) return false;
    size_t j=charade_compact_hash_style(style)%p->style_slots_cap;
    for (size_t n=0;n<p->style_slots_cap;++n) {
        uint32_t e=p->style_slots[j];
        if (!e) { *slot=j; *id=(uint32_t)p->styles_used; return p->styles_used<p->style_cap; }
        if (charade_style_equal(p->styles[e-1u],style)) { *slot=j; *id=e-1u; return true; }
        if (++j==p->style_slots_cap) j=0;
    }
    return false;
}
static inline bool charade_compact_glyph_find(const charade_compact *p,const charade_cell *c,size_t *slot,uint32_t *id)
{
    if (!p->glyph_slots_cap) return false;
    size_t j=charade_compact_hash_glyph(c)%p->glyph_slots_cap;
    for (size_t n=0;n<p->glyph_slots_cap;++n) {
        uint32_t e=p->glyph_slots[j];
        if (!e) { *slot=j; *id=(uint32_t)p->glyphs_used; return p->glyphs_used<p->glyph_cap; }
        const charade_glyph_entry *g=p->glyphs+e-1u;
        if (g->len==c->len && g->width==c->width && !memcmp(g->text,c->text,c->len)) { *slot=j; *id=e-1u; return true; }
        if (++j==p->glyph_slots_cap) j=0;
    }
    return false;
}
/* Encode one cell. Checks printable glyphs; continuation and transparent
 * metadata must be canonical. Wide-pair consistency is a grid-level contract.
 * Equal logical cells in one pool epoch have equal encodings. No mutation of
 * output or pool on error. Unused text/padding is not part of identity. */
static inline charade_status charade_compact_encode_impl(charade_compact *p,const charade_cell *c,
    bool explicit_style,uint16_t style_id,charade_cell8 *out)
{
    charade_cell8 v={0}; uint32_t sid=0,gid=0,cp=0; size_t si=0,gi=0,used=0; bool pooled=false;
    if (!p || !c || !out) return CHARADE_ERR_NULL;
    if (c->continuation) {
        if (c->continuation!=1u || c->width || c->len) return CHARADE_ERR_INVALID_ARGUMENT;
        v.flags=CHARADE_CELL8_CONT;
    } else if (!c->len) {
        if (c->width || !charade_style_equal(c->style,charade_style_new())) return CHARADE_ERR_INVALID_ARGUMENT;
        v.flags=CHARADE_CELL8_TRANSPARENT; *out=v; return CHARADE_OK;
    } else {
        if (!charade_cell_glyph_valid(c)) return CHARADE_ERR_INVALID_ARGUMENT;
        if (charade_utf8_decode(c->text,c->len,&cp,&used)!=CHARADE_OK) return CHARADE_ERR_INVALID_UTF8;
        v.width=c->width;
        if (used==c->len) v.glyph=cp;
        else {
            if (!charade_compact_glyph_find(p,c,&gi,&gid)) return CHARADE_ERR_CAPACITY;
            pooled=true; v.glyph=CHARADE_GLYPH_POOL|gid;
        }
    }
    if (explicit_style) {
        if (style_id>=p->styles_used || !charade_style_equal(c->style,p->styles[style_id]))
            return CHARADE_ERR_INVALID_ARGUMENT;
        sid=style_id;
    } else {
        if (!charade_compact_style_find(p,c->style,&si,&sid)) return CHARADE_ERR_CAPACITY;
        if (!p->style_slots[si]) {
            p->styles[sid]=c->style; p->style_slots[si]=sid+1u; ++p->styles_used;
        }
    }
    if (pooled && !p->glyph_slots[gi]) {
        charade_glyph_entry *g=p->glyphs+gid;
        memset(g,0,sizeof(*g)); memcpy(g->text,c->text,c->len); g->len=c->len; g->width=c->width;
        p->glyph_slots[gi]=gid+1u; ++p->glyphs_used;
    }
    v.style=(uint16_t)sid; *out=v; return CHARADE_OK;
}
static inline charade_status charade_compact_encode(charade_compact *p,const charade_cell *c,charade_cell8 *out)
{return charade_compact_encode_impl(p,c,false,0,out);}
/* Encode using an existing immutable style ID in this pool. Its ANSI fallback
 * must equal c->style. Transparent cells have no style. Same lifetime, storage,
 * aliasing and failure contract as encode; does not acquire a plain style. */
static inline charade_status charade_compact_encode_style(charade_compact *p,const charade_cell *c,uint16_t id,charade_cell8 *out)
{return charade_compact_encode_impl(p,c,true,id,out);}
static inline uint8_t charade_compact_scalar_utf8(uint32_t cp,char *s)
{
    if (cp<=0x7fu) {s[0]=(char)cp;return 1;}
    if (cp<=0x7ffu) {s[0]=(char)(0xc0u|(cp>>6u));s[1]=(char)(0x80u|(cp&63u));return 2;}
    if (cp<=0xffffu) {s[0]=(char)(0xe0u|(cp>>12u));s[1]=(char)(0x80u|((cp>>6u)&63u));s[2]=(char)(0x80u|(cp&63u));return 3;}
    s[0]=(char)(0xf0u|(cp>>18u));s[1]=(char)(0x80u|((cp>>12u)&63u));s[2]=(char)(0x80u|((cp>>6u)&63u));s[3]=(char)(0x80u|(cp&63u));return 4;
}
/* Decode one token from the same immutable pool epoch. Invalid IDs, flags,
 * widths or scalar values are rejected; destination unchanged on error. */
static inline charade_status charade_compact_decode(const charade_compact *p,charade_cell8 v,charade_cell *out)
{
    charade_cell c={0};
    if (!p || !out) return CHARADE_ERR_NULL;
    if (v.flags==CHARADE_CELL8_TRANSPARENT) {
        if (v.glyph || v.style || v.width) return CHARADE_ERR_INVALID_ARGUMENT;
        *out=c; return CHARADE_OK;
    }
    if (v.style>=p->styles_used) return CHARADE_ERR_BOUNDS;
    c.style=p->styles[v.style];
    if (v.flags==CHARADE_CELL8_CONT) {
        if (v.glyph || v.width) return CHARADE_ERR_INVALID_ARGUMENT;
        c.continuation=1;
    } else {
        if (v.flags || v.width<1u || v.width>2u) return CHARADE_ERR_INVALID_ARGUMENT;
        c.width=v.width;
        if (v.glyph&CHARADE_GLYPH_POOL) {
            uint32_t id=v.glyph&~CHARADE_GLYPH_POOL;
            if (id>=p->glyphs_used) return CHARADE_ERR_BOUNDS;
            const charade_glyph_entry *g=p->glyphs+id;
            if (v.width!=g->width) return CHARADE_ERR_INVALID_ARGUMENT;
            c.len=g->len; memcpy(c.text,g->text,g->len);
        } else {
            if (v.glyph>0x10ffffu || (v.glyph>=0xd800u && v.glyph<=0xdfffu) ||
                charade_codepoint_width(v.glyph)!=v.width) return CHARADE_ERR_INVALID_ARGUMENT;
            c.len=charade_compact_scalar_utf8(v.glyph,c.text);
        }
    }
    *out=c; return CHARADE_OK;
}
/* Restricted 4-byte codec: 19-bit scalar or pool ID, one tag, ten style bits,
 * two metadata bits. Values outside this envelope fail; no silent truncation.
 * The 8-byte input must already be a valid token in its pool epoch. */
static inline charade_status charade_cell4_pack(charade_cell8 v,uint32_t *out)
{
    uint32_t g=v.glyph,meta;
    if (!out) return CHARADE_ERR_NULL;
    if (v.style>=1024u || (g&~CHARADE_GLYPH_POOL)>=0x80000u) return CHARADE_ERR_CAPACITY;
    if (v.flags==CHARADE_CELL8_CONT && !v.width && !g) meta=2;
    else if (v.flags==CHARADE_CELL8_TRANSPARENT && !v.width && !g && !v.style) meta=3;
    else if (!v.flags && (v.width==1u || v.width==2u)) meta=v.width-1u;
    else return CHARADE_ERR_INVALID_ARGUMENT;
    g=(g&~CHARADE_GLYPH_POOL)|((g&CHARADE_GLYPH_POOL)?0x80000u:0u);
    *out=g|((uint32_t)v.style<<20u)|(meta<<30u); return CHARADE_OK;
}
/* Unpack storage bits; call compact_decode for checked semantic decoding. */
static inline charade_cell8 charade_cell4_unpack(uint32_t v)
{
    unsigned meta=v>>30u;
    return (charade_cell8){(v&0x7ffffu)|((v&0x80000u)?CHARADE_GLYPH_POOL:0u),
        (uint16_t)((v>>20u)&1023u),(uint8_t)(meta<2u?meta+1u:0u),
        (uint8_t)(meta==2u?CHARADE_CELL8_CONT:meta==3u?CHARADE_CELL8_TRANSPARENT:0u)};
}
/* 16-byte candidate: up to eight bytes inline, longer clusters pooled.
 * Style field leaves room for a future wider table; current shared pool still
 * uses 16-bit style IDs. Native in-memory format, never a wire representation. */
enum { CHARADE_CELL16_POOLED=4 };
typedef struct charade_cell16 {
    char text[8];
    uint32_t style;
    uint8_t len,width,flags,reserved;
} charade_cell16;
_Static_assert(sizeof(charade_cell16)==16u,"inline compact cell ABI");

/* Same ownership/epoch and error guarantees as compact_encode. Short
 * graphemes bypass glyph interning entirely. Long graphemes use the 8-byte
 * codec's existing validated pool insertion. */
static inline charade_status charade_compact_encode16(charade_compact *p,const charade_cell *c,charade_cell16 *out)
{
    charade_cell16 v={0};
    if (!p || !c || !out) return CHARADE_ERR_NULL;
    if (!c->len || c->continuation || c->len>sizeof v.text) {
        charade_cell8 t; charade_status st=charade_compact_encode(p,c,&t);
        if (st!=CHARADE_OK) return st;
        v.style=t.style;v.width=t.width;v.flags=t.flags;
        if (c->len) {
            v.flags=CHARADE_CELL16_POOLED;v.len=c->len;
            memcpy(v.text,&t.glyph,sizeof t.glyph);
        }
    } else {
        size_t slot;uint32_t id;
        if (!charade_cell_glyph_valid(c)) return CHARADE_ERR_INVALID_ARGUMENT;
        if (!charade_compact_style_find(p,c->style,&slot,&id)) return CHARADE_ERR_CAPACITY;
        if (!p->style_slots[slot]) {p->styles[id]=c->style;p->style_slots[slot]=id+1u;++p->styles_used;}
        v.style=id;v.width=c->width;v.len=c->len;memcpy(v.text,c->text,c->len);
    }
    *out=v;return CHARADE_OK;
}
static inline charade_status charade_compact_decode16(const charade_compact *p,charade_cell16 v,charade_cell *out)
{
    charade_cell c={0};
    if (!p || !out) return CHARADE_ERR_NULL;
    if (v.reserved || v.style>UINT16_MAX) return CHARADE_ERR_INVALID_ARGUMENT;
    if (v.flags==CHARADE_CELL16_POOLED) {
        uint32_t token;memcpy(&token,v.text,sizeof token);
        if (!(token&CHARADE_GLYPH_POOL) || v.len<=sizeof v.text) return CHARADE_ERR_INVALID_ARGUMENT;
        charade_status st=charade_compact_decode(p,(charade_cell8){token,(uint16_t)v.style,v.width,0},&c);
        if (st!=CHARADE_OK) return st;
        if (v.len!=c.len) return CHARADE_ERR_INVALID_ARGUMENT;
    } else if (v.flags || !v.len) {
        if (v.len || !v.flags) return CHARADE_ERR_INVALID_ARGUMENT;
        return charade_compact_decode(p,(charade_cell8){0,(uint16_t)v.style,v.width,v.flags},out);
    } else {
        if (v.len>sizeof v.text || v.style>=p->styles_used) return CHARADE_ERR_INVALID_ARGUMENT;
        c.len=v.len;c.width=v.width;c.style=p->styles[v.style];memcpy(c.text,v.text,v.len);
        if (!charade_cell_glyph_valid(&c)) return CHARADE_ERR_INVALID_ARGUMENT;
    }
    *out=c;return CHARADE_OK;
}
/* Native 8-byte canvas. Backing storage
 * and pool must be disjoint and outlive canvas. All writes via API or equivalent
 * canonical invariant-preserving operations. Same-thread; no hidden allocation. */
typedef struct charade_compact_canvas {
    charade_cell8 *cells;
    charade_compact *pool;
    uint32_t width,height,stride;
    uint32_t backing_x,backing_y,backing_width,backing_height;
    charade_damage *damage;
} charade_compact_canvas;

/* Bind and initialize to transparent cells; padding is untouched. */
static inline charade_status charade_compact_canvas_init(charade_compact_canvas *cv,
    charade_compact *pool,charade_cell8 *cells,size_t cap,uint32_t w,uint32_t h,uint32_t stride)
{
    if (!cv || !pool || (w&&h&&!cells)) return CHARADE_ERR_NULL;
    if (!stride) stride=w;
    if (stride<w) return CHARADE_ERR_INVALID_ARGUMENT;
    if (h && ((size_t)stride>SIZE_MAX/sizeof(*cells)/h || (w&&(size_t)stride*h>cap))) return CHARADE_ERR_CAPACITY;
    *cv=(charade_compact_canvas){cells,pool,w,h,stride,0,0,w,h,NULL};
    if (w) for(uint32_t y=0;y<h;++y)for(uint32_t x=0;x<w;++x)
        cells[(size_t)y*stride+x]=(charade_cell8){0,0,0,CHARADE_CELL8_TRANSPARENT};
    return CHARADE_OK;
}
/* Root binding mirrors the inline canvas contract. Discard existing views
 * before rebinding; direct writes require explicit marking. */
static inline charade_status charade_compact_canvas_bind_damage(charade_compact_canvas *cv,charade_damage *d)
{
    if (!cv) return CHARADE_ERR_NULL;
    if (cv->backing_x || cv->backing_y || cv->width!=cv->backing_width || cv->height!=cv->backing_height)
        return CHARADE_ERR_INVALID_ARGUMENT;
    if (d && (d->width!=cv->width || d->height!=cv->height)) return CHARADE_ERR_INVALID_ARGUMENT;
    cv->damage=d;
    if (d) (void)charade_damage_mark(d,0,0,cv->width,cv->height);
    return CHARADE_OK;
}
/* Shared clip, same pool/stride/map. Parent storage and pool outlive view. */
static inline charade_status charade_compact_canvas_window(charade_compact_canvas *out,
    const charade_compact_canvas *parent,charade_rect r)
{
    if (!out || !parent) return CHARADE_ERR_NULL;
    if (r.x>parent->width || r.y>parent->height || r.w>parent->width-r.x || r.h>parent->height-r.y)
        return CHARADE_ERR_BOUNDS;
    charade_compact_canvas v=*parent;
    v.cells=r.w&&r.h?parent->cells+(size_t)r.y*parent->stride+r.x:NULL;
    v.width=r.w;v.height=r.h;v.backing_x+=r.x;v.backing_y+=r.y;
    *out=v;return CHARADE_OK;
}
static inline void charade_compact_canvas_mark(charade_compact_canvas *cv,uint32_t x,uint32_t y,uint32_t w,uint32_t h)
{ if (cv->damage) (void)charade_damage_mark_wide(cv->damage,cv->backing_x+x,cv->backing_y+y,w,h); }
/* Validate token without constructing an inline cell. Pool entries are immutable
 * and validated on insertion; pool descriptors/arrays are not public mutation APIs. */
static inline bool charade_compact_token_valid(const charade_compact *p,charade_cell8 v)
{
    if (v.flags==CHARADE_CELL8_TRANSPARENT) return !v.glyph && !v.style && !v.width;
    if (v.style>=p->styles_used) return false;
    if (v.flags==CHARADE_CELL8_CONT) return !v.glyph && !v.width;
    if (v.flags || v.width<1u || v.width>2u) return false;
    if (v.glyph&CHARADE_GLYPH_POOL) {
        uint32_t id=v.glyph&~CHARADE_GLYPH_POOL;
        return id<p->glyphs_used && p->glyphs[id].width==v.width;
    }
    if (v.glyph>=0x20u && v.glyph<=0x7eu) return v.width==1u;
    return v.glyph<=0x10ffffu && !(v.glyph>=0xd800u && v.glyph<=0xdfffu) &&
        charade_codepoint_width(v.glyph)==v.width;
}
static inline void charade_compact_canvas_repair(charade_compact_canvas *cv,charade_cell8 *row,uint32_t x,charade_cell8 blank)
{
    if (row[x].flags==CHARADE_CELL8_CONT && cv->backing_x+x) *(row+x-1)=blank;
    else if (row[x].width==2u && cv->backing_x+x+1u<cv->backing_width) row[x+1u]=blank;
}
/* Place an already interned glyph or transparent token from the same epoch.
 * Checked token, no interning; clipped placements no-op (like inline canvas).
 * Continuations are constructed internally, never directly placed. */
static inline charade_status charade_compact_canvas_put_token(charade_compact_canvas *cv,uint32_t x,uint32_t y,charade_cell8 token)
{
    if (!cv) return CHARADE_ERR_NULL;
    if (x>=cv->width || y>=cv->height) return CHARADE_OK;
    if (token.flags==CHARADE_CELL8_CONT || !charade_compact_token_valid(cv->pool,token)) return CHARADE_ERR_INVALID_ARGUMENT;
    if (token.width==2u && x+1u>=cv->width) return CHARADE_OK;
    charade_cell8 *row=cv->cells+(size_t)y*cv->stride;
    charade_cell8 blank=token.flags==CHARADE_CELL8_TRANSPARENT?token:(charade_cell8){' ',token.style,1,0};
    charade_compact_canvas_mark(cv,x,y,token.width==2u?2u:1u,1u);
    charade_compact_canvas_repair(cv,row,x,blank);
    if (token.width==2u) charade_compact_canvas_repair(cv,row,x+1u,blank);
    row[x]=token;
    if (token.width==2u) row[x+1u]=(charade_cell8){0,token.style,0,CHARADE_CELL8_CONT};
    return CHARADE_OK;
}
/* Checked conversion of one inline glyph followed by native placement. Pool
 * may acquire new entries; no allocations. For cached styles/glyphs use put_token. */
static inline charade_status charade_compact_canvas_put(charade_compact_canvas *cv,uint32_t x,uint32_t y,const charade_cell *cell)
{
    charade_cell8 v;charade_status st;
    if (!cv || !cell) return CHARADE_ERR_NULL;
    if (x>=cv->width || y>=cv->height) return CHARADE_OK;
    if (cell->continuation) return CHARADE_ERR_INVALID_ARGUMENT;
    st=charade_compact_encode(cv->pool,cell,&v);
    return st==CHARADE_OK?charade_compact_canvas_put_token(cv,x,y,v):st;
}
/* Fill clipped rectangle with a cached token. Odd wide-fill tail is a
 * narrow space with the same style. Transparent fill erases wide partners. */
static inline charade_status charade_compact_canvas_fill(charade_compact_canvas *cv,charade_rect r,charade_cell8 token)
{
    if (!cv) return CHARADE_ERR_NULL;
    if (token.flags==CHARADE_CELL8_CONT || !charade_compact_token_valid(cv->pool,token)) return CHARADE_ERR_INVALID_ARGUMENT;
    if (r.x>=cv->width || r.y>=cv->height || !r.w || !r.h) return CHARADE_OK;
    uint32_t w=r.w<cv->width-r.x?r.w:cv->width-r.x,h=r.h<cv->height-r.y?r.h:cv->height-r.y;
    charade_cell8 blank=token.flags==CHARADE_CELL8_TRANSPARENT?token:(charade_cell8){' ',token.style,1,0};
    charade_compact_canvas_mark(cv,r.x,r.y,w,h);
    for (uint32_t y=r.y;y<r.y+h;++y) {
        charade_cell8 *row=cv->cells+(size_t)y*cv->stride;
        charade_compact_canvas_repair(cv,row,r.x,blank);
        if (w>1u) charade_compact_canvas_repair(cv,row,r.x+w-1u,blank);
        row+=r.x;
        uint32_t n=token.width==2u?w&~UINT32_C(1):w,done=0;
        if (n) {
            row[0]=token;done=1;
            if (token.width==2u) {row[1]=(charade_cell8){0,token.style,0,CHARADE_CELL8_CONT};done=2;}
            while (done<n) {uint32_t add=n-done<done?n-done:done;memcpy(row+done,row,(size_t)add*sizeof(*row));done+=add;}
        }
        if (n!=w) row[n]=blank;
    }
    return CHARADE_OK;
}
/* Clear to a narrow token or transparency, including view-boundary repair.
 * Like the inline clear, preserve the old style of repaired outside partners. */
static inline charade_status charade_compact_canvas_clear(charade_compact_canvas *cv,charade_cell8 token)
{
    if (!cv) return CHARADE_ERR_NULL;
    if (token.width==2u || token.flags==CHARADE_CELL8_CONT || !charade_compact_token_valid(cv->pool,token)) return CHARADE_ERR_INVALID_ARGUMENT;
    charade_compact_canvas_mark(cv,0,0,cv->width,cv->height);
    if (cv->width) for (uint32_t y=0;y<cv->height;++y) {
        charade_cell8 *row=cv->cells+(size_t)y*cv->stride;
        if (cv->backing_x && row[0].flags==CHARADE_CELL8_CONT)
            row[-1]=(charade_cell8){' ',row[-1].style,1,0};
        if (cv->backing_x+cv->width<cv->backing_width && row[cv->width-1u].width==2u)
            row[cv->width]=(charade_cell8){' ',row[cv->width].style,1,0};
        row[0]=token;uint32_t done=1;
        while (done<cv->width) {uint32_t add=cv->width-done<done?cv->width-done:done;memcpy(row+done,row,(size_t)add*sizeof(*row));done+=add;}
    }
    return CHARADE_OK;
}
/* Overlay a disjoint source view in the same pool epoch; transparent and
 * clipped wide halves are skipped. Invalid source may leave a marked prefix.
 * Layers can be composed in caller-selected back-to-front order. */
static inline charade_status charade_compact_canvas_blit(charade_compact_canvas *dst,
    const charade_compact_canvas *src,uint32_t x,uint32_t y)
{
    if (!dst || !src) return CHARADE_ERR_NULL;
    if (dst->pool!=src->pool) return CHARADE_ERR_INVALID_ARGUMENT;
    if (x>=dst->width || y>=dst->height) return CHARADE_OK;
    uint32_t w=src->width<dst->width-x?src->width:dst->width-x,h=src->height<dst->height-y?src->height:dst->height-y;
    if (!w) return CHARADE_OK;
    for (uint32_t yy=0;yy<h;++yy) {
        const charade_cell8 *row=src->cells+(size_t)yy*src->stride;
        for (uint32_t xx=0;xx<w;) {
            charade_cell8 t=row[xx];
            if (!charade_compact_token_valid(src->pool,t)) return CHARADE_ERR_INVALID_ARGUMENT;
            if (t.flags || (t.width==2u && xx+1u>=w)) {++xx;continue;}
            if (t.width==2u && (row[xx+1u].flags!=CHARADE_CELL8_CONT || row[xx+1u].style!=t.style ||
                 !charade_compact_token_valid(src->pool,row[xx+1u]))) return CHARADE_ERR_INVALID_ARGUMENT;
            charade_status st=charade_compact_canvas_put_token(dst,x+xx,y+yy,t);
            if (st!=CHARADE_OK) return st;
            xx+=t.width;
        }
    }
    return CHARADE_OK;
}
/* Overlay a layer with signed destination origin; clipped wide halves are
 * skipped. Source and destination backing storage must be disjoint. */
static inline charade_status charade_compact_canvas_overlay(charade_compact_canvas *dst,
    const charade_compact_canvas *src,int32_t x,int32_t y)
{
    if (!dst || !src) return CHARADE_ERR_NULL;
    int64_t left=x,top=y,right=left+src->width,bottom=top+src->height;
    if (right<=0 || bottom<=0 || left>=dst->width || top>=dst->height) return CHARADE_OK;
    uint32_t sx=left<0?(uint32_t)-left:0,sy=top<0?(uint32_t)-top:0;
    charade_compact_canvas view;
    charade_status st=charade_compact_canvas_window(&view,src,(charade_rect){sx,sy,src->width-sx,src->height-sy});
    if (st!=CHARADE_OK) return st;
    return charade_compact_canvas_blit(dst,&view,left<0?0u:(uint32_t)left,top<0?0u:(uint32_t)top);
}
/* Stage migration of live tokens to a DIFFERENT initialized pool epoch.
 * Arrays and pools disjoint; destination count >= n. On failure, old epoch
 * remains untouched, destination and new pool may contain a prefix. Caller
 * publishes new epoch only after migrating every live grid/cache/snapshot,
 * then retires old pool. No allocation or implicit recycling. */
static inline charade_status charade_compact_migrate(const charade_compact *old,
    charade_compact *next,const charade_cell8 *src,charade_cell8 *dst,size_t n,size_t cap)
{
    if (!old || !next || (n&&(!src||!dst))) return CHARADE_ERR_NULL;
    if (old==next || (n&&src==dst)) return CHARADE_ERR_INVALID_ARGUMENT;
    /* Base-only migration cannot preserve rich style identity. */
    if (old->variant_count) return CHARADE_ERR_UNSUPPORTED;
    if (n>cap || n>SIZE_MAX/sizeof(*src)) return CHARADE_ERR_CAPACITY;
    for (size_t i=0;i<n;++i) {
        charade_cell c;
        charade_status st=charade_compact_decode(old,src[i],&c);
        if (st!=CHARADE_OK) return st;
        st=charade_compact_encode(next,&c,dst+i);
        if (st!=CHARADE_OK) return st;
    }
    return CHARADE_OK;
}
/* Decode into a disjoint, full inline canvas for the existing renderer.
 * Dimensions must match; no shared-window destination. Source must satisfy
 * pair invariant. May write a prefix on invalid input; not a wire decoder. */
static inline charade_status charade_compact_canvas_expand(const charade_compact_canvas *cv,charade_canvas *dst)
{
    if (!cv || !dst) return CHARADE_ERR_NULL;
    if (cv->width!=dst->width || cv->height!=dst->height || cv->backing_x || cv->backing_y || cv->backing_width!=cv->width || cv->backing_height!=cv->height || dst->backing_x || dst->backing_y || dst->backing_width!=dst->width || dst->backing_height!=dst->height) return CHARADE_ERR_INVALID_ARGUMENT;
    if (dst->damage) (void)charade_damage_mark(dst->damage,0,0,dst->width,dst->height);
    if(cv->width)for(uint32_t y=0;y<cv->height;++y)for(uint32_t x=0;x<cv->width;++x){
        charade_status st=charade_compact_decode(cv->pool,cv->cells[(size_t)y*cv->stride+x],dst->cells+(size_t)y*dst->stride+x);if(st!=CHARADE_OK)return st;}
    return CHARADE_OK;
}
#endif
