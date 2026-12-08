/* SPDX-License-Identifier: MIT
 * CHARADE-X software presentation oracle. See docs/CHARADE-X-effects.md.
 * All memory is caller-owned, naturally aligned, disjoint, single-threaded;
 * no allocation. Operates on a committed receiver image, not staging state.
 * Floating-point pixels are premultiplied linear-light RGBA, in [0,1].
 */
#ifndef CHARADE_FX_H_INCLUDED
#define CHARADE_FX_H_INCLUDED
#include "charade_x.h"
#include <math.h>

typedef struct charade_fx_pixel { float r,g,b,a; } charade_fx_pixel;
typedef struct charade_fx_rect { uint32_t x,y,w,h; } charade_fx_rect;
typedef struct charade_fx_mask { const uint8_t *data; uint32_t w,h; size_t stride,cap; } charade_fx_mask;
/* Provider supplies a normalized full logical glyph-box coverage mask (including
 * whitespace), not a tight ink box. Valid until the next provider invocation.
 * Empty mask (all fields zero) denotes no ink. Text is borrowed for this call.
 * Font selection, shaping, bold/italic and glyph caching belong to the host. */
typedef charade_status (*charade_fx_glyph_fn)(void *ctx,charade_str text,uint8_t columns,uint16_t attrs,charade_fx_mask *out);
typedef struct charade_fx_config {
    uint16_t cell_w,cell_h; /* 1..256 pixels */
    uint8_t fg[3],bg[3]; /* opaque default colors, sRGB */
    charade_fx_glyph_fn glyph;
    void *ctx;
    uint64_t *scratch; /* integral image; disjoint from all other storage */
    size_t scratch_words;
} charade_fx_config;
typedef struct charade_fx_surface { charade_fx_pixel *pixels; uint32_t w,h; size_t stride,cap; } charade_fx_surface;
/* Elapsed time in milliseconds since first commit of this epoch. Host samples
 * one time per frame. Reduced motion freezes all effects at phase zero. */
typedef struct charade_fx_time { uint64_t elapsed_ms; bool reduced_motion; } charade_fx_time;
static inline float charade_fx_clamp(float x){return x<0.0f?0.0f:x>1.0f?1.0f:x;}
static inline float charade_fx_srgb_to_linear(float x){return x<=0.04045f?x/12.92f:powf((x+0.055f)/1.055f,2.4f);}
static inline float charade_fx_linear_to_srgb(float x){x=charade_fx_clamp(x);return x<=0.0031308f?12.92f*x:1.055f*powf(x,1.0f/2.4f)-0.055f;}
/* Straight, linear-light color from an sRGB RGBA byte tuple. */
static inline charade_fx_pixel charade_fx_rgba(const uint8_t a[4])
{return (charade_fx_pixel){charade_fx_srgb_to_linear((float)a[0]/255.0f),charade_fx_srgb_to_linear((float)a[1]/255.0f),charade_fx_srgb_to_linear((float)a[2]/255.0f),(float)a[3]/255.0f};}
static inline charade_fx_pixel charade_fx_color(charade_color c,const uint8_t fallback[3])
{
    uint8_t a[4]={fallback[0],fallback[1],fallback[2],255};
    if(c.kind==CHARADE_COLOR_RGB){a[0]=c.r;a[1]=c.g;a[2]=c.b;}
    else if(c.kind==CHARADE_COLOR_ANSI||c.kind==CHARADE_COLOR_INDEXED)charade_xterm256_rgb(c.index,a,a+1,a+2);
    return charade_fx_rgba(a);
}
/* Source is straight linear RGBA, destination premultiplied linear RGBA.
 * Coverage and both inputs must be finite and in their valid ranges. Blend
 * is evaluated on straight colors; additive means saturated channel sum,
 * not Porter-Duff plus. Source-over alpha for all five blend modes. */
static inline float charade_fx_blend(float d,float s,unsigned mode)
{
    switch(mode){case 1:return d*s;case 2:return d+s-d*s;case 3:return d<=0.5f?2.0f*d*s:1.0f-2.0f*(1.0f-d)*(1.0f-s);case 4:return charade_fx_clamp(d+s);default:return s;}
}
static inline float charade_fx_channel(float dp,float sp,float da,float sa,unsigned mode)
{
    float d=da>0.0f?dp/da:0.0f;
    return (1.0f-sa)*dp+sa*((1.0f-da)*sp+da*charade_fx_blend(d,sp,mode));
}
static inline charade_fx_pixel charade_fx_over(charade_fx_pixel d,charade_fx_pixel s,float coverage,unsigned mode)
{
    float a=charade_fx_clamp(s.a*coverage);if(a==0.0f)return d;
    if(!mode){float k=1.0f-a;return (charade_fx_pixel){s.r*a+d.r*k,s.g*a+d.g*k,s.b*a+d.b*k,a+d.a*k};}
    return (charade_fx_pixel){charade_fx_channel(d.r,s.r,d.a,a,mode),charade_fx_channel(d.g,s.g,d.a,a,mode),charade_fx_channel(d.b,s.b,d.a,a,mode),a+d.a*(1.0f-a)};
}
/* Export one premultiplied pixel to straight sRGB RGBA8, round-to-nearest. */
static inline void charade_fx_export(charade_fx_pixel p,uint8_t out[4])
{
    float k=p.a>0.0f?1.0f/p.a:0.0f;
    out[0]=(uint8_t)(255.0f*charade_fx_linear_to_srgb(p.r*k)+0.5f);
    out[1]=(uint8_t)(255.0f*charade_fx_linear_to_srgb(p.g*k)+0.5f);
    out[2]=(uint8_t)(255.0f*charade_fx_linear_to_srgb(p.b*k)+0.5f);
    out[3]=(uint8_t)(255.0f*charade_fx_clamp(p.a)+0.5f);
}
static inline double charade_fx_phase(const charade_x_style *s,charade_fx_time t)
{return s->animation&&s->period_ms&&!t.reduced_motion?(double)(t.elapsed_ms%s->period_ms)/(double)s->period_ms:0.0;}
static inline float charade_fx_pulse(double phase){return (float)(0.5+0.5*cos(6.2831853071795864769*phase));}
/* Prepared gradient, independent of glyph transform; sample in device space.
 * Glyph scope is the untransformed owner box (both columns for wide glyphs).
 * Endpoint colors are interpolated in premultiplied linear light. */
typedef struct charade_fx_brush {
    charade_fx_pixel stop[4];
    double pos[4],x,y,w,h,c,s,phase;
    unsigned kind,count;
} charade_fx_brush;
static inline charade_fx_brush charade_fx_brush_make(const charade_x_paint *p,charade_fx_pixel fallback,
    const charade_fx_config *cfg,uint32_t vw,uint32_t vh,double x,double y,double w,double h,double phase)
{
    charade_fx_brush b={0};b.count=1;b.stop[0]=fallback;
    if(!p)return b;
    b.kind=p->kind;b.count=p->count;b.phase=phase;
    if(p->scope==1u){x=(double)p->x*cfg->cell_w;y=(double)p->y*cfg->cell_h;w=(double)p->w*cfg->cell_w;h=(double)p->h*cfg->cell_h;}
    else if(p->scope==2u){x=0.0;y=0.0;w=vw;h=vh;}
    b.x=x;b.y=y;b.w=w;b.h=h;
    double angle=(double)p->angle*0.00017453292519943295769;b.c=cos(angle);b.s=sin(angle);
    for(unsigned i=0;i<b.count;++i){b.pos[i]=(double)p->stops[i].pos/65535.0;b.stop[i]=charade_fx_rgba(p->stops[i].rgba);}
    return b;
}
static inline charade_fx_pixel charade_fx_brush_sample(const charade_fx_brush *b,double x,double y)
{
    if(!b->kind)return b->stop[0];
    double u=(x-b->x)/b->w-0.5,v=(y-b->y)/b->h-0.5;
    double t=b->kind==1u?0.5+(u*b->c+v*b->s)/(fabs(b->c)+fabs(b->s)):2.0*sqrt(u*u+v*v);
    if(t<0.0)t=0.0;else if(t>1.0)t=1.0;
    if(b->phase!=0.0){t+=b->phase;t-=floor(t);}
    unsigned i=1;while(i+1u<b->count&&t>b->pos[i])++i;
    float f=(float)((t-b->pos[i-1u])/(b->pos[i]-b->pos[i-1u]));
    charade_fx_pixel a=b->stop[i-1u],z=b->stop[i];float k=1.0f-f,alpha=k*a.a+f*z.a;
    if(alpha==0.0f)return (charade_fx_pixel){0,0,0,0};
    return (charade_fx_pixel){(k*a.r*a.a+f*z.r*z.a)/alpha,(k*a.g*a.a+f*z.g*z.a)/alpha,(k*a.b*a.a+f*z.b*z.a)/alpha,alpha};
}
static inline bool charade_fx_config_valid(const charade_fx_config *c){return c&&c->glyph&&c->cell_w&&c->cell_h&&c->cell_w<=256u&&c->cell_h<=256u;}
static inline charade_fx_rect charade_fx_intersect(charade_fx_rect a,charade_fx_rect b)
{
    uint32_t x=a.x>b.x?a.x:b.x,y=a.y>b.y?a.y:b.y;
    uint64_t ar=(uint64_t)a.x+a.w,br=(uint64_t)b.x+b.w,ab=(uint64_t)a.y+a.h,bb=(uint64_t)b.y+b.h;
    uint64_t r=ar<br?ar:br,bot=ab<bb?ab:bb;
    return (charade_fx_rect){x,y,r>x?(uint32_t)(r-x):0u,bot>y?(uint32_t)(bot-y):0u};
}
static inline charade_fx_rect charade_fx_union(charade_fx_rect a,charade_fx_rect b)
{
    if(!a.w||!a.h)return b;
    if(!b.w||!b.h)return a;
    uint32_t x=a.x<b.x?a.x:b.x,y=a.y<b.y?a.y:b.y;
    /* Only viewport-clipped rectangles reach this helper. */
    uint32_t r=a.x+a.w>b.x+b.w?a.x+a.w:b.x+b.w,bot=a.y+a.h>b.y+b.h?a.y+a.h:b.y+b.h;
    return (charade_fx_rect){x,y,r-x,bot-y};
}
typedef struct charade_fx_transform { double cx,cy,w,h,c,s,kx,ky,radius; } charade_fx_transform;
static inline charade_fx_transform charade_fx_transform_make(const charade_fx_config *cfg,const charade_x_style *s,uint32_t x,uint32_t y,unsigned width)
{
    double w=(double)cfg->cell_w*width,h=cfg->cell_h,a=(double)s->rotation*0.00017453292519943295769,k=s->scale?(double)s->scale/1000.0:1.0;
    return (charade_fx_transform){(double)x*cfg->cell_w+w*0.5,(double)y*cfg->cell_h+h*0.5-(double)s->baseline*h/1000.0,w,h,cos(a),sin(a),s->mirror&1u?-k:k,s->mirror&2u?-k:k,(double)s->glow*h/16.0};
}
static inline uint32_t charade_fx_bound(double x,uint32_t max){return x<=0.0?0u:x>=(double)max?max:(uint32_t)x;}
static inline charade_fx_rect charade_fx_ink_bounds(charade_fx_transform t,uint32_t vw,uint32_t vh)
{
    double hw=0.5*(fabs(t.c*t.kx)*t.w+fabs(t.s*t.ky)*t.h)+t.radius+1.0;
    double hh=0.5*(fabs(t.s*t.kx)*t.w+fabs(t.c*t.ky)*t.h)+t.radius+1.0;
    uint32_t x=charade_fx_bound(floor(t.cx-hw),vw),y=charade_fx_bound(floor(t.cy-hh),vh);
    uint32_t r=charade_fx_bound(ceil(t.cx+hw),vw),b=charade_fx_bound(ceil(t.cy+hh),vh);
    return (charade_fx_rect){x,y,r-x,b-y};
}
static inline void charade_fx_local(charade_fx_transform t,double x,double y,double *u,double *v)
{
    x-=t.cx;y-=t.cy;*u=(t.c*x+t.s*y)/(t.kx*t.w)+0.5;*v=(-t.s*x+t.c*y)/(t.ky*t.h)+0.5;
}
static inline bool charade_fx_mask_valid(charade_fx_mask m)
{
    if(!m.w||!m.h)return !m.w&&!m.h&&!m.data&&!m.stride&&!m.cap;
    return m.data&&m.w<=4096u&&m.h<=4096u&&m.stride>=m.w&&m.h<=m.cap/m.stride;
}
/* Nearest coverage sample, zero outside the logical owner box. */
static inline float charade_fx_sample(charade_fx_mask m,charade_fx_transform t,double x,double y)
{
    double u,v;charade_fx_local(t,x,y,&u,&v);
    if(!m.w||u<0.0||v<0.0||u>=1.0||v>=1.0)return 0.0f;
    return (float)m.data[(size_t)(v*m.h)*m.stride+(size_t)(u*m.w)]/255.0f;
}
/* Integral image of the transformed glyph coverage, including off-viewport
 * ink (which can contribute to visible glow). A bounded mixture of three box
 * filters gives a smooth-ish finite-support halo, not a Gaussian claim.
 * One scratch image per glyph, reused across the frame. */
typedef struct charade_fx_integral { int32_t x,y;uint32_t w,h;uint64_t *sum; } charade_fx_integral;
static inline charade_fx_integral charade_fx_integral_shape(charade_fx_transform t)
{
    double hw=0.5*(fabs(t.c*t.kx)*t.w+fabs(t.s*t.ky)*t.h)+1.0;
    double hh=0.5*(fabs(t.s*t.kx)*t.w+fabs(t.c*t.ky)*t.h)+1.0;
    int32_t x=(int32_t)floor(t.cx-hw),y=(int32_t)floor(t.cy-hh);
    return (charade_fx_integral){x,y,(uint32_t)((int32_t)ceil(t.cx+hw)-x),(uint32_t)((int32_t)ceil(t.cy+hh)-y),NULL};
}
static inline size_t charade_fx_integral_words(charade_fx_integral a){return ((size_t)a.w+1u)*((size_t)a.h+1u);}
static inline void charade_fx_integral_build(charade_fx_integral *a,charade_fx_mask mask,charade_fx_transform t,uint64_t *scratch)
{
    a->sum=scratch;size_t stride=(size_t)a->w+1u;memset(scratch,0,stride*sizeof(*scratch));
    for(uint32_t y=0;y<a->h;++y){uint64_t run=0;uint64_t *row=scratch+(size_t)(y+1u)*stride;const uint64_t *prior=row-stride;row[0]=0;
        for(uint32_t x=0;x<a->w;++x){run+=(uint64_t)(charade_fx_sample(mask,t,(double)a->x+x+0.5,(double)a->y+y+0.5)*255.0f+0.5f);row[x+1u]=run+prior[x+1u];}}
}
static inline uint32_t charade_fx_index(int64_t x,uint32_t n){return x<=0?0u:x>=n?n:(uint32_t)x;}
static inline float charade_fx_box(const charade_fx_integral *a,uint32_t x,uint32_t y,unsigned rad)
{
    int64_t cx=(int64_t)x-a->x,cy=(int64_t)y-a->y;
    uint32_t x0=charade_fx_index(cx-rad,a->w),x1=charade_fx_index(cx+rad+1u,a->w);
    uint32_t y0=charade_fx_index(cy-rad,a->h),y1=charade_fx_index(cy+rad+1u,a->h);
    size_t stride=(size_t)a->w+1u;const uint64_t *s=a->sum;
    uint64_t sum=(s[(size_t)y1*stride+x1]-s[(size_t)y1*stride+x0])-(s[(size_t)y0*stride+x1]-s[(size_t)y0*stride+x0]);
    double d=2.0*rad+1.0;return (float)((double)sum/(255.0*d*d));
}
static inline float charade_fx_glow(const charade_fx_integral *a,uint32_t x,uint32_t y,double radius)
{
    unsigned rad=(unsigned)ceil(radius),r2=(rad*2u+2u)/3u,r1=(rad+2u)/3u;
    return 0.25f*charade_fx_box(a,x,y,rad)+0.35f*charade_fx_box(a,x,y,r2)+0.40f*charade_fx_box(a,x,y,r1);
}
/* Query scratch upper bound for this committed frame. No glyph callbacks.
 * A future frame can require more; caller must query or provision for its own
 * style limits. The result is in uint64_t words. */
static inline charade_status charade_fx_scratch_words(const charade_x_receiver *r,const charade_fx_config *cfg,size_t *out)
{
    if(!r||!cfg||!out)return CHARADE_ERR_NULL;
    if(!r->epoch||!charade_fx_config_valid(cfg))return CHARADE_ERR_STATE;
    size_t need=0;const charade_x_bank *b=r->bank+r->active;
    for(uint32_t y=0;y<r->height;++y)for(uint32_t x=0;x<r->width;++x){charade_cell8 c=r->front[(size_t)y*r->width+x];const charade_x_style *s=b->styles+c.style;
        if(c.flags||c.glyph==' '||!s->glow||!s->glow_rgba[3]||(s->base.attrs&CHARADE_ATTR_CONCEAL))continue;
        size_t n=charade_fx_integral_words(charade_fx_integral_shape(charade_fx_transform_make(cfg,s,x,y,c.width)));if(n>need)need=n;}
    *out=need;return CHARADE_OK;
}
static inline bool charade_fx_decoration(const charade_x_style *s,charade_fx_transform t,double x,double y)
{
    double u,v;charade_fx_local(t,x,y,&u,&v);if(u<0.0||u>=1.0||v<0.0||v>=1.0)return false;
    double thick=1.0/t.h;if(thick>0.12)thick=0.12;
    if((s->base.attrs&CHARADE_ATTR_STRIKE)&&fabs(v-0.52)<=thick*0.5)return true;
    if((s->base.attrs&CHARADE_ATTR_OVERLINE)&&fabs(v-0.08)<=thick*0.5)return true;
    unsigned d=s->decoration?s->decoration:((s->base.attrs&CHARADE_ATTR_UNDERLINE)?1u:0u);
    if(!d)return false;
    if(d==5u)return fabs(v-(0.88+0.04*sin(u*t.w*1.5707963267948966)))<=thick*0.5;
    if(d==2u)return fabs(v-0.80)<=thick*0.5||fabs(v-0.94)<=thick*0.5;
    if(fabs(v-0.90)>thick*0.5)return false;
    if(d==3u)return fmod(u*t.w,4.0)<1.5;
    if(d==4u)return fmod(u*t.w,8.0)<5.0;
    return true;
}
static inline const charade_x_paint *charade_fx_paint_ref(const charade_x_bank *b,uint16_t id){return id==CHARADE_X_PAINT_NONE?NULL:b->paints+id;}
/* Reconstruct a pixel region from a committed receiver. On provider error the
 * region may be partially repainted; do not publish it until a successful
 * retry. Outside clip never modified. Background pass then row-major ink
 * (glow, glyph, decoration); effect overspill is viewport-clipped. The cursor
 * is a separate host overlay. Surface pitch/capacity are in pixels. */
static inline charade_status charade_fx_render(const charade_x_receiver *r,const charade_fx_config *cfg,
    charade_fx_surface dst,charade_fx_rect clip,charade_fx_time time)
{
    if(!r||!cfg||!dst.pixels)return CHARADE_ERR_NULL;
    if(!r->epoch||!charade_fx_config_valid(cfg))return CHARADE_ERR_STATE;
    uint32_t vw=(uint32_t)r->width*cfg->cell_w,vh=(uint32_t)r->height*cfg->cell_h;
    if(dst.w!=vw||dst.h!=vh||dst.stride<vw||!dst.stride||vh>dst.cap/dst.stride)return CHARADE_ERR_CAPACITY;
    clip=charade_fx_intersect(clip,(charade_fx_rect){0,0,vw,vh});if(!clip.w||!clip.h)return CHARADE_OK;
    uint32_t right=clip.x+clip.w,bottom=clip.y+clip.h;
    const charade_x_bank *bank=r->bank+r->active;
    charade_fx_pixel base=charade_fx_color(charade_color_default(),cfg->bg);
    /* Backgrounds use the untransformed logical owner box, also for wide pairs. */
    for(uint32_t y=clip.y/cfg->cell_h;y<=(bottom-1u)/cfg->cell_h;++y){
        for(uint32_t x=clip.x/cfg->cell_w;x<=(right-1u)/cfg->cell_w;++x){
            charade_cell8 c=r->front[(size_t)y*r->width+x];uint32_t owner=x;unsigned width=c.width;
            if(c.flags==CHARADE_CELL8_CONT){owner=x-1u;width=2u;}
            const charade_x_style *s=bank->styles+c.style;bool rev=(s->base.attrs&CHARADE_ATTR_REVERSE)!=0;
            double phase=charade_fx_phase(s,time);float opacity=(float)s->opacity/255.0f;
            if(s->animation==1u)opacity*=charade_fx_pulse(phase);
            charade_fx_pixel color=rev?charade_fx_color(s->base.fg,cfg->fg):charade_fx_color(s->base.bg,cfg->bg);
            charade_fx_brush b=charade_fx_brush_make(charade_fx_paint_ref(bank,rev?s->fg_paint:s->bg_paint),color,cfg,vw,vh,(double)owner*cfg->cell_w,(double)y*cfg->cell_h,(double)width*cfg->cell_w,cfg->cell_h,s->animation==2u?phase:0.0);
            charade_fx_rect a=charade_fx_intersect(clip,(charade_fx_rect){x*cfg->cell_w,y*cfg->cell_h,cfg->cell_w,cfg->cell_h});
            if(!b.kind){charade_fx_pixel px=charade_fx_over(base,b.stop[0],opacity,s->blend);for(uint32_t j=a.y;j<a.y+a.h;++j)for(uint32_t i=a.x;i<a.x+a.w;++i)dst.pixels[(size_t)j*dst.stride+i]=px;}
            else for(uint32_t j=a.y;j<a.y+a.h;++j)for(uint32_t i=a.x;i<a.x+a.w;++i)dst.pixels[(size_t)j*dst.stride+i]=charade_fx_over(base,charade_fx_brush_sample(&b,(double)i+0.5,(double)j+0.5),opacity,s->blend);
        }
    }
    for(uint32_t y=0;y<r->height;++y)for(uint32_t x=0;x<r->width;++x){
        charade_cell8 c=r->front[(size_t)y*r->width+x];if(c.flags==CHARADE_CELL8_CONT)continue;
        const charade_x_style *s=bank->styles+c.style;if(s->base.attrs&CHARADE_ATTR_CONCEAL)continue;
        bool deco=s->decoration||(s->base.attrs&(CHARADE_ATTR_UNDERLINE|CHARADE_ATTR_STRIKE|CHARADE_ATTR_OVERLINE));
        if(c.glyph==' '&&!deco)continue;
        charade_fx_transform t=charade_fx_transform_make(cfg,s,x,y,c.width);
        charade_fx_rect a=charade_fx_intersect(clip,charade_fx_ink_bounds(t,vw,vh));if(!a.w||!a.h)continue;
        charade_fx_mask mask={0};char text[4];charade_str glyph;
        if(c.glyph&CHARADE_GLYPH_POOL){const charade_glyph_entry *g=bank->glyphs+(c.glyph&~CHARADE_GLYPH_POOL);glyph=(charade_str){g->text,g->len};}
        else{size_t len=charade_compact_scalar_utf8(c.glyph,text);glyph=(charade_str){text,len};}
        if(c.glyph!=' '){charade_status st=cfg->glyph(cfg->ctx,glyph,c.width,s->base.attrs,&mask);if(st!=CHARADE_OK)return st;if(!charade_fx_mask_valid(mask))return CHARADE_ERR_INVALID_ARGUMENT;}
        if(!mask.w&&!deco)continue;
        double phase=charade_fx_phase(s,time);float opacity=(float)s->opacity/255.0f;
        if(s->animation==1u)opacity*=charade_fx_pulse(phase);
        if(s->base.attrs&CHARADE_ATTR_FAINT)opacity*=0.5f;
        bool rev=(s->base.attrs&CHARADE_ATTR_REVERSE)!=0;
        charade_fx_pixel color=rev?charade_fx_color(s->base.bg,cfg->bg):charade_fx_color(s->base.fg,cfg->fg);
        charade_fx_brush b=charade_fx_brush_make(charade_fx_paint_ref(bank,rev?s->bg_paint:s->fg_paint),color,cfg,vw,vh,(double)x*cfg->cell_w,(double)y*cfg->cell_h,t.w,t.h,s->animation==2u?phase:0.0);
        charade_fx_pixel glow=charade_fx_rgba(s->glow_rgba);if(s->animation==3u)glow.a*=charade_fx_pulse(phase);
        charade_fx_integral integral={0};
        if(mask.w&&t.radius>0.0&&glow.a>0.0f&&opacity>0.0f){integral=charade_fx_integral_shape(t);
            if(!cfg->scratch||charade_fx_integral_words(integral)>cfg->scratch_words)return CHARADE_ERR_CAPACITY;
            charade_fx_integral_build(&integral,mask,t,cfg->scratch);}

        bool custom_deco=s->base.underline_color.kind!=CHARADE_COLOR_DEFAULT;
        charade_fx_pixel dc=charade_fx_color(s->base.underline_color,cfg->fg);
        for(uint32_t j=a.y;j<a.y+a.h;++j)for(uint32_t i=a.x;i<a.x+a.w;++i){
            double px=(double)i+0.5,py=(double)j+0.5;charade_fx_pixel *d=dst.pixels+(size_t)j*dst.stride+i;
            if(integral.sum)*d=charade_fx_over(*d,glow,opacity*charade_fx_glow(&integral,i,j,t.radius),s->blend);
            float cov=charade_fx_sample(mask,t,px,py);bool decoration=deco&&charade_fx_decoration(s,t,px,py);
            if(cov>0.0f||decoration){charade_fx_pixel fg=charade_fx_brush_sample(&b,px,py);if(cov>0.0f)*d=charade_fx_over(*d,fg,opacity*cov,s->blend);if(decoration)*d=charade_fx_over(*d,custom_deco?dc:fg,opacity,s->blend);}
        }
    }
    return CHARADE_OK;
}
/* Caller keeps a logical snapshot of the last successfully rasterized frame.
 * Same epoch guarantees old style/glyph IDs are still valid in the receiver.
 * Different epoch/dimensions/config/font/palette require full invalidation;
 * caller passes force=true for config or glyph-provider changes. Cursor is
 * separate. Conservative bounding rectangle; no writes to receiver/snapshot. */
static inline charade_status charade_fx_damage(const charade_x_receiver *r,const charade_fx_config *cfg,
    const charade_cell8 *old,size_t old_cap,uint32_t old_epoch,uint16_t old_w,uint16_t old_h,
    charade_fx_time prev,charade_fx_time now,bool force,charade_fx_rect *out)
{
    if(!r||!cfg||!out)return CHARADE_ERR_NULL;
    if(!r->epoch||!charade_fx_config_valid(cfg))return CHARADE_ERR_STATE;
    uint32_t vw=(uint32_t)r->width*cfg->cell_w,vh=(uint32_t)r->height*cfg->cell_h;
    if(force||old_epoch!=r->epoch||old_w!=r->width||old_h!=r->height){*out=(charade_fx_rect){0,0,vw,vh};return CHARADE_OK;}
    if(!old)return CHARADE_ERR_NULL;
    if(old_cap<(size_t)old_w*old_h)return CHARADE_ERR_CAPACITY;
    charade_fx_rect damage={0};const charade_x_bank *b=r->bank+r->active;
    for(uint32_t y=0;y<r->height;++y)for(uint32_t x=0;x<r->width;++x){
        size_t i=(size_t)y*r->width+x;charade_cell8 a=old[i],z=r->front[i];
        if(!charade_x_token_valid(b,r->styles,r->glyphs,a))return CHARADE_ERR_INVALID_ARGUMENT;
        bool changed=!charade_compact_cell_equal(a,z);const charade_x_style *s=b->styles+z.style;
        if(!changed&&charade_fx_phase(s,prev)==charade_fx_phase(s,now))continue;
        damage=charade_fx_union(damage,(charade_fx_rect){x*cfg->cell_w,y*cfg->cell_h,cfg->cell_w,cfg->cell_h});
        /* A continuation's owner can extend well outside this cell. Mark both
         * owners for every changed token, even on a continuation-only edit. */
        for(unsigned k=0;k<2u;++k){const charade_cell8 *grid=k?r->front:old;charade_cell8 c=grid[i];uint32_t ox=x;
            if(c.flags==CHARADE_CELL8_CONT){if(!x)return CHARADE_ERR_INVALID_ARGUMENT;--ox;c=grid[i-1u];}
            if(!charade_x_token_valid(b,r->styles,r->glyphs,c)||c.flags)return CHARADE_ERR_INVALID_ARGUMENT;
            damage=charade_fx_union(damage,charade_fx_ink_bounds(charade_fx_transform_make(cfg,b->styles+c.style,ox,y,c.width),vw,vh));
        }
    }
    *out=damage;return CHARADE_OK;
}
/* Small host-side retained raster adapter. Caller owns snapshot and surface;
 * neither may alias receiver buffers or scratch. A failed repaint leaves
 * the snapshot/time unchanged and forces a full retry. Do not display a
 * partially updated destination. Pass force on palette/font/config changes
 * and when reinitializing a receiver at the same address (new session).
 * Reinitialize the client before destroying a receiver it references.
 * The host timestamps the first committed frame of each epoch and supplies
 * elapsed time (not wall clock). No implicit transport I/O or allocations. */
typedef struct charade_fx_client {
    charade_cell8 *snapshot;size_t cap;
    uint32_t epoch,seq;uint16_t w,h;
    charade_fx_time time;
    charade_fx_pixel *surface;size_t pitch;
    const charade_x_receiver *receiver;
    bool valid,animated;
} charade_fx_client;
static inline charade_status charade_fx_client_init(charade_fx_client *c,charade_cell8 *snapshot,size_t cap)
{
    if(!c||!snapshot)return CHARADE_ERR_NULL;
    if(!cap||cap>SIZE_MAX/sizeof(*snapshot))return CHARADE_ERR_CAPACITY;
    *c=(charade_fx_client){.snapshot=snapshot,.cap=cap};return CHARADE_OK;
}
static inline charade_status charade_fx_client_present(charade_fx_client *c,const charade_x_receiver *r,
    const charade_fx_config *cfg,charade_fx_surface dst,charade_fx_time time,bool force,charade_fx_rect *dirty)
{
    if(!c||!r||!cfg||!dirty||!dst.pixels)return CHARADE_ERR_NULL;
    if(!c->snapshot||!r->epoch||!charade_fx_config_valid(cfg))return CHARADE_ERR_STATE;
    size_t n=(size_t)r->width*r->height;if(n>c->cap)return CHARADE_ERR_CAPACITY;
    uint32_t vw=(uint32_t)r->width*cfg->cell_w,vh=(uint32_t)r->height*cfg->cell_h;
    if(dst.w!=vw||dst.h!=vh||dst.stride<vw||!dst.stride||vh>dst.cap/dst.stride)return CHARADE_ERR_CAPACITY;
    force=force||!c->valid||c->receiver!=r||c->seq>r->seq||c->surface!=dst.pixels||c->pitch!=dst.stride||c->epoch!=r->epoch||c->w!=r->width||c->h!=r->height;
    bool new_frame=c->epoch!=r->epoch||c->seq!=r->seq;
    if(!force&&!new_frame&&(!c->animated||(c->time.elapsed_ms==time.elapsed_ms&&c->time.reduced_motion==time.reduced_motion))){*dirty=(charade_fx_rect){0};return CHARADE_OK;}
    charade_fx_rect rect;charade_status st=charade_fx_damage(r,cfg,c->snapshot,c->cap,c->epoch,c->w,c->h,c->time,time,force,&rect);
    if(st!=CHARADE_OK)return st;
    st=charade_fx_render(r,cfg,dst,rect,time);if(st!=CHARADE_OK){c->valid=false;return st;}
    if(new_frame||force){memcpy(c->snapshot,r->front,n*sizeof(*c->snapshot));c->animated=false;
        const charade_x_bank *b=r->bank+r->active;
        for(size_t i=0;i<n;++i)if(b->styles[r->front[i].style].animation){c->animated=true;break;}}
    c->epoch=r->epoch;c->seq=r->seq;c->w=r->width;c->h=r->height;c->time=time;c->surface=dst.pixels;c->pitch=dst.stride;c->receiver=r;c->valid=true;*dirty=rect;
    return CHARADE_OK;
}
#endif
