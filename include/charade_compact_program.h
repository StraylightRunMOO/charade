/* SPDX-License-Identifier: MIT
 * Compact-first message loop. Borrowed screen, callback and all event buffers
 * live until program retirement. Same-thread use, no reentry or allocation.
 */
#ifndef CHARADE_COMPACT_PROGRAM_H_INCLUDED
#define CHARADE_COMPACT_PROGRAM_H_INCLUDED
#include "charade_paint.h"
typedef charade_status (*charade_paint_view_fn)(void *model,charade_paint *paint,void *ctx);
typedef struct charade_compact_program {
    charade_program loop;
    charade_compact_screen *screen;
    charade_paint_view_fn view;
    bool retained; /* true: view must reconstruct its own invalid regions */
} charade_compact_program;
static inline charade_status charade_compact_program_render(void *model,void *ctx,void *driver)
{
    charade_compact_program *p=driver; charade_paint paint;
    charade_status st=charade_paint_init(&paint,&p->screen->back);
    if(st==CHARADE_OK&&!p->retained)st=charade_paint_fill(&paint,paint.clip," ",1,charade_style_new());
    if(st==CHARADE_OK)st=p->view(model,&paint,ctx);
    return st==CHARADE_OK?charade_compact_screen_present(p->screen):st;
}
static inline charade_status charade_compact_program_shutdown(void *driver)
{ return charade_compact_screen_shutdown(((charade_compact_program *)driver)->screen); }
/* Initialize with an already initialized compact screen. Config's inline
 * framebuffer/view/output and writer fields are unused. Program must stay at
 * the same address (driver context points to it). Retained=false clears each
 * frame; retained=true lets view implement scene invalidation. */
static inline charade_status charade_compact_program_init(charade_compact_program *p,
    const charade_program_config *config,charade_compact_screen *screen,charade_paint_view_fn view,bool retained)
{
    if(!p||!config||!screen||!view)return CHARADE_ERR_NULL;
    charade_status st=charade_program_init_driven(&p->loop,config,charade_compact_program_render,charade_compact_program_shutdown,p);
    if(st==CHARADE_OK){p->screen=screen;p->view=view;p->retained=retained;}return st;
}
/* Same transactional resize contract as compact screen. Event queue capacity
 * is checked before touching storage; old views become invalid on success. */
static inline charade_status charade_compact_program_resize(charade_compact_program *p,
    charade_cell8 *front,size_t fc,charade_cell8 *back,size_t bc,uint32_t w,uint32_t h,uint32_t stride,charade_damage *d)
{
    if(!p)return CHARADE_ERR_NULL;
    if(p->loop.quitting||p->loop.terminal_error!=CHARADE_OK)return CHARADE_ERR_STATE;
    if(p->loop.event_len>=p->loop.event_cap)return CHARADE_ERR_CAPACITY;
    charade_status st=charade_compact_screen_resize(p->screen,front,fc,back,bc,w,h,stride,d);
    if(st!=CHARADE_OK)return st;
    charade_msg msg={0};msg.type=CHARADE_MSG_RESIZE;msg.as.resize.width=w;msg.as.resize.height=h;
    return charade_program_send(&p->loop,msg);
}
#endif
