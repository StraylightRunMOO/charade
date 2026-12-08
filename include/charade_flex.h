/*
 * charade_flex.h -- fixed-storage flexbox-style terminal layout
 * SPDX-License-Identifier: MIT
 * Include after charade.h. Define CHARADE_IMPLEMENTATION in the same single TU.
 */
#ifndef CHARADE_FLEX_H_INCLUDED
#define CHARADE_FLEX_H_INCLUDED

#include "charade.h"
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CHARADE_FLEX_NIL UINT32_MAX

typedef enum charade_flex_direction {
    CHARADE_FLEX_ROW = 0,
    CHARADE_FLEX_COLUMN
} charade_flex_direction;

typedef enum charade_flex_justify {
    CHARADE_FLEX_JUSTIFY_START = 0,
    CHARADE_FLEX_JUSTIFY_END,
    CHARADE_FLEX_JUSTIFY_CENTER,
    CHARADE_FLEX_JUSTIFY_SPACE_BETWEEN,
    CHARADE_FLEX_JUSTIFY_SPACE_AROUND,
    CHARADE_FLEX_JUSTIFY_SPACE_EVENLY
} charade_flex_justify;

typedef enum charade_flex_align {
    CHARADE_FLEX_ALIGN_AUTO = 0,
    CHARADE_FLEX_ALIGN_START,
    CHARADE_FLEX_ALIGN_CENTER,
    CHARADE_FLEX_ALIGN_END,
    CHARADE_FLEX_ALIGN_STRETCH
} charade_flex_align;

/** Intrinsic leaf measurement callback. Return a terminal-cell extent. */
typedef charade_status (*charade_flex_measure_fn)(void *ctx, uint32_t available_w,
                                              uint32_t available_h,
                                              charade_extent *extent);

/**
 * Flex node. Width/height zero are automatic; max_width/max_height zero are
 * unlimited. basis < 0 is automatic. Margins and padding are top/right/bottom/left.
 * Nodes, links, callback context, and computed rectangles remain caller-owned.
 */
typedef struct charade_flex_node {
    charade_rect rect;
    uint32_t parent, first_child, next_sibling;
    uint32_t width, height, min_width, min_height, max_width, max_height;
    uint16_t margin[4], padding[4];
    uint16_t gap;
    int64_t basis;
    int32_t left, top;
    double grow, shrink;
    charade_flex_measure_fn measure;
    void *measure_ctx;
    uint8_t direction, justify, align_items, align_self;
    bool absolute;
} charade_flex_node;

/** Per-child scratch used by the flex solver. */
typedef struct charade_flex_item {
    uint32_t node;
    uint32_t base, main, cross;
    uint32_t main_before, main_after, cross_before, cross_after;
    double grow, shrink, exact_main;
    bool frozen, auto_cross;
} charade_flex_item;

/** Scratch arrays: item_cap bounds direct children; stack_cap bounds all nodes. */
typedef struct charade_flex_work {
    charade_flex_item *items;
    size_t item_cap;
    uint32_t *stack;
    size_t stack_cap;
} charade_flex_work;

/** Initialize an empty row node with flex-shrink 1 and automatic dimensions. */
charade_status charade_flex_node_init(charade_flex_node *node);
/** Append a child to a tree, rejecting cycles and multiple parents. */
charade_status charade_flex_add_child(charade_flex_node *nodes, size_t count,
                                  uint32_t parent, uint32_t child);
/** Measure a borrowed charade_str with charade_text_measure and available limits. */
charade_status charade_flex_measure_text(void *ctx, uint32_t available_w,
                                     uint32_t available_h, charade_extent *extent);
/** Lay out root and all descendants. Scratch arrays must be disjoint from nodes. */
charade_status charade_flex_layout(charade_flex_node *restrict nodes, size_t count,
                               uint32_t root, charade_rect rect,
                               charade_flex_work *restrict work);

#ifdef __cplusplus
}
#endif

#ifdef CHARADE_IMPLEMENTATION
#ifndef CHARADE_FLEX_IMPLEMENTED
#define CHARADE_FLEX_IMPLEMENTED

#include <string.h>

charade_status charade_flex_node_init(charade_flex_node *node)
{
    if (node == NULL) return CHARADE_ERR_NULL;
    memset(node,0,sizeof(*node));
    node->parent = CHARADE_FLEX_NIL;
    node->first_child = CHARADE_FLEX_NIL;
    node->next_sibling = CHARADE_FLEX_NIL;
    node->basis = -1;
    node->shrink = 1.0;
    node->align_items = CHARADE_FLEX_ALIGN_STRETCH;
    return CHARADE_OK;
}

charade_status charade_flex_add_child(charade_flex_node *nodes, size_t count,
                                  uint32_t parent, uint32_t child)
{
    uint32_t ancestor, at;
    if (nodes == NULL) return CHARADE_ERR_NULL;
    if ((size_t)parent >= count || (size_t)child >= count) return CHARADE_ERR_BOUNDS;
    if (parent == child || nodes[child].parent != CHARADE_FLEX_NIL ||
        nodes[child].next_sibling != CHARADE_FLEX_NIL) return CHARADE_ERR_INVALID_ARGUMENT;
    ancestor = parent;
    while (ancestor != CHARADE_FLEX_NIL) {
        if (ancestor == child) return CHARADE_ERR_INVALID_ARGUMENT;
        if ((size_t)ancestor >= count) return CHARADE_ERR_STATE;
        ancestor = nodes[ancestor].parent;
    }
    nodes[child].parent = parent;
    if (nodes[parent].first_child == CHARADE_FLEX_NIL) {
        nodes[parent].first_child = child;
        return CHARADE_OK;
    }
    at = nodes[parent].first_child;
    for (;;) {
        if ((size_t)at >= count) return CHARADE_ERR_STATE;
        if (nodes[at].next_sibling == CHARADE_FLEX_NIL) break;
        at = nodes[at].next_sibling;
    }
    nodes[at].next_sibling = child;
    return CHARADE_OK;
}

charade_status charade_flex_measure_text(void *ctx, uint32_t available_w,
                                     uint32_t available_h, charade_extent *extent)
{
    const charade_str *text = (const charade_str *)ctx;
    if (text == NULL || extent == NULL || (text->data == NULL && text->len != 0u)) {
        return CHARADE_ERR_NULL;
    }
    *extent = charade_text_measure(text->data,text->len);
    if (extent->width > available_w) extent->width = available_w;
    if (extent->height > available_h) extent->height = available_h;
    return CHARADE_OK;
}

static uint32_t charade__flex_clamp(const charade_flex_node *node, uint32_t value,
                                  bool main, bool row)
{
    bool width = row == main;
    uint32_t min = width ? node->min_width : node->min_height;
    uint32_t max = width ? node->max_width : node->max_height;
    if (value < min) value = min;
    if (max != 0u && value > max) value = max;
    return value;
}

static charade_status charade__flex_measure(const charade_flex_node *node,
                                        uint32_t available_w, uint32_t available_h,
                                        bool row, charade_flex_item *item)
{
    charade_extent extent = {0u,0u};
    int64_t basis = node->basis;
    uint32_t explicit_main = row ? node->width : node->height;
    uint32_t explicit_cross = row ? node->height : node->width;
    if (node->measure != NULL && ((basis < 0 && explicit_main == 0u) || explicit_cross == 0u)) {
        charade_status status = node->measure(node->measure_ctx,row ? available_w : available_h,
                                           row ? available_h : available_w,&extent);
        if (status != CHARADE_OK) return status;
    }
    if (basis >= 0) {
        if ((uint64_t)basis > UINT32_MAX) return CHARADE_ERR_CAPACITY;
        item->base = (uint32_t)basis;
    } else if (explicit_main != 0u) {
        item->base = explicit_main;
    } else if (node->measure != NULL) {
        item->base = row ? extent.width : extent.height;
    } else {
        item->base = 0u;
    }
    item->base = charade__flex_clamp(node,item->base,true,row);
    item->auto_cross = explicit_cross == 0u;
    if (explicit_cross != 0u) item->cross = explicit_cross;
    else if (node->measure != NULL || extent.width != 0u || extent.height != 0u) {
        item->cross = row ? extent.height : extent.width;
    } else item->cross = 0u;
    item->cross = charade__flex_clamp(node,item->cross,false,row);
    return CHARADE_OK;
}

static uint32_t charade__flex_position(double value)
{
    if (value <= 0.0) return 0u;
    if (value >= (double)UINT32_MAX) return UINT32_MAX;
    return (uint32_t)(value + 1e-9);
}

static uint32_t charade__flex_u64(uint64_t value)
{
    return value > UINT32_MAX ? UINT32_MAX : (uint32_t)value;
}

static charade_status charade__flex_children(charade_flex_node *restrict nodes,
                                         size_t count, uint32_t parent,
                                         charade_flex_work *restrict work)
{
    charade_flex_node *container = &nodes[parent];
    bool row = container->direction == CHARADE_FLEX_ROW;
    uint32_t padding_main = row ? (uint32_t)container->padding[1] + container->padding[3]
                                : (uint32_t)container->padding[0] + container->padding[2];
    uint32_t padding_cross = row ? (uint32_t)container->padding[0] + container->padding[2]
                                 : (uint32_t)container->padding[1] + container->padding[3];
    uint32_t outer_main = row ? container->rect.w : container->rect.h;
    uint32_t outer_cross = row ? container->rect.h : container->rect.w;
    uint32_t content_main = outer_main > padding_main ? outer_main - padding_main : 0u;
    uint32_t content_cross = outer_cross > padding_cross ? outer_cross - padding_cross : 0u;
    uint64_t content_x64 = (uint64_t)container->rect.x + container->padding[3];
    uint64_t content_y64 = (uint64_t)container->rect.y + container->padding[0];
    uint32_t content_x, content_y;
    uint32_t child;
    size_t n = 0u, i;
    uint64_t gaps = 0u;
    if (content_x64 > UINT32_MAX || content_y64 > UINT32_MAX) return CHARADE_ERR_CAPACITY;
    content_x = (uint32_t)content_x64;
    content_y = (uint32_t)content_y64;
    child = container->first_child;
    while (child != CHARADE_FLEX_NIL) {
        charade_flex_node *node;
        charade_flex_item *item;
        charade_status status;
        if ((size_t)child >= count) return CHARADE_ERR_STATE;
        node = &nodes[child];
        if (node->absolute) {
            charade_extent extent = {node->width,node->height};
            if (node->measure != NULL) {
                uint32_t available_w = row ? content_main : content_cross;
                uint32_t available_h = row ? content_cross : content_main;
                status = node->measure(node->measure_ctx,available_w,available_h,&extent);
                if (status != CHARADE_OK) return status;
            }
            node->rect.w = charade__flex_clamp(node,node->width != 0u ? node->width : extent.width,true,true);
            node->rect.h = charade__flex_clamp(node,node->height != 0u ? node->height : extent.height,true,false);
            {
                int64_t absolute_x = (int64_t)content_x + node->left;
                int64_t absolute_y = (int64_t)content_y + node->top;
                node->rect.x = absolute_x <= 0 ? 0u : absolute_x >= UINT32_MAX ? UINT32_MAX : (uint32_t)absolute_x;
                node->rect.y = absolute_y <= 0 ? 0u : absolute_y >= UINT32_MAX ? UINT32_MAX : (uint32_t)absolute_y;
            }
            child = node->next_sibling;
            continue;
        }
        if (n == work->item_cap) return CHARADE_ERR_CAPACITY;
        item = &work->items[n];
        memset(item,0,sizeof(*item));
        item->node = child;
        item->grow = node->grow;
        item->shrink = node->shrink;
        if (!isfinite(node->grow) || !isfinite(node->shrink) || node->grow < 0.0 ||
            node->shrink < 0.0) return CHARADE_ERR_INVALID_ARGUMENT;
        item->main_before = row ? node->margin[3] : node->margin[0];
        item->main_after = row ? node->margin[1] : node->margin[2];
        item->cross_before = row ? node->margin[0] : node->margin[3];
        item->cross_after = row ? node->margin[2] : node->margin[1];
        status = charade__flex_measure(node,content_main,content_cross,row,item);
        if (status != CHARADE_OK) return status;
        item->main = item->base;
        item->exact_main = item->base;
        ++n;
        child = node->next_sibling;
    }
    if (n == 0u) return CHARADE_OK;
    gaps = (uint64_t)container->gap * (n - 1u);
    for (;;) {
        double free_space = (double)content_main - (double)gaps;
        double factors = 0.0;
        size_t clamped = 0u;
        bool growing;
        for (i = 0u; i < n; ++i) {
            charade_flex_item *item = &work->items[i];
            free_space -= (double)(item->main_before + item->main_after);
            free_space -= item->frozen ? (double)item->main : (double)item->base;
        }
        growing = free_space > 0.0;
        for (i = 0u; i < n; ++i) {
            charade_flex_item *item = &work->items[i];
            if (!item->frozen) factors += growing ? item->grow : item->shrink * item->base;
        }
        if (!isfinite(factors)) return CHARADE_ERR_INVALID_ARGUMENT;
        if (factors <= 0.0 || free_space == 0.0) {
            for (i = 0u; i < n; ++i) {
                if (!work->items[i].frozen) work->items[i].exact_main = work->items[i].main = work->items[i].base;
            }
            break;
        }
        for (i = 0u; i < n; ++i) {
            charade_flex_item *item = &work->items[i];
            double share, candidate;
            uint32_t raw, bounded;
            if (item->frozen) continue;
            share = growing ? item->grow : item->shrink * item->base;
            if (share <= 0.0) {
                item->exact_main = item->main = item->base;
                item->frozen = true;
                continue;
            }
            candidate = (double)item->base + free_space * (share / factors);
            if (candidate < 0.0) {
                item->frozen = true; ++clamped; candidate = 0.0;
            }
            if (candidate >= (double)UINT32_MAX) candidate = (double)UINT32_MAX;
            raw = (uint32_t)candidate;
            bounded = charade__flex_clamp(&nodes[item->node],raw,true,row);
            if (bounded != raw || (bounded != UINT32_MAX &&
                charade__flex_clamp(&nodes[item->node],bounded + 1u,true,row) == bounded &&
                candidate > (double)bounded)) {
                item->frozen = true;
                ++clamped;
            }
            item->main = bounded;
            item->exact_main = item->frozen ? (double)bounded : candidate;
        }
        if (clamped == 0u) break;
    }
    {
        double fraction = 0.0;
        for (i = 0u; i < n; ++i) {
            charade_flex_item *item = &work->items[i];
            double exact = item->exact_main;
            uint32_t base = (uint32_t)exact;
            fraction += exact - (double)base;
            if (fraction >= 1.0 - 1e-9 && base < UINT32_MAX) {
                ++base; fraction -= 1.0;
            }
            item->main = charade__flex_clamp(&nodes[item->node],base,true,row);
        }
    }
    {
        double used = (double)gaps;
        double cursor = row ? content_x : content_y;
        double leftover, extra_gap = 0.0, start = 0.0;
        for (i = 0u; i < n; ++i) {
            charade_flex_item *item = &work->items[i];
            used += (double)item->main + item->main_before + item->main_after;
        }
        leftover = (double)content_main - used;
        if (leftover < 0.0) leftover = 0.0;
        switch (container->justify) {
        case CHARADE_FLEX_JUSTIFY_END: start = leftover; break;
        case CHARADE_FLEX_JUSTIFY_CENTER: start = leftover * 0.5; break;
        case CHARADE_FLEX_JUSTIFY_SPACE_BETWEEN:
            if (n > 1u) extra_gap = leftover / (double)(n - 1u);
            break;
        case CHARADE_FLEX_JUSTIFY_SPACE_AROUND:
            extra_gap = leftover / (double)n;
            start = extra_gap * 0.5;
            break;
        case CHARADE_FLEX_JUSTIFY_SPACE_EVENLY:
            extra_gap = leftover / (double)(n + 1u);
            start = extra_gap;
            break;
        default: break;
        }
        cursor += start;
        for (i = 0u; i < n; ++i) {
            charade_flex_item *item = &work->items[i];
            charade_flex_node *node = &nodes[item->node];
            uint8_t align = node->align_self == CHARADE_FLEX_ALIGN_AUTO ? container->align_items
                                                                     : node->align_self;
            uint32_t cross_available = content_cross > item->cross_before + item->cross_after
                ? content_cross - item->cross_before - item->cross_after : 0u;
            uint64_t cross_pos = row ? content_y : content_x;
            uint32_t main_pos;
            if (align == CHARADE_FLEX_ALIGN_STRETCH && item->auto_cross) {
                item->cross = charade__flex_clamp(node,cross_available,false,row);
            }
            if (item->cross > cross_available) item->cross = cross_available;
            if (align == CHARADE_FLEX_ALIGN_CENTER) cross_pos += item->cross_before + (cross_available - item->cross) / 2u;
            else if (align == CHARADE_FLEX_ALIGN_END) cross_pos += item->cross_before + cross_available - item->cross;
            else cross_pos += item->cross_before;
            cursor += item->main_before;
            main_pos = charade__flex_position(cursor);
            if (row) {
                node->rect.x = main_pos;
                node->rect.y = charade__flex_u64(cross_pos);
                node->rect.w = item->main;
                node->rect.h = item->cross;
            } else {
                node->rect.x = charade__flex_u64(cross_pos);
                node->rect.y = main_pos;
                node->rect.w = item->cross;
                node->rect.h = item->main;
            }
            cursor += (double)item->main + item->main_after + container->gap + extra_gap;
        }
    }
    return CHARADE_OK;
}

static charade_status charade__flex_validate(const charade_flex_node *nodes, size_t count)
{
    size_t i;
    for (i = 0u; i < count; ++i) {
        const charade_flex_node *node = &nodes[i];
        uint32_t ancestor = (uint32_t)i;
        size_t steps = 0u;
        if (node->direction > CHARADE_FLEX_COLUMN ||
            node->justify > CHARADE_FLEX_JUSTIFY_SPACE_EVENLY ||
            node->align_items > CHARADE_FLEX_ALIGN_STRETCH ||
            node->align_self > CHARADE_FLEX_ALIGN_STRETCH ||
            (node->max_width != 0u && node->min_width > node->max_width) ||
            (node->max_height != 0u && node->min_height > node->max_height)) {
            return CHARADE_ERR_INVALID_ARGUMENT;
        }
        if ((node->first_child != CHARADE_FLEX_NIL && (size_t)node->first_child >= count) ||
            (node->next_sibling != CHARADE_FLEX_NIL && (size_t)node->next_sibling >= count) ||
            (node->parent != CHARADE_FLEX_NIL && (size_t)node->parent >= count)) {
            return CHARADE_ERR_STATE;
        }
        if (node->first_child != CHARADE_FLEX_NIL &&
            nodes[node->first_child].parent != (uint32_t)i) return CHARADE_ERR_STATE;
        if (node->next_sibling != CHARADE_FLEX_NIL &&
            (node->parent == CHARADE_FLEX_NIL ||
             nodes[node->next_sibling].parent != node->parent)) return CHARADE_ERR_STATE;
        while (ancestor != CHARADE_FLEX_NIL) {
            if (steps == count) return CHARADE_ERR_STATE;
            if ((size_t)ancestor >= count) return CHARADE_ERR_STATE;
            ancestor = nodes[ancestor].parent;
            ++steps;
        }
    }
    return CHARADE_OK;
}

charade_status charade_flex_layout(charade_flex_node *restrict nodes, size_t count,
                               uint32_t root, charade_rect rect,
                               charade_flex_work *restrict work)
{
    size_t depth = 0u;
    if (nodes == NULL || work == NULL || (work->items == NULL && work->item_cap != 0u) ||
        (work->stack == NULL && work->stack_cap != 0u)) return CHARADE_ERR_NULL;
    if (count == 0u || count > UINT32_MAX) return CHARADE_ERR_INVALID_ARGUMENT;
    if ((size_t)root >= count) return CHARADE_ERR_BOUNDS;
    if (work->stack_cap < count) return CHARADE_ERR_CAPACITY;
    {
        charade_status status = charade__flex_validate(nodes,count);
        if (status != CHARADE_OK) return status;
    }
    nodes[root].rect = rect;
    work->stack[depth++] = root;
    while (depth != 0u) {
        uint32_t parent = work->stack[--depth], child;
        charade_status status;
        if ((size_t)parent >= count) return CHARADE_ERR_STATE;
        if (nodes[parent].direction > CHARADE_FLEX_COLUMN ||
            nodes[parent].justify > CHARADE_FLEX_JUSTIFY_SPACE_EVENLY ||
            nodes[parent].align_items > CHARADE_FLEX_ALIGN_STRETCH ||
            nodes[parent].align_self > CHARADE_FLEX_ALIGN_STRETCH) return CHARADE_ERR_INVALID_ARGUMENT;
        status = charade__flex_children(nodes,count,parent,work);
        if (status != CHARADE_OK) return status;
        child = nodes[parent].first_child;
        while (child != CHARADE_FLEX_NIL) {
            if ((size_t)child >= count || depth == work->stack_cap) return CHARADE_ERR_STATE;
            work->stack[depth++] = child;
            child = nodes[child].next_sibling;
        }
    }
    return CHARADE_OK;
}

#endif
#endif
#endif
