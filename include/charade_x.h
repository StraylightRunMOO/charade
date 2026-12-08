/* SPDX-License-Identifier: MIT
 * CHARADE-X 1: bounded, negotiated presentation records. See docs/CHARADE-X.md.
 * All descriptors/storage are caller-owned, naturally aligned, disjoint and
 * live for the session. Single thread, no reentry, no allocation. No native
 * struct is transmitted. A failed receive poisons the stream, not the last
 * committed frame. Reconnect/renegotiate rather than scanning for a magic byte.
 */
#ifndef CHARADE_X_H_INCLUDED
#define CHARADE_X_H_INCLUDED
#include "charade_compact_screen.h"

#define CHARADE_X_VERSION 1u
#define CHARADE_X_SPARSE_RECEIVER 1u
#define CHARADE_X_RECORD_MAX 4096u
#define CHARADE_X_HELLO_SIZE 32u
#define CHARADE_X_PAINT_NONE UINT16_MAX
#define CHARADE_X_PREFIX "\033P>777;1~"
#define CHARADE_X_PREFIX_LEN (sizeof(CHARADE_X_PREFIX)-1u)
enum { CHARADE_X_GRADIENT=1u, CHARADE_X_EFFECT=2u, CHARADE_X_TRANSFORM=4u,
       CHARADE_X_ANIMATION=8u, CHARADE_X_RLE=16u, CHARADE_X_DCS=32u,
       CHARADE_X_BINARY=64u, CHARADE_X_CSI=128u, CHARADE_X_FEATURES=255u,
       CHARADE_X_ASCII=256u, CHARADE_X_RECT=512u, CHARADE_X_FEATURES_P5=1023u };
typedef enum charade_x_mode { CHARADE_X_MODE_BINARY=1, CHARADE_X_MODE_DCS=2 } charade_x_mode;
enum { CHARADE_X_BEGIN=1, CHARADE_X_STYLE=2, CHARADE_X_GLYPH=3, CHARADE_X_PAINT=4,
       CHARADE_X_RUN=5, CHARADE_X_CURSOR=6, CHARADE_X_COMMIT=7, CHARADE_X_ABORT=8, CHARADE_X_FILL_RECT=9 };
/* Negotiation is out of band. A zero version/limit is not a valid offer.
 * max_frame counts decoded record bytes (headers included), not DCS overhead. */
typedef struct charade_x_limits {
    uint32_t features, max_cells, max_frame;
    uint16_t max_styles, max_glyphs, max_paints, max_record;
    uint16_t max_width,max_height;
    uint8_t glyph_bytes;
} charade_x_limits;
static inline void charade_x_u16(uint8_t *p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8u);}
static inline void charade_x_u32(uint8_t *p,uint32_t v){charade_x_u16(p,(uint16_t)v);charade_x_u16(p+2,(uint16_t)(v>>16u));}
static inline uint16_t charade_x_r16(const uint8_t *p){return (uint16_t)((uint16_t)p[0]|((uint16_t)p[1]<<8u));}
static inline uint32_t charade_x_r32(const uint8_t *p){return (uint32_t)charade_x_r16(p)|((uint32_t)charade_x_r16(p+2)<<16u);}
static inline bool charade_x_limits_valid(charade_x_limits a)
{
    return !(a.features&~(uint32_t)CHARADE_X_FEATURES_P5) && (a.features&(CHARADE_X_BINARY|CHARADE_X_DCS)) &&
        a.max_cells && a.max_frame>=64u && a.max_styles && a.max_record>=64u && a.max_record<=CHARADE_X_RECORD_MAX &&
        a.max_width && a.max_height && a.glyph_bytes;
}
/* Encode/decode exactly 32 bytes. Reject unsupported versions and reserved bits. */
static inline charade_status charade_x_hello_encode(charade_x_limits a,uint8_t out[CHARADE_X_HELLO_SIZE])
{
    if(!out)return CHARADE_ERR_NULL;
    if(!charade_x_limits_valid(a))return CHARADE_ERR_INVALID_ARGUMENT;
    memset(out,0,CHARADE_X_HELLO_SIZE);memcpy(out,"CHX\1",4);
    charade_x_u32(out+4,a.features);charade_x_u32(out+8,a.max_cells);charade_x_u32(out+12,a.max_frame);
    charade_x_u16(out+16,a.max_styles);charade_x_u16(out+18,a.max_glyphs);charade_x_u16(out+20,a.max_paints);
    charade_x_u16(out+22,a.max_record);charade_x_u16(out+24,a.max_width);charade_x_u16(out+26,a.max_height);out[28]=a.glyph_bytes;
    return CHARADE_OK;
}
static inline charade_status charade_x_hello_decode(const uint8_t in[CHARADE_X_HELLO_SIZE],charade_x_limits *out)
{
    if(!in||!out)return CHARADE_ERR_NULL;
    if(memcmp(in,"CHX\1",4))return CHARADE_ERR_UNSUPPORTED;
    if(in[29]||in[30]||in[31])return CHARADE_ERR_INVALID_ARGUMENT;
    charade_x_limits a={charade_x_r32(in+4),charade_x_r32(in+8),charade_x_r32(in+12),
        charade_x_r16(in+16),charade_x_r16(in+18),charade_x_r16(in+20),charade_x_r16(in+22),
        charade_x_r16(in+24),charade_x_r16(in+26),in[28]};
    if(!charade_x_limits_valid(a))return CHARADE_ERR_INVALID_ARGUMENT;
    *out=a;return CHARADE_OK;
}
/* Both peers compute the same intersection. Caller authenticates/binds the
 * offer/accept to the transport; no automatic probing of a legacy terminal. */
static inline charade_status charade_x_negotiate(charade_x_limits a,charade_x_limits b,charade_x_limits *out)
{
    if(!out)return CHARADE_ERR_NULL;
    if(!charade_x_limits_valid(a)||!charade_x_limits_valid(b))return CHARADE_ERR_INVALID_ARGUMENT;
    a.features &= b.features;
#define CHARADE_X_MIN(f) if(b.f<a.f)a.f=b.f
    CHARADE_X_MIN(max_cells);CHARADE_X_MIN(max_frame);CHARADE_X_MIN(max_styles);CHARADE_X_MIN(max_glyphs);
    CHARADE_X_MIN(max_paints);CHARADE_X_MIN(max_record);CHARADE_X_MIN(max_width);CHARADE_X_MIN(max_height);CHARADE_X_MIN(glyph_bytes);
#undef CHARADE_X_MIN
    if(!charade_x_limits_valid(a))return CHARADE_ERR_UNSUPPORTED;
    *out=a;return CHARADE_OK;
}
static inline bool charade_x_mode_valid(charade_x_limits l,charade_x_mode m)
{return (m==CHARADE_X_MODE_BINARY&&(l.features&CHARADE_X_BINARY))||(m==CHARADE_X_MODE_DCS&&(l.features&CHARADE_X_DCS));}
/* 4 gradient stops, RGBA8; positions in [0,65535], angle in centidegrees.
 * Scope: 0 glyph, 1 explicit region (coordinates supplied in paint), 2 viewport.
 * Run gradients need explicit run geometry in a later protocol revision. */
typedef struct charade_x_stop { uint16_t pos; uint8_t rgba[4]; } charade_x_stop;
typedef struct charade_x_paint {
    uint8_t kind,scope,count; /* 0 solid, 1 linear, 2 radial */
    uint16_t angle;
    uint16_t x,y,w,h;
    charade_x_stop stops[4];
} charade_x_paint;
/* Immutable extended style. 0 scale means default 1000; opacity 255 is opaque.
 * baseline/scale are thousandths of cell height; rotation is centidegrees
 * encoded as [0,35999]. mirror bits X/Y. glow radius in 1/16 cell units.
 * Animation: 0 none, 1 opacity pulse, 2 gradient phase, 3 glow pulse.
 * Phase anchored to the receiver's first successful epoch commit (P5 renderer). */
typedef struct charade_x_style {
    charade_style base;
    uint16_t fg_paint,bg_paint,rotation,scale;
    int16_t baseline;
    uint8_t opacity,blend,decoration,mirror,glow,animation;
    uint8_t glow_rgba[4];
    uint32_t period_ms;
} charade_x_style;
static inline charade_x_style charade_x_style_plain(charade_style base)
{
    charade_x_style s={0};s.base=base;s.fg_paint=s.bg_paint=CHARADE_X_PAINT_NONE;s.opacity=255u;return s;
}
static inline bool charade_x_color_valid(charade_color c)
{
    if(c.kind==CHARADE_COLOR_RGB)return c.index==0;
    if(c.r||c.g||c.b)return false;
    return (c.kind==CHARADE_COLOR_DEFAULT&&!c.index)||(c.kind==CHARADE_COLOR_ANSI&&c.index<16u)||c.kind==CHARADE_COLOR_INDEXED;
}
static inline bool charade_x_paint_valid(charade_x_limits l,const charade_x_paint *p)
{
    if(p->kind>2u||p->scope>2u||!p->count||p->count>4u||p->angle>=36000u)return false;
    if(p->scope==1u){if(!p->w||!p->h||(uint32_t)p->x+p->w>l.max_width||(uint32_t)p->y+p->h>l.max_height)return false;}
    else if(p->x||p->y||p->w||p->h)return false;
    if(!p->kind)return p->count==1u&&!p->stops[0].pos&&!p->angle;
    if(!(l.features&CHARADE_X_GRADIENT)||p->count<2u||p->stops[0].pos||p->stops[p->count-1u].pos!=65535u)return false;
    for(unsigned i=1;i<p->count;++i)if(p->stops[i].pos<=p->stops[i-1u].pos)return false;
    return true;
}
static inline bool charade_x_style_valid(charade_x_limits l,const charade_x_style *s,size_t paints)
{
    if(!charade_x_color_valid(s->base.fg)||!charade_x_color_valid(s->base.bg)||!charade_x_color_valid(s->base.underline_color)||
       (s->base.attrs&~511u)|| (s->fg_paint!=CHARADE_X_PAINT_NONE&&s->fg_paint>=paints)||
       (s->bg_paint!=CHARADE_X_PAINT_NONE&&s->bg_paint>=paints))return false;
    if(s->blend>4u||s->decoration>5u||s->glow>64u||s->rotation>=36000u||s->scale>4000u||s->baseline< -2000||s->baseline>2000||s->mirror>3u||s->animation>3u)return false;
    if((s->opacity!=255u||s->blend||s->decoration||s->glow||s->glow_rgba[0]||s->glow_rgba[1]||s->glow_rgba[2]||s->glow_rgba[3])&&!(l.features&CHARADE_X_EFFECT))return false;
    if((s->rotation||s->scale||s->baseline||s->mirror)&&!(l.features&CHARADE_X_TRANSFORM))return false;
    if(s->animation){if(!(l.features&CHARADE_X_ANIMATION)||s->period_ms<16u||s->period_ms>3600000u)return false;
        if(s->animation==2u&&(!(l.features&CHARADE_X_GRADIENT)||(s->fg_paint==CHARADE_X_PAINT_NONE&&s->bg_paint==CHARADE_X_PAINT_NONE)))return false;
        if((s->animation==1u||s->animation==3u)&&!(l.features&CHARADE_X_EFFECT))return false;
    }else if(s->period_ms)return false;
    return true;
}
static inline void charade_x_color_write(uint8_t *p,charade_color c){p[0]=c.kind;p[1]=c.index;p[2]=c.r;p[3]=c.g;p[4]=c.b;}
static inline charade_color charade_x_color_read(const uint8_t *p){return (charade_color){p[0],p[1],p[2],p[3],p[4]};}
#define CHARADE_X_STYLE_BYTES 43u
static inline void charade_x_style_write(uint8_t *p,const charade_x_style *s)
{
    charade_x_color_write(p,s->base.fg);charade_x_color_write(p+5,s->base.bg);charade_x_color_write(p+10,s->base.underline_color);
    charade_x_u16(p+15,s->base.attrs);charade_x_u16(p+17,s->fg_paint);charade_x_u16(p+19,s->bg_paint);
    charade_x_u16(p+21,s->rotation);charade_x_u16(p+23,s->scale);charade_x_u16(p+25,(uint16_t)((int32_t)s->baseline+32768));
    p[27]=s->opacity;p[28]=s->blend;p[29]=s->decoration;p[30]=s->mirror;p[31]=s->glow;p[32]=s->animation;
    memcpy(p+33,s->glow_rgba,4);charade_x_u32(p+37,s->period_ms);p[41]=p[42]=0;
}
static inline charade_x_style charade_x_style_read(const uint8_t *p)
{
    charade_x_style s={0};s.base.fg=charade_x_color_read(p);s.base.bg=charade_x_color_read(p+5);s.base.underline_color=charade_x_color_read(p+10);
    s.base.attrs=charade_x_r16(p+15);s.fg_paint=charade_x_r16(p+17);s.bg_paint=charade_x_r16(p+19);s.rotation=charade_x_r16(p+21);
    s.scale=charade_x_r16(p+23);s.baseline=(int16_t)((int32_t)charade_x_r16(p+25)-32768);
    s.opacity=p[27];s.blend=p[28];s.decoration=p[29];s.mirror=p[30];s.glow=p[31];s.animation=p[32];
    memcpy(s.glow_rgba,p+33,4);s.period_ms=charade_x_r32(p+37);return s;
}
#define CHARADE_X_PAINT_BYTES 37u
static inline void charade_x_paint_write(uint8_t *p,const charade_x_paint *s)
{
    memset(p,0,CHARADE_X_PAINT_BYTES);p[0]=s->kind;p[1]=s->scope;p[2]=s->count;
    charade_x_u16(p+3,s->angle);charade_x_u16(p+5,s->x);charade_x_u16(p+7,s->y);charade_x_u16(p+9,s->w);charade_x_u16(p+11,s->h);
    for(unsigned i=0;i<s->count&&i<4u;++i){charade_x_u16(p+13+6u*i,s->stops[i].pos);memcpy(p+15+6u*i,s->stops[i].rgba,4);}
}
static inline charade_x_paint charade_x_paint_read(const uint8_t *p)
{
    charade_x_paint s={0};s.kind=p[0];s.scope=p[1];s.count=p[2];s.angle=charade_x_r16(p+3);s.x=charade_x_r16(p+5);s.y=charade_x_r16(p+7);s.w=charade_x_r16(p+9);s.h=charade_x_r16(p+11);
    for(unsigned i=0;i<4u;++i){s.stops[i].pos=charade_x_r16(p+13+6u*i);memcpy(s.stops[i].rgba,p+15+6u*i,4);}return s;
}
static inline void charade_x_cell_write(uint8_t *p,charade_cell8 c)
{charade_x_u32(p,c.glyph);charade_x_u16(p+4,c.style);p[6]=c.width;p[7]=c.flags;}
static inline charade_cell8 charade_x_cell_read(const uint8_t *p)
{return (charade_cell8){charade_x_r32(p),charade_x_r16(p+4),p[6],p[7]};}
/* Receiver's resource banks; append-only within an epoch. A reset stages
 * into the inactive bank. Only committed counts/active bank are public. */
typedef struct charade_x_bank {
    charade_x_style *styles;
    charade_glyph_entry *glyphs;
    charade_x_paint *paints;
    size_t style_cap,glyph_cap,paint_cap;
} charade_x_bank;
typedef struct charade_x_cursor {uint16_t x,y;uint8_t visible,shape;} charade_x_cursor;
typedef struct charade_x_receiver {
    charade_x_limits limits;
    charade_x_bank bank[2];
    charade_cell8 *front,*stage;
    size_t cap,styles,glyphs,paints,ss,sg,sp;
    uint32_t epoch,seq,next_epoch,next_seq,frame_bytes,frame_cells;
    uint16_t width,height,sw,sh;
    charade_x_cursor cursor,pending_cursor;
    unsigned active,staged;
    bool open,failed;
    /* Optional receiver-local dirty map. Never changes wire capabilities. */
    charade_damage dirty;
    uint64_t *dirty_words;
    size_t dirty_cap;
    bool sparse_frame;
} charade_x_receiver;
/* Both grids >= max_cells; both banks cover negotiated resource capacities.
 * Uninitialized buffers allowed. No visible frame until first commit. */
static inline charade_status charade_x_receiver_init(charade_x_receiver *r,charade_x_limits l,
    charade_cell8 *front,charade_cell8 *stage,size_t cap,const charade_x_bank banks[2])
{
    if(!r||!front||!stage||!banks)return CHARADE_ERR_NULL;
    if(!charade_x_limits_valid(l)||front==stage)return CHARADE_ERR_INVALID_ARGUMENT;
#if CHARADE_CELL_TEXT_CAP < 255u
    if(l.glyph_bytes>CHARADE_CELL_TEXT_CAP)return CHARADE_ERR_INVALID_ARGUMENT;
#endif
    if(cap<l.max_cells||cap>SIZE_MAX/sizeof(*front))return CHARADE_ERR_CAPACITY;
    for(unsigned i=0;i<2u;++i)if(!banks[i].styles||banks[i].style_cap<l.max_styles||
       (l.max_glyphs&&(!banks[i].glyphs||banks[i].glyph_cap<l.max_glyphs))||
       (l.max_paints&&(!banks[i].paints||banks[i].paint_cap<l.max_paints)))return CHARADE_ERR_CAPACITY;
    memset(r,0,sizeof(*r));r->limits=l;r->front=front;r->stage=stage;r->cap=cap;r->bank[0]=banks[0];r->bank[1]=banks[1];return CHARADE_OK;
}
/* Opt in before the first BEGIN. Borrow naturally aligned, disjoint storage
 * for the receiver lifetime; no allocation or ownership transfer. Query
 * charade_damage_words(w,h) for a supported viewport. Smaller buffers are
 * allowed: viewports that do not fit transparently use the full-grid path.
 * Single-threaded, like receive. The stage buffer is private to the receiver.
 * Reinitializing the receiver disables this option. */
static inline charade_status charade_x_receiver_enable_sparse(charade_x_receiver *r,
    uint64_t *words,size_t cap)
{
    if(!r||!words)return CHARADE_ERR_NULL;
    if(!r->front||r->open||r->seq||r->failed||r->dirty_words)return CHARADE_ERR_STATE;
    if(!cap||cap>SIZE_MAX/sizeof(*words))return CHARADE_ERR_CAPACITY;
    r->dirty_words=words;r->dirty_cap=cap;return CHARADE_OK;
}
static inline bool charade_x_token_valid(const charade_x_bank *b,size_t ns,size_t ng,charade_cell8 c)
{
    if(c.style>=ns)return false;
    if(c.flags==CHARADE_CELL8_CONT)return !c.width&&!c.glyph;
    if(c.flags||c.width<1u||c.width>2u)return false;
    if(c.glyph&CHARADE_GLYPH_POOL){uint32_t i=c.glyph&~CHARADE_GLYPH_POOL;return i<ng&&b->glyphs[i].width==c.width;}
    if(c.glyph>=0x20u&&c.glyph<=0x7eu)return c.width==1u;
    return c.glyph<=0x10ffffu&&!(c.glyph>=0xd800u&&c.glyph<=0xdfffu)&&charade_codepoint_width(c.glyph)==c.width;
}
static inline bool charade_x_validate_run(const charade_x_receiver *r,uint32_t y,uint32_t first,uint32_t end)
{
    const charade_x_bank *b=r->bank+r->staged;
    const charade_cell8 *row=r->stage+(size_t)y*r->sw;
    for(uint32_t x=first;x<end;++x){charade_cell8 c=row[x];
        if(!charade_x_token_valid(b,r->ss,r->sg,c))return false;
        if(c.flags==CHARADE_CELL8_CONT){if(!x||row[x-1u].flags||row[x-1u].width!=2u||row[x-1u].style!=c.style)return false;}
        else if(c.width==2u){if(x+1u>=r->sw||row[x+1u].flags!=CHARADE_CELL8_CONT||row[x+1u].style!=c.style)return false;}
    }return true;
}
static inline bool charade_x_grid_valid(const charade_x_receiver *r)
{
    for(uint32_t y=0;y<r->sh;++y)if(!charade_x_validate_run(r,y,0,r->sw))return false;
    return true;
}
static inline bool charade_x_sparse_valid(const charade_x_receiver *r)
{
    const charade_damage *d=&r->dirty;
    for(uint32_t y=charade_damage_next_row(d,0);y<r->sh;y=charade_damage_next_row(d,y+1u)){
        uint32_t first,end;
        for(uint32_t x=0;charade_damage_next_run(d,y,x,&first,&end);x=end)
            if(!charade_x_validate_run(r,y,first,end))return false;
    }return true;
}
/* In same-epoch sparse mode both grids match outside the marked footprint.
 * Include one-column halos to check old/new wide ownership. Once dense, the
 * map need not track subsequent writes: validation and sync are full-grid. */
static inline void charade_x_mark_write(charade_x_receiver *r,uint32_t x,uint32_t y,uint32_t w,uint32_t h)
{
    if(r->sparse_frame&&!charade_damage_dense(&r->dirty))
        (void)charade_damage_mark_wide(&r->dirty,x,y,w,h);
}
static inline void charade_x_sync_sparse(charade_x_receiver *r)
{
    const charade_damage *d=&r->dirty;
    for(uint32_t y=charade_damage_next_row(d,0);y<r->sh;y=charade_damage_next_row(d,y+1u)){
        uint32_t first,end;
        for(uint32_t x=0;charade_damage_next_run(d,y,x,&first,&end);x=end){
            size_t i=(size_t)y*r->sw+first;
            memcpy(r->stage+i,r->front+i,(size_t)(end-first)*sizeof(*r->front));
        }
    }
}
static inline void charade_x_discard(charade_x_receiver *r)
{
    if(r->open&&r->dirty_words&&r->epoch){
        if(r->sparse_frame&&!charade_damage_dense(&r->dirty))charade_x_sync_sparse(r);
        else memcpy(r->stage,r->front,(size_t)r->width*r->height*sizeof(*r->front));
    }
    r->open=false;r->sparse_frame=false;charade_damage_clear(&r->dirty);
}
static inline void charade_x_poison(charade_x_receiver *r)
{charade_x_discard(r);r->failed=true;}
/* Internal semantic dispatcher. One complete record, validated framing. */
static inline charade_status charade_x_apply(charade_x_receiver *r,uint8_t op,const uint8_t *p,size_t n)
{
    charade_x_limits l=r->limits;
    if(n>l.max_record)return CHARADE_ERR_CAPACITY;
    if(op==CHARADE_X_BEGIN){
        if(r->open||n!=12u||r->seq==UINT32_MAX)return CHARADE_ERR_STATE;
        uint32_t ep=charade_x_r32(p),seq=charade_x_r32(p+4);uint16_t w=charade_x_r16(p+8),h=charade_x_r16(p+10);
        bool reset=ep!=r->epoch;
        if(!ep||seq!=r->seq+1u||(reset&&(r->epoch==UINT32_MAX||ep!=r->epoch+1u))||
           !w||!h||w>l.max_width||h>l.max_height||(uint64_t)w*h>l.max_cells||(!reset&&(w!=r->width||h!=r->height)))return CHARADE_ERR_INVALID_ARGUMENT;
        r->sw=w;r->sh=h;r->next_epoch=ep;r->next_seq=seq;r->staged=reset?1u-r->active:r->active;
        r->ss=reset?0:r->styles;r->sg=reset?0:r->glyphs;r->sp=reset?0:r->paints;
        r->pending_cursor=reset?(charade_x_cursor){0}:r->cursor;
        size_t count=(size_t)w*h;
        if(r->dirty_words&&(r->dirty.width!=w||r->dirty.height!=h)){
            if(!charade_damage_init(&r->dirty,w,h,r->dirty_words,r->dirty_cap))r->dirty=(charade_damage){0};
        }
        r->sparse_frame=!reset&&r->dirty.levels!=0;
        if(reset)memset(r->stage,255,count*sizeof(*r->stage));
        else if(!r->sparse_frame)memcpy(r->stage,r->front,count*sizeof(*r->stage));
        r->open=true;r->frame_bytes=15u;r->frame_cells=0;return CHARADE_OK;
    }
    if(!r->open)return CHARADE_ERR_STATE;
    if(n+3u>l.max_frame-r->frame_bytes)return CHARADE_ERR_CAPACITY;
    r->frame_bytes+=(uint32_t)n+3u;
    charade_x_bank *b=r->bank+r->staged;
    switch(op){
    case CHARADE_X_STYLE:{
        if(n!=2u+CHARADE_X_STYLE_BYTES||r->ss>=l.max_styles||charade_x_r16(p)!=r->ss)return CHARADE_ERR_INVALID_ARGUMENT;
        charade_x_style s=charade_x_style_read(p+2);
        if(p[43]||p[44]||!charade_x_style_valid(l,&s,r->sp))return CHARADE_ERR_INVALID_ARGUMENT;
        b->styles[r->ss++]=s;return CHARADE_OK;}
    case CHARADE_X_PAINT:{
        if(n!=2u+CHARADE_X_PAINT_BYTES||r->sp>=l.max_paints||charade_x_r16(p)!=r->sp)return CHARADE_ERR_INVALID_ARGUMENT;
        charade_x_paint s=charade_x_paint_read(p+2);
        if(!charade_x_paint_valid(l,&s))return CHARADE_ERR_INVALID_ARGUMENT;
        for(unsigned i=s.count;i<4u;++i)for(unsigned j=0;j<6u;++j)if(p[15u+6u*i+j])return CHARADE_ERR_INVALID_ARGUMENT;
        b->paints[r->sp++]=s;return CHARADE_OK;}
    case CHARADE_X_GLYPH:{
        if(n<5u||r->sg>=l.max_glyphs||charade_x_r16(p)!=r->sg||p[3]!=n-4u||p[3]>l.glyph_bytes)return CHARADE_ERR_INVALID_ARGUMENT;
        charade_cell c={0};c.width=p[2];c.len=p[3];memcpy(c.text,p+4,c.len);
        if(!charade_cell_glyph_valid(&c))return CHARADE_ERR_INVALID_UTF8;
        charade_glyph_entry g={0};g.len=c.len;g.width=c.width;memcpy(g.text,c.text,c.len);b->glyphs[r->sg++]=g;return CHARADE_OK;}
    case CHARADE_X_RUN:{
        if(n<7u)return CHARADE_ERR_INVALID_ARGUMENT;
        uint16_t x=charade_x_r16(p),y=charade_x_r16(p+2),count=charade_x_r16(p+4);uint8_t mode=p[6];
        if(!count||y>=r->sh||x>=r->sw||count>r->sw-x||mode>2u)return CHARADE_ERR_INVALID_ARGUMENT;
        if(mode==2u){if(!(l.features&CHARADE_X_ASCII)||n!=9u+(size_t)count||charade_x_r16(p+7)>=r->ss)return CHARADE_ERR_INVALID_ARGUMENT;
            for(unsigned i=0;i<count;++i)if(p[9u+i]<0x20u||p[9u+i]>0x7eu)return CHARADE_ERR_INVALID_ARGUMENT;
        }else if((mode&&!(l.features&CHARADE_X_RLE))||n!=7u+8u*(mode?1u:(size_t)count))return CHARADE_ERR_INVALID_ARGUMENT;
        if(count>l.max_cells-r->frame_cells)return CHARADE_ERR_CAPACITY;
        r->frame_cells+=count;charade_x_mark_write(r,x,y,count,1u);charade_cell8 *row=r->stage+(size_t)y*r->sw+x;
        if(mode==2u){uint16_t sid=charade_x_r16(p+7);for(unsigned i=0;i<count;++i)row[i]=(charade_cell8){p[9u+i],sid,1,0};}
        else for(unsigned i=0;i<count;++i){charade_cell8 c=charade_x_cell_read(p+7u+8u*(mode?0u:i));if(!charade_x_token_valid(b,r->ss,r->sg,c))return CHARADE_ERR_INVALID_ARGUMENT;row[i]=c;}
        return CHARADE_OK;}
    case CHARADE_X_FILL_RECT:{
        if(!(l.features&CHARADE_X_RECT)||n!=16u)return CHARADE_ERR_INVALID_ARGUMENT;
        uint16_t x=charade_x_r16(p),y=charade_x_r16(p+2),w=charade_x_r16(p+4),h=charade_x_r16(p+6);
        charade_cell8 c=charade_x_cell_read(p+8);
        if(!w||!h||x>=r->sw||y>=r->sh||w>r->sw-x||h>r->sh-y||c.width!=1u||!charade_x_token_valid(b,r->ss,r->sg,c))return CHARADE_ERR_INVALID_ARGUMENT;
        uint32_t count=(uint32_t)w*h;if(count>l.max_cells-r->frame_cells)return CHARADE_ERR_CAPACITY;r->frame_cells+=count;
        charade_x_mark_write(r,x,y,w,h);
        for(unsigned j=0;j<h;++j){charade_cell8 *row=r->stage+(size_t)(y+j)*r->sw+x;for(unsigned i=0;i<w;++i)row[i]=c;}
        return CHARADE_OK;}
    case CHARADE_X_CURSOR:
        if(n!=6u||p[4]>1u||p[5]>6u||(p[4]&&(charade_x_r16(p)>=r->sw||charade_x_r16(p+2)>=r->sh)))return CHARADE_ERR_INVALID_ARGUMENT;
        r->pending_cursor=(charade_x_cursor){charade_x_r16(p),charade_x_r16(p+2),p[4],p[5]};return CHARADE_OK;
    case CHARADE_X_COMMIT:{
        bool sparse=r->sparse_frame&&!charade_damage_dense(&r->dirty);
        if(n!=4u||charade_x_r32(p)!=r->next_seq||!(sparse?charade_x_sparse_valid(r):charade_x_grid_valid(r)))return CHARADE_ERR_INVALID_ARGUMENT;
        charade_cell8 *tmp=r->front;r->front=r->stage;r->stage=tmp;r->active=r->staged;r->styles=r->ss;r->glyphs=r->sg;r->paints=r->sp;
        r->width=r->sw;r->height=r->sh;r->cursor=r->pending_cursor;r->epoch=r->next_epoch;r->seq=r->next_seq;
        if(r->dirty.levels){if(sparse)charade_x_sync_sparse(r);else memcpy(r->stage,r->front,(size_t)r->width*r->height*sizeof(*r->front));}
        charade_damage_clear(&r->dirty);r->open=false;r->sparse_frame=false;return CHARADE_OK;}
    case CHARADE_X_ABORT:
        if(n!=4u||charade_x_r32(p)!=r->next_seq)return CHARADE_ERR_INVALID_ARGUMENT;
        charade_x_discard(r);return CHARADE_OK;
    default:return CHARADE_ERR_UNSUPPORTED;
    }
}
/* Apply complete record. On any protocol error abandon staging, fail closed.
 * Previously committed grid and resource prefix remain usable. */
static inline charade_status charade_x_receive(charade_x_receiver *r,uint8_t op,const uint8_t *p,size_t n)
{
    if(!r||(n&&!p))return CHARADE_ERR_NULL;
    if(r->failed)return CHARADE_ERR_STATE;
    charade_status st=charade_x_apply(r,op,p,n);
    if(st!=CHARADE_OK)charade_x_poison(r);
    return st;
}
/* Streaming framer; one record scratch, arbitrary fragmentation. Dedicated
 * negotiated channel only, not a general ANSI demultiplexer. */
typedef struct charade_x_parser {
    charade_x_receiver *receiver;
    charade_x_mode mode;
    uint8_t data[CHARADE_X_RECORD_MAX+3u];
    size_t used,need,prefix;
    uint8_t nibble,csi_op,csi_digits;
    uint32_t csi_seq;
    bool half,esc,csi;
} charade_x_parser;
static inline charade_status charade_x_parser_init(charade_x_parser *p,charade_x_receiver *r,charade_x_mode m)
{
    if(!p||!r)return CHARADE_ERR_NULL;
    if(!charade_x_mode_valid(r->limits,m))return CHARADE_ERR_UNSUPPORTED;
    memset(p,0,sizeof(*p));p->receiver=r;p->mode=m;return CHARADE_OK;
}
static inline charade_status charade_x_parser_byte(charade_x_parser *p,uint8_t v)
{
    if(p->used>=sizeof(p->data)||(p->need&&p->used>=p->need))return CHARADE_ERR_CAPACITY;
    p->data[p->used++]=v;
    if(p->used==3u){size_t n=charade_x_r16(p->data+1);if(n>p->receiver->limits.max_record)return CHARADE_ERR_CAPACITY;p->need=n+3u;}
    return CHARADE_OK;
}
static inline charade_status charade_x_parser_record(charade_x_parser *p)
{
    if(!p->need||p->used!=p->need)return CHARADE_ERR_INVALID_ARGUMENT;
    charade_status st=charade_x_receive(p->receiver,p->data[0],p->data+3,p->used-3u);
    p->used=p->need=p->prefix=0;p->half=p->esc=false;return st;
}
/* consumed includes offending byte on failure. A failed parser is not reusable.
 * EOF requires finish; truncation abandons staging, never publishes it. */
static inline charade_status charade_x_feed(charade_x_parser *p,const void *bytes,size_t n,size_t *consumed)
{
    if(!p||!p->receiver||!consumed||(n&&!bytes))return CHARADE_ERR_NULL;
    *consumed=0;if(p->receiver->failed)return CHARADE_ERR_STATE;
    const uint8_t *src=bytes;charade_status st=CHARADE_OK;
    if(p->mode==CHARADE_X_MODE_BINARY){
        while(*consumed<n){
            size_t target=p->need?p->need:3u;
            size_t k=target-p->used;if(k>n-*consumed)k=n-*consumed;
            memcpy(p->data+p->used,src+*consumed,k);p->used+=k;*consumed+=k;
            if(!p->need&&p->used==3u){size_t len=charade_x_r16(p->data+1);if(len>p->receiver->limits.max_record){st=CHARADE_ERR_CAPACITY;break;}p->need=len+3u;}
            if(p->need&&p->used==p->need){st=charade_x_parser_record(p);if(st!=CHARADE_OK)break;}
        }
        if(st!=CHARADE_OK)charade_x_poison(p->receiver);
        return st;
    }
    for(size_t i=0;i<n;++i){uint8_t v=src[i];*consumed=i+1u;
        if(p->csi){
            /* ESC [ >777 ; {1=commit,2=abort} ; decimal-sequence ~ */
            static const char prefix[] = ">777;";
            if(p->prefix<7u){if(v!=(uint8_t)prefix[p->prefix-2u])st=CHARADE_ERR_INVALID_ARGUMENT;else ++p->prefix;}
            else if(p->prefix==7u){if(v!='1'&&v!='2')st=CHARADE_ERR_INVALID_ARGUMENT;else {p->csi_op=(uint8_t)(v=='1'?CHARADE_X_COMMIT:CHARADE_X_ABORT);++p->prefix;}}
            else if(p->prefix==8u){if(v!=';')st=CHARADE_ERR_INVALID_ARGUMENT;else ++p->prefix;}
            else if(v=='~'){if(!p->csi_digits)st=CHARADE_ERR_INVALID_ARGUMENT;else {uint8_t seq[4];charade_x_u32(seq,p->csi_seq);st=charade_x_receive(p->receiver,p->csi_op,seq,4);p->csi=false;p->prefix=0;}}
            else if(v<'0'||v>'9'||(!p->csi_digits&&v=='0')||p->csi_digits>=10u||p->csi_seq>(UINT32_MAX-(uint32_t)(v-'0'))/10u)st=CHARADE_ERR_INVALID_ARGUMENT;
            else {p->csi_seq=p->csi_seq*10u+(uint32_t)(v-'0');++p->csi_digits;}
        }
        else if(p->prefix==1u&&v=='['&&(p->receiver->limits.features&CHARADE_X_CSI)){p->csi=true;p->prefix=2;p->csi_digits=0;p->csi_seq=0;}
        else if(p->prefix<CHARADE_X_PREFIX_LEN){if(v!=(uint8_t)CHARADE_X_PREFIX[p->prefix])st=CHARADE_ERR_INVALID_ARGUMENT;else ++p->prefix;}
        else if(p->esc){if(v!='\\'||p->half)st=CHARADE_ERR_INVALID_ARGUMENT;else st=charade_x_parser_record(p);}
        else if(v==27u){if(p->half)st=CHARADE_ERR_INVALID_ARGUMENT;else p->esc=true;}
        else {unsigned digit=16u;if(v>='0'&&v<='9')digit=v-'0';else if(v>='a'&&v<='f')digit=v-'a'+10u;
            if(digit>15u)st=CHARADE_ERR_INVALID_ARGUMENT;
            else if(!p->half){p->nibble=(uint8_t)digit;p->half=true;}
            else {p->half=false;st=charade_x_parser_byte(p,(uint8_t)((p->nibble<<4u)|digit));}}
        if(st!=CHARADE_OK){charade_x_poison(p->receiver);return st;}
    }return CHARADE_OK;
}
static inline charade_status charade_x_finish(charade_x_parser *p)
{
    if(!p||!p->receiver)return CHARADE_ERR_NULL;
    if(p->receiver->failed)return CHARADE_ERR_STATE;
    if(p->used||p->prefix||p->half||p->esc||p->receiver->open){charade_x_poison(p->receiver);return CHARADE_ERR_IO;}
    return CHARADE_OK;
}
/* Record encoder. Accumulates complete records into a caller-owned frame
 * buffer. No writes to a transport. The frame must be discarded on error. */
typedef struct charade_x_encoder {charade_out out;charade_x_limits limits;charade_x_mode mode;uint32_t decoded;} charade_x_encoder;
static inline charade_status charade_x_encoder_init(charade_x_encoder *e,charade_x_limits l,charade_x_mode m,char *buf,size_t cap)
{
    if(!e||(cap&&!buf))return CHARADE_ERR_NULL;
    if(!charade_x_limits_valid(l)||!charade_x_mode_valid(l,m))return CHARADE_ERR_INVALID_ARGUMENT;
    charade_out_init(&e->out,buf,cap);e->limits=l;e->mode=m;e->decoded=0;return CHARADE_OK;
}
static inline void charade_x_hex(charade_out *o,const uint8_t *p,size_t n)
{
    static const char h[]="0123456789abcdef";
    /* One bounded accumulator operation per block, not per hex digit. */
    while(n){char buf[128];size_t k=n>64u?64u:n;for(size_t i=0;i<k;++i){buf[2u*i]=h[p[i]>>4u];buf[2u*i+1u]=h[p[i]&15u];}
        charade_out_write(o,buf,k*2u);p+=k;n-=k;}
}
static inline charade_status charade_x_record(charade_x_encoder *e,uint8_t op,const uint8_t *p,size_t n)
{
    if(!e||(n&&!p))return CHARADE_ERR_NULL;
    if(e->out.error!=CHARADE_OK)return e->out.error;
    if(n>e->limits.max_record||n+3u>e->limits.max_frame-e->decoded)return CHARADE_ERR_CAPACITY;
    uint8_t hdr[3]={op,0,0};charade_x_u16(hdr+1,(uint16_t)n);
    if(e->mode==CHARADE_X_MODE_BINARY){charade_out_write(&e->out,(const char *)hdr,3);charade_out_write(&e->out,(const char *)p,n);}
    else if((e->limits.features&CHARADE_X_CSI)&&n==4u&&(op==CHARADE_X_COMMIT||op==CHARADE_X_ABORT)){
        charade_out_format(&e->out,"\033[>777;%u;%lu~",op==CHARADE_X_COMMIT?1u:2u,(unsigned long)charade_x_r32(p));
    }else{charade_out_write(&e->out,CHARADE_X_PREFIX,CHARADE_X_PREFIX_LEN);charade_x_hex(&e->out,hdr,3);charade_x_hex(&e->out,p,n);charade_out_write(&e->out,"\033\\",2);}
    e->decoded+=(uint32_t)n+3u;return e->out.error;
}
#endif
