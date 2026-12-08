/* SPDX-License-Identifier: MIT
 * Conservative retained scene reconstruction. Scene invalidation and screen
 * presentation damage are separate maps. No allocation, same thread, no
 * reentry. The caller supplies nodes in back-to-front paint order.
 */
#ifndef CHARADE_SCENE_H_INCLUDED
#define CHARADE_SCENE_H_INCLUDED
#include "charade_paint.h"
typedef charade_status (*charade_scene_paint_fn)(void *ctx,charade_paint *paint,const charade_layout_result *geometry);
typedef struct charade_scene_node {
    const charade_layout_result *geometry;
    charade_scene_paint_fn paint;
    void *ctx;
} charade_scene_node;
/* Repaint maximal consecutive dirty ROWS, not arbitrary horizontal runs:
 * clearing and repainting whole rows ensures wide glyphs crossing a dirty
 * interval are reconstructed correctly, including overlapping layers.
 * Callbacks must be deterministic/idempotent, obey provided clip and not
 * mutate layout, scene order or damage maps directly. Each may run multiple
 * times. On failure canvas may be partially reconstructed, but scene damage
 * remains for retry. Do not present until reconstruction succeeds. Scene
 * map must be distinct/disjoint from backing canvas presentation damage.
 * Only a full root paint view is accepted. On success consume scene damage.
 * Invalidate old/new clips on moves, deletions, order or content changes.
 */
static inline charade_status charade_scene_repaint(charade_paint *root,charade_damage *scene,
    const charade_scene_node *nodes,size_t count,charade_style background)
{
    if(!root||!scene||(!nodes&&count))return CHARADE_ERR_NULL;
    if(root->backend!=CHARADE_PAINT_COMPACT&&root->backend!=CHARADE_PAINT_INLINE)return CHARADE_ERR_INVALID_ARGUMENT;
    if(root->backend==CHARADE_PAINT_COMPACT){const charade_compact_canvas *c=root->canvas.compact;
        if(!c||c->backing_x||c->backing_y||c->width!=c->backing_width||c->height!=c->backing_height)return CHARADE_ERR_INVALID_ARGUMENT;
    }else{const charade_canvas *c=root->canvas.reference;
        if(!c||c->backing_x||c->backing_y||c->width!=c->backing_width||c->height!=c->backing_height)return CHARADE_ERR_INVALID_ARGUMENT;}
    uint32_t w=charade_paint_width(root),h=charade_paint_height(root);
    charade_damage *present=root->backend==CHARADE_PAINT_COMPACT?root->canvas.compact->damage:root->canvas.reference->damage;
    if(scene==present||(present&&scene->words==present->words)||scene->width!=w||scene->height!=h||
       !charade_layout_rect_equal(root->clip,(charade_rect){0,0,w,h}))return CHARADE_ERR_INVALID_ARGUMENT;
    if(charade_damage_empty(scene))return CHARADE_OK;
    for(size_t i=0;i<count;++i)if(!nodes[i].geometry||!nodes[i].paint||!nodes[i].geometry->valid)return CHARADE_ERR_INVALID_ARGUMENT;
    for(uint32_t y=charade_damage_next_row(scene,0);y<h;){
        uint32_t e=y+1u;
        while(e<h&&charade_damage_next_row(scene,e)==e)++e;
        charade_rect band={0,y,w,e-y};charade_paint p;
        charade_status st=charade_paint_fill(root,band," ",1,background);if(st!=CHARADE_OK)return st;
        for(size_t i=0;i<count;++i){const charade_scene_node *n=&nodes[i];
            charade_rect clip=charade_layout_intersect(n->geometry->clip,band);if(!clip.w||!clip.h)continue;
            st=charade_paint_clip(&p,root,clip);if(st==CHARADE_OK)st=n->paint(n->ctx,&p,n->geometry);if(st!=CHARADE_OK)return st;
        }
        y=charade_damage_next_row(scene,e);
    }
    charade_damage_clear(scene);return CHARADE_OK;
}
#endif
