/* SPDX-License-Identifier: MIT
 * Exclusive CHARADE-X compact screen driver. Caller-owned storage, same thread,
 * no reentry. Writer success is submission, not a remote acknowledgement.
 */
#ifndef CHARADE_X_SCREEN_H_INCLUDED
#define CHARADE_X_SCREEN_H_INCLUDED
#include "charade_x.h"
#include "charade_compact_program.h"
typedef struct charade_x_sender {
    charade_x_limits limits;
    charade_x_mode mode;
    charade_compact_screen *screen;
    const charade_compact *pool;
    const charade_x_paint *paints;
    const charade_x_style *extensions;
    charade_x_style *variant_storage;
    size_t variant_cap;
    const charade_compact *variant_pool;
    size_t paint_count,extension_count,styles_sent,glyphs_sent,paints_sent;
    uint32_t epoch,seq;
    uint16_t width,height;
    charade_x_cursor cursor;
    bool reset,failed;
    size_t last_bytes;
} charade_x_sender;
/* Bind initialized compact screen, exclusive use until session ends. */
static inline charade_status charade_x_sender_init(charade_x_sender *s,charade_compact_screen *screen,
    charade_x_limits l,charade_x_mode mode)
{
    if(!s||!screen||!screen->terminal.write||!screen->terminal.output)return CHARADE_ERR_NULL;
    if(!charade_x_limits_valid(l)||!charade_x_mode_valid(l,mode))return CHARADE_ERR_INVALID_ARGUMENT;
    memset(s,0,sizeof(*s));s->screen=screen;s->limits=l;s->mode=mode;s->reset=true;return CHARADE_OK;
}
/* Borrow append-only resources. Extensions indexed by compact style ID;
 * published values immutable. To change published resources request reset. */
static inline charade_status charade_x_sender_resources(charade_x_sender *s,const charade_x_paint *p,size_t np,
    const charade_x_style *styles,size_t ns)
{
    if(!s||(np&&!p)||(ns&&!styles))return CHARADE_ERR_NULL;
    if(np>s->limits.max_paints||ns>s->limits.max_styles)return CHARADE_ERR_CAPACITY;
    if(s->variant_storage){
        if(styles||ns)return CHARADE_ERR_STATE;
        if(np<s->paint_count)return CHARADE_ERR_STATE;
        s->paints=p;s->paint_count=np;return CHARADE_OK;
    }
    if(!s->reset&&(np<s->paints_sent||ns<s->extension_count||
       (ns>s->extension_count&&s->extension_count<s->styles_sent)))return CHARADE_ERR_STATE;
    s->paints=p;s->paint_count=np;s->extensions=styles;s->extension_count=ns;return CHARADE_OK;
}
/* Bind a mutable caller-owned descriptor array for variant interning, before
 * first present. The array is exclusively managed by the sender and must
 * cover the entire pool capacity. Pool and array remain live for the session.
 * Existing plain IDs retain their identity; rich IDs never enter the plain
 * style hash. Single-threaded; no alias with pool backing. */
static inline charade_status charade_x_sender_enable_variants(charade_x_sender *s,charade_x_style *storage,size_t cap)
{
    if(!s||!s->screen||!storage)return CHARADE_ERR_NULL;
    charade_compact *pool=s->screen->back.pool;
    if(s->epoch||s->failed||s->variant_storage||s->extension_count||pool->variant_count)return CHARADE_ERR_STATE;
    if(cap<pool->style_cap||cap>SIZE_MAX/sizeof(*storage))return CHARADE_ERR_CAPACITY;
    s->variant_storage=storage;s->variant_cap=cap;s->variant_pool=pool;s->extensions=storage;
    return CHARADE_OK;
}
static inline charade_status charade_x_sender_sync_variants(charade_x_sender *s)
{
    const charade_compact *p=s->screen->back.pool;
    if(p!=s->variant_pool||p->styles_used<s->extension_count)return CHARADE_ERR_STATE;
    if(p->styles_used>s->variant_cap)return CHARADE_ERR_CAPACITY;
    while(s->extension_count<p->styles_used){size_t i=s->extension_count++;s->variant_storage[i]=charade_x_style_plain(p->styles[i]);}
    return CHARADE_OK;
}
/* Intern an immutable rich descriptor, keyed by canonical wire bytes. O(S)
 * reference lookup, not intended per glyph; cache the returned 16-bit ID.
 * Existing ANSI-only drawing continues to use the ordinary style hash.
 * No new ID on failure; sync may populate existing plain descriptors. */
static inline charade_status charade_x_sender_variant(charade_x_sender *s,const charade_x_style *style,uint16_t *id)
{
    if(!s||!style||!id)return CHARADE_ERR_NULL;
    if(!s->variant_storage||s->failed)return CHARADE_ERR_STATE;
    if(!charade_x_style_valid(s->limits,style,s->paint_count))return CHARADE_ERR_INVALID_ARGUMENT;
    charade_status st=charade_x_sender_sync_variants(s);if(st!=CHARADE_OK)return st;
    uint8_t key[CHARADE_X_STYLE_BYTES],other[CHARADE_X_STYLE_BYTES];charade_x_style_write(key,style);
    for(size_t i=0;i<s->extension_count;++i){charade_x_style_write(other,s->extensions+i);if(!memcmp(key,other,sizeof key)){*id=(uint16_t)i;return CHARADE_OK;}}
    charade_compact *p=s->screen->back.pool;size_t i=p->styles_used;
    if(i>=p->style_cap||i>=s->limits.max_styles)return CHARADE_ERR_CAPACITY;
    p->styles[i]=style->base;s->variant_storage[i]=*style;++p->styles_used;++p->variant_count;++s->extension_count;*id=(uint16_t)i;return CHARADE_OK;
}
/* Construct a token with an existing rich ID; output unmodified on failure.
 * Input is one grapheme, not a run. Same epoch/lifetime as ordinary tokens. */
static inline charade_status charade_x_variant_token(charade_compact *pool,uint16_t id,const char *text,size_t len,charade_cell8 *out)
{
    if(!pool||!out||(!text&&len))return CHARADE_ERR_NULL;
    if(id>=pool->styles_used)return CHARADE_ERR_BOUNDS;
    charade_cell c;charade_status st=charade_cell_make(&c,text,len,pool->styles[id]);
    return st==CHARADE_OK?charade_compact_encode_style(pool,&c,id,out):st;
}
/* Draw rich text through a compact paint view. Same clipping, tabs, newline,
 * partial-write and same-pool contracts as charade_paint_text. The inline
 * backend has no variant IDs; use its ordinary fallback style explicitly. */
static inline charade_status charade_x_paint_variant_text(charade_paint *p,uint32_t x,uint32_t y,
    const char *text,size_t len,uint16_t id,uint32_t *next_x)
{
    if(!p||(!text&&len))return CHARADE_ERR_NULL;
    if(p->backend!=CHARADE_PAINT_COMPACT)return CHARADE_ERR_UNSUPPORTED;
    charade_compact_canvas *cv=p->canvas.compact;if(id>=cv->pool->styles_used)return CHARADE_ERR_BOUNDS;
    uint32_t origin=x;size_t off=0;
    while(off<len&&(uint64_t)y<(uint64_t)p->clip.y+p->clip.h){
        if(text[off]=='\r'||text[off]=='\n'){if(text[off++]=='\r'&&off<len&&text[off]=='\n')++off;if(y==UINT32_MAX)break;++y;x=origin;continue;}
        if(text[off]=='\t'){unsigned n=4u-(x-origin)%4u;++off;while(n--){if(x>=p->clip.x&&x-p->clip.x<p->clip.w&&y>=p->clip.y&&y-p->clip.y<p->clip.h){charade_status st=charade_compact_canvas_put_token(cv,x,y,(charade_cell8){' ',id,1,0});if(st!=CHARADE_OK)return st;}if(x<UINT32_MAX)++x;}continue;}
        charade_cluster c;charade_status st=charade_grapheme_next(text,len,off,&c);if(st!=CHARADE_OK)return st;
        if(c.width>0){uint32_t w=(uint32_t)c.width;
            if(x>=p->clip.x&&x-p->clip.x<p->clip.w&&w<=p->clip.w-(x-p->clip.x)&&y>=p->clip.y&&y-p->clip.y<p->clip.h){
                charade_cell8 token;st=charade_x_variant_token(cv->pool,id,text+off,c.len,&token);if(st!=CHARADE_OK)return st;
                st=charade_compact_canvas_put_token(cv,x,y,token);if(st!=CHARADE_OK)return st;}
            x=charade_layout_sat((uint64_t)x+w);}off+=c.len;
    }
    if(next_x)*next_x=x;
    return CHARADE_OK;
}
/* Next frame is a complete keyframe in a new epoch. */
static inline void charade_x_sender_request_reset(charade_x_sender *s){if(s)s->reset=true;}
static inline bool charade_x_cursor_equal(charade_x_cursor a,charade_x_cursor b)
{return a.x==b.x&&a.y==b.y&&a.visible==b.visible&&a.shape==b.shape;}
static inline bool charade_x_ascii_cell(charade_cell8 c,uint16_t sid)
{return !c.flags&&c.width==1u&&c.style==sid&&c.glyph>=0x20u&&c.glyph<=0x7eu;}
static inline charade_status charade_x_encode_run(charade_x_encoder *e,uint16_t x,uint16_t y,const charade_cell8 *row,uint16_t n)
{
    uint8_t p[CHARADE_X_RECORD_MAX];unsigned max=(e->limits.max_record-7u)/8u;
    for(unsigned i=0;i<n;){unsigned k=n-i;bool repeat=false;
        if(e->limits.features&CHARADE_X_RLE){unsigned j=1;while(j<k&&charade_compact_cell_equal(row[i],row[i+j]))++j;
            if(j>=2u){repeat=true;k=j;}}
        if((e->limits.features&CHARADE_X_ASCII)&&charade_x_ascii_cell(row[i],row[i].style)&&(!repeat||k<6u)){
            unsigned count=n-i,limit=e->limits.max_record-9u;if(count>limit)count=limit;
            unsigned j=1;while(j<count&&charade_x_ascii_cell(row[i+j],row[i].style)){
                if((e->limits.features&CHARADE_X_RLE)&&j+5u<count&&charade_compact_cell_equal(row[i+j],row[i+j+1u])&&charade_compact_cell_equal(row[i+j],row[i+j+2u])&&charade_compact_cell_equal(row[i+j],row[i+j+3u])&&charade_compact_cell_equal(row[i+j],row[i+j+4u])&&charade_compact_cell_equal(row[i+j],row[i+j+5u]))break;
                ++j;}
            /* One isolated ASCII token is cheaper than a literal record, but
             * do not fragment mixed-style literal runs into singleton records. */
            if(j>=2u||n-i==1u){charade_x_u16(p,(uint16_t)(x+i));charade_x_u16(p+2,y);charade_x_u16(p+4,(uint16_t)j);p[6]=2;
                charade_x_u16(p+7,row[i].style);for(unsigned t=0;t<j;++t)p[9u+t]=(uint8_t)row[i+t].glyph;
                charade_status st=charade_x_record(e,CHARADE_X_RUN,p,9u+j);if(st!=CHARADE_OK)return st;i+=j;continue;}
        }
        if(!repeat&&k>max)k=max;
        if(!repeat&&(e->limits.features&(CHARADE_X_RLE|CHARADE_X_ASCII))){
            for(unsigned j=1;j+1u<k;++j){
                bool ascii=(e->limits.features&CHARADE_X_ASCII)&&charade_x_ascii_cell(row[i+j],row[i+j].style)&&charade_x_ascii_cell(row[i+j+1u],row[i+j].style);
                bool repeated=(e->limits.features&CHARADE_X_RLE)&&j+2u<k&&charade_compact_cell_equal(row[i+j],row[i+j+1u])&&charade_compact_cell_equal(row[i+j],row[i+j+2u]);
                if(ascii||repeated){k=j;break;}
            }
        }
        charade_x_u16(p,(uint16_t)(x+i));charade_x_u16(p+2,y);charade_x_u16(p+4,(uint16_t)k);p[6]=(uint8_t)repeat;
        for(unsigned j=0;j<(repeat?1u:k);++j)charade_x_cell_write(p+7u+8u*j,row[i+j]);
        charade_status st=charade_x_record(e,CHARADE_X_RUN,p,7u+8u*(repeat?1u:k));if(st!=CHARADE_OK)return st;i+=k;
    }return CHARADE_OK;
}
/* Uniform screen candidate, including padded grids. Narrow only: wide-pair
 * repair remains explicit via RUN. All compared tokens are in one epoch. */
static inline bool charade_x_uniform(const charade_compact_canvas *cv,charade_cell8 t)
{
    for(uint32_t y=0;y<cv->height;++y)for(uint32_t x=0;x<cv->width;++x)
        if(!charade_compact_cell_equal(cv->cells[(size_t)y*cv->stride+x],t))return false;
    return true;
}
/* Validation/capacity error leaves snapshot and damage unchanged. Failed
 * writer poisons sender; reconnect. Raw mutations must mark complete damage. */
static inline charade_status charade_x_sender_present(charade_x_sender *s,bool full)
{
    if(!s||!s->screen)return CHARADE_ERR_NULL;
    if(s->failed)return CHARADE_ERR_STATE;
    if(s->variant_storage){charade_status sync=charade_x_sender_sync_variants(s);if(sync!=CHARADE_OK)return sync;}
    charade_compact_screen *screen=s->screen;charade_screen *t=&screen->terminal;
    charade_compact_canvas *back=&screen->back,*front=&screen->front;const charade_compact *pool=back->pool;
    charade_x_limits l=s->limits;uint32_t w=back->width,h=back->height;
    bool reset=s->reset||w!=s->width||h!=s->height||!s->epoch;
    if(!w||!h||w>l.max_width||h>l.max_height||(uint64_t)w*h>l.max_cells||
       pool->styles_used>l.max_styles||pool->glyphs_used>l.max_glyphs||s->paint_count>l.max_paints)return CHARADE_ERR_CAPACITY;
    if(!reset&&(pool!=s->pool||pool->styles_used<s->styles_sent||pool->glyphs_used<s->glyphs_sent))return CHARADE_ERR_STATE;
    if(s->seq==UINT32_MAX||(reset&&s->epoch==UINT32_MAX))return CHARADE_ERR_STATE;
    charade_damage *map=back->damage;const charade_damage *d=map;
    if(reset||full||(d&&charade_damage_dense(d)))d=NULL;
    charade_x_cursor cur={0};if(t->cursor_requested&&t->cursor_visible){
        if(t->cursor_x>=w||t->cursor_y>=h||(unsigned)t->cursor_shape>6u)return CHARADE_ERR_INVALID_ARGUMENT;
        cur=(charade_x_cursor){(uint16_t)t->cursor_x,(uint16_t)t->cursor_y,1,(uint8_t)t->cursor_shape};}
    size_t ns=reset?0:s->styles_sent,ng=reset?0:s->glyphs_sent,np=reset?0:s->paints_sent;
    bool resources=ns!=pool->styles_used||ng!=pool->glyphs_used||np!=s->paint_count;
    if(!reset&&!resources&&d&&charade_damage_empty(d)&&charade_x_cursor_equal(cur,s->cursor)){s->last_bytes=0;return CHARADE_OK;}
    charade_x_encoder e;charade_status st=charade_x_encoder_init(&e,l,s->mode,t->output,t->output_cap);if(st!=CHARADE_OK)return st;
    uint32_t epoch=s->epoch+(reset?1u:0u),seq=s->seq+1u;uint8_t p[CHARADE_X_STYLE_BYTES+CHARADE_CELL_TEXT_CAP+8u];
    charade_x_u32(p,epoch);charade_x_u32(p+4,seq);charade_x_u16(p+8,(uint16_t)w);charade_x_u16(p+10,(uint16_t)h);
    st=charade_x_record(&e,CHARADE_X_BEGIN,p,12u);if(st!=CHARADE_OK)return st;
    for(size_t i=np;i<s->paint_count;++i){if(!charade_x_paint_valid(l,s->paints+i))return CHARADE_ERR_INVALID_ARGUMENT;
        charade_x_u16(p,(uint16_t)i);charade_x_paint_write(p+2,s->paints+i);st=charade_x_record(&e,CHARADE_X_PAINT,p,2u+CHARADE_X_PAINT_BYTES);if(st!=CHARADE_OK)return st;}
    for(size_t i=ns;i<pool->styles_used;++i){charade_x_style a=i<s->extension_count?s->extensions[i]:charade_x_style_plain(pool->styles[i]);
        if(!charade_style_equal(a.base,pool->styles[i])||!charade_x_style_valid(l,&a,s->paint_count))return CHARADE_ERR_INVALID_ARGUMENT;
        charade_x_u16(p,(uint16_t)i);charade_x_style_write(p+2,&a);st=charade_x_record(&e,CHARADE_X_STYLE,p,2u+CHARADE_X_STYLE_BYTES);if(st!=CHARADE_OK)return st;}
    for(size_t i=ng;i<pool->glyphs_used;++i){const charade_glyph_entry *g=pool->glyphs+i;charade_cell c={0};
        if(g->len>l.glyph_bytes)return CHARADE_ERR_CAPACITY;
        c.len=g->len;c.width=g->width;memcpy(c.text,g->text,g->len);if(!charade_cell_glyph_valid(&c))return CHARADE_ERR_INVALID_UTF8;
        charade_x_u16(p,(uint16_t)i);p[2]=g->width;p[3]=g->len;memcpy(p+4,g->text,g->len);st=charade_x_record(&e,CHARADE_X_GLYPH,p,4u+g->len);if(st!=CHARADE_OK)return st;}
    bool changed=false,rect_encoded=false;
    if(!d&&(l.features&CHARADE_X_RECT)){
        charade_cell8 c=back->cells[0];
        if(c.width==1u&&!c.flags&&charade_compact_token_valid(pool,c)&&charade_x_uniform(back,c)){
            rect_encoded=true;changed=reset||!charade_x_uniform(front,c);
            if(changed){charade_x_u16(p,0);charade_x_u16(p+2,0);charade_x_u16(p+4,(uint16_t)w);charade_x_u16(p+6,(uint16_t)h);charade_x_cell_write(p+8,c);
                st=charade_x_record(&e,CHARADE_X_FILL_RECT,p,16u);if(st!=CHARADE_OK)return st;}
        }
    }
    if(!rect_encoded)for(uint32_t y=charade_compact_row(d,0);y<h;y=charade_compact_row(d,y+1u)){
        const charade_cell8 *b=back->cells+(size_t)y*back->stride,*f=front->cells+(size_t)y*front->stride;
        uint32_t a=0,end=0;while(charade_compact_run(d,w,y,end,&a,&end)){
            if(!charade_compact_run_valid(pool,b,w,a,end))return CHARADE_ERR_INVALID_ARGUMENT;
            for(uint32_t x=a;x<end;){if(!reset&&charade_compact_cell_equal(b[x],f[x])){++x;continue;}
                uint32_t j=x+1u;while(j<end&&(reset||!charade_compact_cell_equal(b[j],f[j])))++j;
                st=charade_x_encode_run(&e,(uint16_t)x,(uint16_t)y,b+x,(uint16_t)(j-x));if(st!=CHARADE_OK)return st;changed=true;x=j;}
        }
    }
    if(!reset&&!changed&&!resources&&charade_x_cursor_equal(cur,s->cursor)){if(map)charade_damage_clear(map);s->last_bytes=0;return CHARADE_OK;}
    charade_x_u16(p,cur.x);charade_x_u16(p+2,cur.y);p[4]=cur.visible;p[5]=cur.shape;
    st=charade_x_record(&e,CHARADE_X_CURSOR,p,6u);if(st!=CHARADE_OK)return st;
    charade_x_u32(p,seq);st=charade_x_record(&e,CHARADE_X_COMMIT,p,4u);if(st!=CHARADE_OK)return st;
    st=t->write(t->write_ctx,e.out.data,e.out.len);if(st!=CHARADE_OK){s->failed=true;return st;}
    for(uint32_t y=charade_compact_row(d,0);y<h;y=charade_compact_row(d,y+1u)){
        uint32_t a=0,end=0;while(charade_compact_run(d,w,y,end,&a,&end))memcpy(front->cells+(size_t)y*front->stride+a,back->cells+(size_t)y*back->stride+a,(size_t)(end-a)*sizeof(charade_cell8));}
    s->pool=pool;s->styles_sent=pool->styles_used;s->glyphs_sent=pool->glyphs_used;s->paints_sent=s->paint_count;
    s->epoch=epoch;s->seq=seq;s->width=(uint16_t)w;s->height=(uint16_t)h;s->cursor=cur;s->reset=false;s->last_bytes=e.out.len;
    if(map)charade_damage_clear(map);
    return CHARADE_OK;
}
/* Rebind storage and force a keyframe even if dimensions are unchanged.
 * Same capacity/ownership contract as compact_screen_resize. */
static inline charade_status charade_x_sender_resize(charade_x_sender *s,
    charade_cell8 *front,size_t fc,charade_cell8 *back,size_t bc,uint32_t w,uint32_t h,uint32_t stride,charade_damage *d)
{
    if(!s||!s->screen)return CHARADE_ERR_NULL;
    if(s->failed)return CHARADE_ERR_STATE;
    if(!w||!h||w>s->limits.max_width||h>s->limits.max_height||(uint64_t)w*h>s->limits.max_cells)return CHARADE_ERR_CAPACITY;
    charade_status st=charade_compact_screen_resize(s->screen,front,fc,back,bc,w,h,stride,d);
    if(st==CHARADE_OK)s->reset=true;
    return st;
}
/* Driver uses existing compact callbacks, no ANSI mode setup or shutdown. */
typedef struct charade_x_program {charade_program loop;charade_x_sender *sender;charade_paint_view_fn view;bool retained;} charade_x_program;
static inline charade_status charade_x_program_render(void *model,void *ctx,void *driver)
{
    charade_x_program *p=driver;charade_paint paint;charade_status st=charade_paint_init(&paint,&p->sender->screen->back);
    if(st==CHARADE_OK&&!p->retained)st=charade_paint_fill(&paint,paint.clip," ",1,charade_style_new());
    if(st==CHARADE_OK)st=p->view(model,&paint,ctx);
    return st==CHARADE_OK?charade_x_sender_present(p->sender,false):st;
}
static inline charade_status charade_x_program_shutdown(void *driver){(void)driver;return CHARADE_OK;}
static inline charade_status charade_x_program_init(charade_x_program *p,const charade_program_config *config,charade_x_sender *sender,charade_paint_view_fn view,bool retained)
{
    if(!p||!config||!sender||!view)return CHARADE_ERR_NULL;
    charade_status st=charade_program_init_driven(&p->loop,config,charade_x_program_render,charade_x_program_shutdown,p);
    if(st==CHARADE_OK){p->sender=sender;p->view=view;p->retained=retained;}return st;
}
/* As with compact_program_resize, reserve event capacity before rebinding. */
static inline charade_status charade_x_program_resize(charade_x_program *p,
    charade_cell8 *front,size_t fc,charade_cell8 *back,size_t bc,uint32_t w,uint32_t h,uint32_t stride,charade_damage *d)
{
    if(!p)return CHARADE_ERR_NULL;
    if(p->loop.quitting||p->loop.terminal_error!=CHARADE_OK)return CHARADE_ERR_STATE;
    if(p->loop.event_len>=p->loop.event_cap)return CHARADE_ERR_CAPACITY;
    charade_status st=charade_x_sender_resize(p->sender,front,fc,back,bc,w,h,stride,d);
    if(st!=CHARADE_OK)return st;
    charade_msg msg={0};msg.type=CHARADE_MSG_RESIZE;msg.as.resize.width=w;msg.as.resize.height=h;
    return charade_program_send(&p->loop,msg);
}
#endif
