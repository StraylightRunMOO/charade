/*
 * charade_compose.h -- stable layered canvas composition and hit testing
 * SPDX-License-Identifier: MIT
 * Include after charade.h. Define CHARADE_IMPLEMENTATION in the same single TU.
 */
#ifndef CHARADE_COMPOSE_H_INCLUDED
#define CHARADE_COMPOSE_H_INCLUDED

#include "charade.h"

#ifdef __cplusplus
extern "C" {
#endif

/** A positioned canvas. Zero-length source cells are transparent. */
typedef struct charade_layer {
    charade_canvas *canvas;
    int32_t x, y;
    int32_t z;
    uint64_t id;
    bool visible;
} charade_layer;

/** Fixed layer and order arrays, both owned by the caller. */
typedef struct charade_compositor {
    _Alignas(64) unsigned char alignment_cookie;
    charade_layer *layers;
    size_t count;
    uint32_t *order;
    size_t order_cap;
    uint64_t composed_cells;
} charade_compositor;

/** Bind a compositor. order_cap must be at least count. */
charade_status charade_compositor_init(charade_compositor *compositor,
                                   charade_layer *layers, size_t count,
                                   uint32_t *order, size_t order_cap);
/** Compose visible layers by stable z-order into dst, with clipping.
 * Initialized source/destination backing storage must be disjoint from dst.
 * Sources must have canonical glyphs. Errors may leave partial output.
 * Caller owns storage; no allocation; same-thread use. */
charade_status charade_compositor_compose(charade_compositor *compositor,
                                      charade_canvas *dst);
/** Compose and produce an exact painted ownership map (packed width*height
 * uint32_t entries; UINT32_MAX means no layer). Caller owns disjoint map and
 * initialized canvas storage. Use canonical source cells; dst must not alias
 * any source. Errors may leave partial output: discard map on error.
 * Clear/rebuild dst before composition if old contents must disappear.
 * Layer order/geometry must stay unchanged while using the map. Same-thread. */
charade_status charade_compositor_compose_indexed(charade_compositor *compositor,
                                              charade_canvas *dst,
                                              uint32_t *owners, size_t owner_cap);
/** Resolve one painted ownership entry; no hit for clipped/erased wide halves.
 * Pass the same destination dimensions and map as the last successful indexed
 * composition; the map and layer geometry must remain unchanged. */
charade_status charade_compositor_hit_painted(const charade_compositor *compositor,
                                         const charade_canvas *dst,
                                         const uint32_t *owners, size_t owner_cap,
                                         uint32_t x, uint32_t y, uint64_t *id,
                                         uint32_t *local_x, uint32_t *local_y);
/** Logical hit test independent of destination or previous composition.
 * Does not model viewport clipping or erasure of a wide glyph by higher layers.
 * Use hit_painted for exact composed ownership. */
charade_status charade_compositor_hit(const charade_compositor *compositor,
                                  int32_t x, int32_t y, uint64_t *id,
                                  uint32_t *local_x, uint32_t *local_y);

#ifdef __cplusplus
}
#endif

#ifdef CHARADE_IMPLEMENTATION
#ifndef CHARADE_COMPOSE_IMPLEMENTED
#define CHARADE_COMPOSE_IMPLEMENTED

#include <string.h>

charade_status charade_compositor_init(charade_compositor *compositor,
                                   charade_layer *layers, size_t count,
                                   uint32_t *order, size_t order_cap)
{
    size_t i;
    if (compositor == NULL || (layers == NULL && count != 0u) ||
        (order == NULL && order_cap != 0u)) return CHARADE_ERR_NULL;
    if (count > order_cap || count > UINT32_MAX) return CHARADE_ERR_CAPACITY;
    compositor->layers = layers;
    compositor->count = count;
    compositor->order = order;
    compositor->order_cap = order_cap;
    compositor->composed_cells = 0u;
    for (i = 0u; i < count; ++i) order[i] = (uint32_t)i;
    return CHARADE_OK;
}

static void charade__sort_layers(charade_compositor *compositor)
{
    size_t i;
    for (i = 1u; i < compositor->count; ++i) {
        uint32_t value = compositor->order[i];
        int32_t z = compositor->layers[value].z;
        size_t j = i;
        while (j != 0u && (compositor->layers[compositor->order[j - 1u]].z > z ||
            (compositor->layers[compositor->order[j - 1u]].z == z && compositor->order[j - 1u] > value))) {
            compositor->order[j] = compositor->order[j - 1u];
            --j;
        }
        compositor->order[j] = value;
    }
}

static charade_status charade__compose(charade_compositor *compositor,
                                   charade_canvas *dst, uint32_t *owners,
                                   size_t owner_cap)
{
    size_t i;
    uint64_t copied = 0u;
    if (compositor == NULL || dst == NULL) return CHARADE_ERR_NULL;
    if (compositor->count > compositor->order_cap) return CHARADE_ERR_CAPACITY;
    if (owners != NULL) {
        size_t n;
        if (dst->height != 0u && (size_t)dst->width > SIZE_MAX / sizeof(*owners) / dst->height)
            return CHARADE_ERR_CAPACITY;
        n = (size_t)dst->width * dst->height;
        if (n > owner_cap) return CHARADE_ERR_CAPACITY;
        for (i=0;i<n;++i) owners[i] = UINT32_MAX;
    }
    charade__sort_layers(compositor);
    for (i = 0u; i < compositor->count; ++i) {
        uint32_t layer_index = compositor->order[i];
        const charade_layer *layer = &compositor->layers[layer_index];
        uint32_t sy;
        if (!layer->visible) continue;
        if (layer->canvas == NULL) return CHARADE_ERR_NULL;
        if (layer->canvas->width == 0u || dst->width == 0u) continue;
        {
            int64_t left = layer->x, right = left + layer->canvas->width;
            uint32_t sx, dx, count;
            if (right <= 0 || left >= dst->width) continue;
            sx = left < 0 ? (uint32_t)(-left) : 0u;
            dx = left < 0 ? 0u : (uint32_t)left;
            count = layer->canvas->width-sx;
            if (count > dst->width-dx) count = dst->width-dx;
            for (sy = 0u; sy < layer->canvas->height; ++sy) {
                int64_t dy = (int64_t)layer->y + sy;
                charade_status status;
                if (dy < 0 || dy >= dst->height) continue;
                status = charade__blit_row(dst,dx,(uint32_t)dy,
                    layer->canvas->cells+(size_t)sy*layer->canvas->stride+sx,
                    count,owners == NULL ? NULL : owners+(size_t)dy*dst->width,
                    layer_index,&copied);
                if (status != CHARADE_OK) return status;
            }
        }
    }
    compositor->composed_cells = copied;
    return CHARADE_OK;
}

charade_status charade_compositor_compose(charade_compositor *compositor, charade_canvas *dst)
{
    return charade__compose(compositor,dst,NULL,0);
}

charade_status charade_compositor_compose_indexed(charade_compositor *compositor,
                                              charade_canvas *dst,
                                              uint32_t *owners, size_t owner_cap)
{
    if (dst == NULL || (owners == NULL && dst->width != 0u && dst->height != 0u))
        return CHARADE_ERR_NULL;
    return charade__compose(compositor,dst,owners,owner_cap);
}

charade_status charade_compositor_hit_painted(const charade_compositor *compositor,
                                         const charade_canvas *dst,
                                         const uint32_t *owners, size_t owner_cap,
                                         uint32_t x, uint32_t y, uint64_t *id,
                                         uint32_t *local_x, uint32_t *local_y)
{
    uint32_t k; size_t n; int64_t lx,ly;
    if (compositor==NULL || dst==NULL || id==NULL || local_x==NULL || local_y==NULL)
        return CHARADE_ERR_NULL;
    if (x>=dst->width || y>=dst->height) return CHARADE_ERR_BOUNDS;
    if (owners==NULL) return CHARADE_ERR_NULL;
    if ((size_t)dst->width > SIZE_MAX / sizeof(*owners) / dst->height) return CHARADE_ERR_CAPACITY;
    n=(size_t)dst->width*dst->height;
    if(n>owner_cap) return CHARADE_ERR_CAPACITY;
    k=owners[(size_t)y*dst->width+x];
    if(k==UINT32_MAX) return CHARADE_AGAIN;
    if(k>=compositor->count || compositor->layers[k].canvas==NULL) return CHARADE_ERR_STATE;
    lx=(int64_t)x-compositor->layers[k].x; ly=(int64_t)y-compositor->layers[k].y;
    if(lx<0 || ly<0 || lx>=compositor->layers[k].canvas->width || ly>=compositor->layers[k].canvas->height)
        return CHARADE_ERR_STATE;
    *id=compositor->layers[k].id; *local_x=(uint32_t)lx; *local_y=(uint32_t)ly;
    return CHARADE_OK;
}

charade_status charade_compositor_hit(const charade_compositor *compositor,
                                  int32_t x, int32_t y, uint64_t *id,
                                  uint32_t *local_x, uint32_t *local_y)
{
    size_t i;
    bool found = false;
    int32_t best_z = 0;
    if (compositor == NULL || id == NULL || local_x == NULL || local_y == NULL) {
        return CHARADE_ERR_NULL;
    }
    if (compositor->count > compositor->order_cap) return CHARADE_ERR_CAPACITY;
    for (i = 0u; i < compositor->count; ++i) {
        const charade_layer *layer = &compositor->layers[i];
        int64_t lx, ly;
        if (!layer->visible || layer->canvas == NULL || (found && layer->z < best_z)) continue;
        lx = (int64_t)x - layer->x;
        ly = (int64_t)y - layer->y;
        if (lx >= 0 && ly >= 0 && lx < layer->canvas->width && ly < layer->canvas->height) {
            const charade_cell *cell = layer->canvas->cells +
                (size_t)ly * layer->canvas->stride + (uint32_t)lx;
            if (cell->continuation) {
                if (lx == 0 || cell[-1].width != 2u || cell[-1].len == 0u) continue;
            } else if (cell->len == 0u || (cell->width == 2u && lx + 1 >= layer->canvas->width)) continue;
            *id = layer->id;
            *local_x = (uint32_t)lx;
            *local_y = (uint32_t)ly;
            best_z = layer->z;
            found = true;
        }
    }
    return found ? CHARADE_OK : CHARADE_AGAIN;
}

#endif
#endif
#endif
