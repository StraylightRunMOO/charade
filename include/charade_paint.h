/* SPDX-License-Identifier: MIT
 * Compact-first backend-neutral drawing facade. Borrowed root descriptors,
 * pool, storage and damage map must outlive paint views. Coordinates are
 * absolute in the supplied canvas's local coordinate system. Same-thread,
 * no reentry; no allocations. Direct writes, not a retained scene compositor.
 */
#ifndef CHARADE_PAINT_H_INCLUDED
#define CHARADE_PAINT_H_INCLUDED
#include "charade_compact_screen.h"
#include "charade_layout.h"

typedef enum charade_paint_backend {CHARADE_PAINT_COMPACT,CHARADE_PAINT_INLINE} charade_paint_backend;
typedef struct charade_paint {
    charade_paint_backend backend;
    union {charade_compact_canvas *compact;charade_canvas *reference;} canvas;
    charade_rect clip;
} charade_paint;
/* Preferred initialization for new applications; compact is the default
 * facade backend. Existing inline APIs retain their types and semantics. */
static inline charade_status charade_paint_init(charade_paint *p,charade_compact_canvas *cv)
{if(!p||!cv)return CHARADE_ERR_NULL;*p=(charade_paint){CHARADE_PAINT_COMPACT,{.compact=cv},{0,0,cv->width,cv->height}};return CHARADE_OK;}
/* Explicit reference backend for tests or legacy applications. */
static inline charade_status charade_paint_init_inline(charade_paint *p,charade_canvas *cv)
{if(!p||!cv)return CHARADE_ERR_NULL;*p=(charade_paint){CHARADE_PAINT_INLINE,{.reference=cv},{0,0,cv->width,cv->height}};return CHARADE_OK;}
/* Logical width, not the clipping width; stable for partially obscured widgets. */
static inline uint32_t charade_paint_width(const charade_paint *p)
{return p->backend==CHARADE_PAINT_COMPACT?p->canvas.compact->width:p->canvas.reference->width;}
static inline uint32_t charade_paint_height(const charade_paint *p)
{return p->backend==CHARADE_PAINT_COMPACT?p->canvas.compact->height:p->canvas.reference->height;}
/* Intersect clips without changing the coordinate origin; self-alias allowed. */
static inline charade_status charade_paint_clip(charade_paint *out,const charade_paint *p,charade_rect clip)
{if(!out||!p)return CHARADE_ERR_NULL;charade_paint v=*p;v.clip=charade_layout_intersect(clip,p->clip);*out=v;return CHARADE_OK;}
/* Fill intersection of rectangle and clip; wide patterns start at clipped
 * origin. Wide-glyph repair may write one adjacent cell beyond the clip. */
static inline charade_status charade_paint_fill(charade_paint *p,charade_rect r,const char *g,size_t len,charade_style style)
{
    if(!p||(!g&&len))return CHARADE_ERR_NULL;
    r=charade_layout_intersect(r,p->clip);if(!r.w||!r.h)return CHARADE_OK;
    if(p->backend==CHARADE_PAINT_INLINE)return charade_canvas_fill(p->canvas.reference,r,g,len,style);
    if(p->backend!=CHARADE_PAINT_COMPACT)return CHARADE_ERR_INVALID_ARGUMENT;
    charade_cell c;charade_status st=charade_cell_make(&c,g,len,style);if(st==CHARADE_AGAIN)return CHARADE_OK;if(st!=CHARADE_OK)return st;
    charade_cell8 token;st=charade_compact_encode(p->canvas.compact->pool,&c,&token);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_fill(p->canvas.compact,r,token);
}
/* Place one printable grapheme; clipped glyphs are skipped as units. */
static inline charade_status charade_paint_put(charade_paint *p,uint32_t x,uint32_t y,const char *g,size_t len,charade_style style)
{
    if(!p||(!g&&len))return CHARADE_ERR_NULL;
    charade_rect r=p->clip;if(x<r.x||y<r.y||x-r.x>=r.w||y-r.y>=r.h)return CHARADE_OK;
    if(p->backend==CHARADE_PAINT_INLINE&&charade_layout_rect_equal(r,(charade_rect){0,0,charade_paint_width(p),charade_paint_height(p)}))return charade_canvas_put(p->canvas.reference,x,y,g,len,style);
    charade_cell c;charade_status st=charade_cell_make(&c,g,len,style);if(st==CHARADE_AGAIN)return CHARADE_OK;if(st!=CHARADE_OK)return st;
    if(c.width>r.w-(x-r.x))return CHARADE_OK;
    if(p->backend==CHARADE_PAINT_INLINE)return charade_canvas_put(p->canvas.reference,x,y,c.text,c.len,style);
    if(p->backend!=CHARADE_PAINT_COMPACT)return CHARADE_ERR_INVALID_ARGUMENT;
    return charade_compact_canvas_put(p->canvas.compact,x,y,&c);
}
/* Draw text with newline/CRLF and origin-relative 4-column tabs. No wrapping;
 * logical positions preserved through clipping. On capacity/error earlier
 * glyphs may already be painted. next_x only written on success. */
static inline charade_status charade_paint_text(charade_paint *p,uint32_t x,uint32_t y,const char *text,size_t len,charade_style style,uint32_t *next_x)
{
    if(!p||(!text&&len))return CHARADE_ERR_NULL;
    if(p->backend==CHARADE_PAINT_INLINE&&charade_layout_rect_equal(p->clip,(charade_rect){0,0,charade_paint_width(p),charade_paint_height(p)}))return charade_canvas_draw_text(p->canvas.reference,x,y,text,len,style,next_x);
    uint32_t origin=x;size_t off=0;
    while(off<len&&(uint64_t)y<(uint64_t)p->clip.y+p->clip.h){
        if(text[off]=='\r'||text[off]=='\n'){if(text[off++]=='\r'&&off<len&&text[off]=='\n')++off;if(y==UINT32_MAX)break;++y;x=origin;continue;}
        if(text[off]=='\t'){unsigned n=4u-(x-origin)%4u;++off;while(n--){charade_status st=charade_paint_put(p,x,y," ",1,style);if(st!=CHARADE_OK)return st;if(x<UINT32_MAX)++x;}continue;}
        charade_cluster c;charade_status st=charade_grapheme_next(text,len,off,&c);if(st!=CHARADE_OK)return st;
        if(c.width>0){st=charade_paint_put(p,x,y,text+off,c.len,style);if(st!=CHARADE_OK)return st;x=charade_layout_sat((uint64_t)x+(uint32_t)c.width);}off+=c.len;
    }if(next_x)*next_x=x;return CHARADE_OK;
}
#endif
