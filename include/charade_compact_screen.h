/* SPDX-License-Identifier: MIT
 * Native 8-byte retained ANSI screen. Caller-owned grids, pool, damage map
 * and output; all disjoint and alive until shutdown. Single-threaded, exclusive
 * sink, no reentry. No full inline framebuffer or conversion pass.
 */
#ifndef CHARADE_COMPACT_SCREEN_H_INCLUDED
#define CHARADE_COMPACT_SCREEN_H_INCLUDED
#include "charade_compact.h"

typedef struct charade_compact_screen {
    charade_compact_canvas front,back;
    /* ANSI/cursor/I/O state shared with inline backend; no inline backing cells.
     * Do not pass this member to inline canvas/present/resize APIs. */
    charade_screen terminal;
} charade_compact_screen;

/* Initializes both grids to default spaces, binds optional damage map to back.
 * Stride/capacities in cells. All argument checks precede writes; pool must have
 * room for default style (or contain it already). No partial initialization on
 * checked error. Front/back arrays must be disjoint, not just distinct. */
static inline charade_status charade_compact_screen_init(charade_compact_screen *s,charade_compact *pool,
    charade_cell8 *front,size_t fc,charade_cell8 *back,size_t bc,uint32_t w,uint32_t h,uint32_t stride,
    charade_damage *damage,char *output,size_t cap,charade_caps caps,charade_write_fn write,void *ctx)
{
    if (!s || !pool || (w&&h&&(!front||!back)) || (cap&&!output)) return CHARADE_ERR_NULL;
    if (!stride) stride=w;
    if (stride<w || (w&&h&&front==back) || (damage&&(damage->width!=w||damage->height!=h))) return CHARADE_ERR_INVALID_ARGUMENT;
    if (h && ((size_t)stride>SIZE_MAX/sizeof(*front)/h || (w&&((size_t)stride*h>fc || (size_t)stride*h>bc)))) return CHARADE_ERR_CAPACITY;
    charade_cell blank={0};blank.text[0]=' ';blank.len=blank.width=1;blank.style=charade_style_new();
    charade_cell8 token;charade_status st=charade_compact_encode(pool,&blank,&token);
    if (st!=CHARADE_OK) return st;
    memset(s,0,sizeof(*s));
    (void)charade_compact_canvas_init(&s->front,pool,front,fc,w,h,stride);
    (void)charade_compact_canvas_init(&s->back,pool,back,bc,w,h,stride);
    (void)charade_compact_canvas_clear(&s->front,token);
    (void)charade_compact_canvas_clear(&s->back,token);
    (void)charade_compact_canvas_bind_damage(&s->back,damage);
    s->terminal.back.width=w;s->terminal.back.height=h;s->terminal.caps=caps;
    s->terminal.output=output;s->terminal.output_cap=cap;s->terminal.write=write;s->terminal.write_ctx=ctx;
    s->terminal.retained=true;
    return CHARADE_OK;
}
static inline charade_status charade_compact_screen_set_cursor(charade_compact_screen *s,uint32_t x,uint32_t y,bool visible,charade_cursor_shape shape)
{ return s?charade_screen_set_cursor(&s->terminal,x,y,visible,shape):CHARADE_ERR_NULL; }
static inline charade_status charade_compact_screen_invalidate(charade_compact_screen *s)
{ return s?charade_screen_invalidate(&s->terminal):CHARADE_ERR_NULL; }
/* Host must reset the uncertain stream before acknowledging recovery. */
static inline charade_status charade_compact_screen_recover(charade_compact_screen *s)
{ return s?charade_screen_recover(&s->terminal):CHARADE_ERR_NULL; }
static inline charade_status charade_compact_screen_shutdown(charade_compact_screen *s)
{ return s?charade_screen_shutdown(&s->terminal):CHARADE_ERR_NULL; }

/* Rebind grids/map transactionally, clearing both to default spaces. Old
 * views invalidated on success; terminal mode state retained, cursor hidden
 * if outside new extent. New backing arrays must be mutually disjoint. */
static inline charade_status charade_compact_screen_resize(charade_compact_screen *s,
    charade_cell8 *front,size_t fc,charade_cell8 *back,size_t bc,uint32_t w,uint32_t h,uint32_t stride,charade_damage *d)
{
    if (!s) return CHARADE_ERR_NULL;
    charade_compact_screen next;
    charade_screen *t=&s->terminal;
    charade_status st=charade_compact_screen_init(&next,s->back.pool,front,fc,back,bc,w,h,stride,d,t->output,t->output_cap,t->caps,t->write,t->write_ctx);
    if (st!=CHARADE_OK) return st;
    next.terminal=*t;
    next.terminal.back.width=w;next.terminal.back.height=h;next.terminal.front_valid=false;
    if (t->cursor_x>=w || t->cursor_y>=h) next.terminal.cursor_visible=false;
    *s=next;return CHARADE_OK;
}

static inline bool charade_compact_run_valid(const charade_compact *p,const charade_cell8 *row,uint32_t w,uint32_t a,uint32_t e)
{
    for (uint32_t x=a;x<e;++x) {
        charade_cell8 c=row[x];
        if (!charade_compact_token_valid(p,c) || c.flags==CHARADE_CELL8_TRANSPARENT) return false;
        if (c.flags==CHARADE_CELL8_CONT) {
            if (!x || row[x-1u].flags || row[x-1u].width!=2u || row[x-1u].style!=c.style) return false;
        } else if (c.width==2u) {
            if (x+1u>=w || row[x+1u].flags!=CHARADE_CELL8_CONT || row[x+1u].style!=c.style || row[x+1u].glyph || row[x+1u].width) return false;
        }
    }
    return true;
}
static inline bool charade_compact_run(const charade_damage *d,uint32_t w,uint32_t y,uint32_t start,uint32_t *a,uint32_t *e)
{
    if (start>=w) return false;
    if (d) return charade_damage_next_run(d,y,start,a,e);
    *a=start;*e=w;return true;
}
static inline uint32_t charade_compact_row(const charade_damage *d,uint32_t y)
{ return d?charade_damage_next_row(d,y):y; }
static inline bool charade_compact_cell_equal(charade_cell8 a,charade_cell8 b)
{ return a.glyph==b.glyph && a.style==b.style && a.width==b.width && a.flags==b.flags; }
/* Present checked compact tokens directly. full=true forces a full scan;
 * otherwise all changed cells (including repairs) must be marked. A bound
 * map is consumed on success even for full comparison. Output capacity and
 * validation errors leave snapshot and map unchanged; sink error poisons
 * stream until host recovery. No buffer swaps. */
static inline charade_status charade_compact_screen_present_ex(charade_compact_screen *s,bool full)
{
    if (!s) return CHARADE_ERR_NULL;
    charade_screen *t=&s->terminal;
    if (t->stream_uncertain) return CHARADE_ERR_STATE;
    charade_compact_canvas *back=&s->back,*front=&s->front;
    const charade_compact *p=back->pool;
    charade_damage *map=back->damage;
    const charade_damage *d=map;
    uint32_t w=back->width,h=back->height;
    bool identical=t->front_valid&&t->modes_initialized;
    if (!identical || full || (d&&charade_damage_dense(d))) d=NULL;
    for (uint32_t y=charade_compact_row(d,0);w&&y<h;y=charade_compact_row(d,y+1u)) {
        const charade_cell8 *b=back->cells+(size_t)y*back->stride,*f=front->cells+(size_t)y*front->stride;
        uint32_t a=0,e=0;
        while (charade_compact_run(d,w,y,e,&a,&e)) {
            if (!charade_compact_run_valid(p,b,w,a,e)) return CHARADE_ERR_INVALID_ARGUMENT;
            if (t->front_valid && memcmp(b+a,f+a,(size_t)(e-a)*sizeof(*b))) {
                identical=false;
                if (!charade_compact_run_valid(p,f,w,a,e)) return CHARADE_ERR_INVALID_ARGUMENT;
            }
        }
    }
    if (identical && t->cursor_requested==t->presented_cursor_requested &&
        (!t->cursor_requested || (t->cursor_visible==t->presented_cursor_visible &&
         (!t->cursor_visible || (t->cursor_x==t->presented_cursor_x && t->cursor_y==t->presented_cursor_y && t->cursor_shape==t->presented_cursor_shape))))) {
        if (t->output_cap) t->output[0]='\0';
        ++t->frame;t->changed_cells=0;
        if (map) charade_damage_clear(map);
        return CHARADE_OK;
    }
    charade_out out;charade_out_init(&out,t->output,t->output_cap);
    if (!t->modes_initialized) {
        charade_out_write(&out,"\033[?25l",6u);
        if (t->caps.alternate_screen) charade_out_write(&out,"\033[?1049h",8u);
        if (t->caps.bracketed_paste) charade_out_write(&out,"\033[?2004h",8u);
        if (t->caps.mouse) charade_out_write(&out,"\033[?1002h\033[?1006h",16u);
    }
    if (!t->front_valid) charade_out_write(&out,"\033[0m\033[H\033[2J",11u);
    charade_style current=charade_style_new();uint64_t changed=0;
    for (uint32_t y=charade_compact_row(d,0);w&&y<h&&out.error==CHARADE_OK;y=charade_compact_row(d,y+1u)) {
        const charade_cell8 *b=back->cells+(size_t)y*back->stride,*f=front->cells+(size_t)y*front->stride;
        uint32_t x=0,limit=0;
        while (charade_compact_run(d,w,y,limit,&x,&limit)) {
            if (t->front_valid && !memcmp(b+x,f+x,(size_t)(limit-x)*sizeof(*b))) continue;
            while (x<limit) {
                if ((t->front_valid&&charade_compact_cell_equal(b[x],f[x])) || b[x].flags==CHARADE_CELL8_CONT) {++x;continue;}
                charade_out_format(&out,"\033[%u;%uH",(unsigned)y+1u,(unsigned)x+1u);
                uint16_t style=b[x].style;
                charade_sgr_transition(&out,current,p->styles[style],t->caps.color);current=p->styles[style];
                uint32_t end=x;
                while (end<limit) {
                    charade_cell8 c=b[end];
                    if (end!=x&&t->front_valid&&charade_compact_cell_equal(c,f[end])) break;
                    if (c.flags==CHARADE_CELL8_CONT) {++end;continue;}
                    if (c.style!=style) break;
                    if (c.glyph&CHARADE_GLYPH_POOL) {
                        const charade_glyph_entry *g=p->glyphs+(c.glyph&~CHARADE_GLYPH_POOL);
                        charade_out_write(&out,g->text,g->len);
                    } else {char text[4];uint8_t len=charade_compact_scalar_utf8(c.glyph,text);charade_out_write(&out,text,len);}
                    ++changed;end+=c.width;
                }
                x=end;
            }
        }
    }
    charade_sgr(&out,charade_style_new(),t->caps.color);
    if (t->cursor_requested&&t->cursor_visible) {
        charade_out_format(&out,"\033[%u q",(unsigned)t->cursor_shape);
        charade_out_format(&out,"\033[%u;%uH",(unsigned)t->cursor_y+1u,(unsigned)t->cursor_x+1u);
        charade_out_write(&out,"\033[?25h",6u);
    } else if (t->cursor_requested) charade_out_write(&out,"\033[?25l",6u);
    else charade_out_write(&out,"\033[?25h",6u);
    charade_status st=charade_out_finish(&out);
    if (st!=CHARADE_OK) return st;
    if (t->write&&out.len) {
        st=t->write(t->write_ctx,t->output,out.len);
        if (st!=CHARADE_OK) {t->front_valid=false;t->stream_uncertain=true;return st;}
    }
    for (uint32_t y=charade_compact_row(d,0);w&&y<h;y=charade_compact_row(d,y+1u)) {
        uint32_t a=0,e=0;
        while (charade_compact_run(d,w,y,e,&a,&e))
            memcpy(front->cells+(size_t)y*front->stride+a,back->cells+(size_t)y*back->stride+a,(size_t)(e-a)*sizeof(charade_cell8));
    }
    t->modes_initialized=t->front_valid=true;
    t->presented_cursor_requested=t->cursor_requested;t->presented_cursor_visible=t->cursor_visible;
    t->presented_cursor_x=t->cursor_x;t->presented_cursor_y=t->cursor_y;t->presented_cursor_shape=t->cursor_shape;
    ++t->frame;t->changed_cells=changed;t->emitted_bytes+=out.len;
    if (map) charade_damage_clear(map);
    return CHARADE_OK;
}
/* Automatically use the bound map, or full comparison when no map is bound. */
static inline charade_status charade_compact_screen_present(charade_compact_screen *s)
{ return charade_compact_screen_present_ex(s,false); }
#endif
