/*
 * charade_mouse.h -- stateful mouse gestures, dragging, and region tracking
 * SPDX-License-Identifier: MIT
 * Include after charade.h. Define CHARADE_IMPLEMENTATION in the same single TU.
 */
#ifndef CHARADE_MOUSE_H_INCLUDED
#define CHARADE_MOUSE_H_INCLUDED

#include "charade.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Derived mouse gestures produced by charade_mouse_tracker_track. */
typedef enum charade_mouse_event_kind {
    CHARADE_MOUSE_EVENT_MOVE = 0,
    CHARADE_MOUSE_EVENT_PRESS,
    CHARADE_MOUSE_EVENT_RELEASE,
    CHARADE_MOUSE_EVENT_CLICK,
    CHARADE_MOUSE_EVENT_DOUBLE_CLICK,
    CHARADE_MOUSE_EVENT_DRAG_START,
    CHARADE_MOUSE_EVENT_DRAG,
    CHARADE_MOUSE_EVENT_DRAG_END,
    CHARADE_MOUSE_EVENT_WHEEL,
    CHARADE_MOUSE_EVENT_ENTER,
    CHARADE_MOUSE_EVENT_LEAVE
} charade_mouse_event_kind;

/** A hit-testable rectangular target. Later equal targets win. */
typedef struct charade_mouse_region {
    charade_rect rect;
    uint64_t id;
    bool enabled;
} charade_mouse_region;

/** Owned-by-value derived mouse event. Region id is zero when untargeted. */
typedef struct charade_mouse_event {
    uint8_t kind;
    int32_t x, y;
    int32_t dx, dy;
    uint8_t button, mods;
    uint8_t clicks;
    uint64_t region;
} charade_mouse_event;

/** Mouse state. Initialize before first use; storage is entirely inline. */
typedef struct charade_mouse_tracker {
    _Alignas(64) unsigned char alignment_cookie;
    int32_t x, y;
    int32_t press_x[4], press_y[4];
    int32_t last_click_x[4], last_click_y[4];
    uint64_t last_click_ms[4];
    uint8_t clicks[4];
    uint8_t buttons;
    uint8_t dragging;
    uint8_t dragged;
    uint64_t hovered;
    bool hovering;
    bool positioned;
    uint32_t double_click_ms;
    uint32_t drag_threshold;
} charade_mouse_tracker;

/** Initialize tracking with a 300 ms double-click and two-cell drag threshold. */
charade_status charade_mouse_tracker_init(charade_mouse_tracker *tracker);
/** Reset position, buttons, gestures, click history, and hover state. */
charade_status charade_mouse_tracker_reset(charade_mouse_tracker *tracker);
/** Return the last enabled region containing x,y, or CHARADE_AGAIN. */
charade_status charade_mouse_hit_regions(const charade_mouse_region *regions,
                                     size_t count, int32_t x, int32_t y,
                                     uint64_t *id);
/** Consume one mouse message. Capacity/errors leave tracker state unchanged. */
charade_status charade_mouse_tracker_track(charade_mouse_tracker *tracker,
                                       const charade_msg *msg, uint64_t now_ms,
                                       const charade_mouse_region *regions,
                                       size_t region_count,
                                       charade_mouse_event *events, size_t cap,
                                       size_t *written);

#ifdef __cplusplus
}
#endif

#ifdef CHARADE_IMPLEMENTATION
#ifndef CHARADE_MOUSE_IMPLEMENTED
#define CHARADE_MOUSE_IMPLEMENTED

#include <string.h>

charade_status charade_mouse_tracker_init(charade_mouse_tracker *tracker)
{
    if (tracker == NULL) return CHARADE_ERR_NULL;
    memset(tracker,0,sizeof(*tracker));
    tracker->double_click_ms = 300u;
    tracker->drag_threshold = 2u;
    return CHARADE_OK;
}

charade_status charade_mouse_tracker_reset(charade_mouse_tracker *tracker)
{
    uint32_t double_click_ms, drag_threshold;
    if (tracker == NULL) return CHARADE_ERR_NULL;
    double_click_ms = tracker->double_click_ms;
    drag_threshold = tracker->drag_threshold;
    memset(tracker,0,sizeof(*tracker));
    tracker->double_click_ms = double_click_ms;
    tracker->drag_threshold = drag_threshold;
    return CHARADE_OK;
}

charade_status charade_mouse_hit_regions(const charade_mouse_region *regions,
                                     size_t count, int32_t x, int32_t y,
                                     uint64_t *id)
{
    size_t i;
    if (id == NULL || (regions == NULL && count != 0u)) return CHARADE_ERR_NULL;
    for (i = count; i != 0u; --i) {
        const charade_mouse_region *r = &regions[i - 1u];
        int64_t lx = (int64_t)x - r->rect.x;
        int64_t ly = (int64_t)y - r->rect.y;
        if (r->enabled && lx >= 0 && ly >= 0 && lx < r->rect.w && ly < r->rect.h) {
            *id = r->id;
            return CHARADE_OK;
        }
    }
    return CHARADE_AGAIN;
}

static charade_status charade__mouse_emit(charade_mouse_event *events, size_t cap,
                                      size_t *written, charade_mouse_event event)
{
    if (*written >= cap) return CHARADE_ERR_CAPACITY;
    events[*written] = event;
    ++*written;
    return CHARADE_OK;
}

static charade_mouse_event charade__mouse_event(const charade_mouse_tracker *tracker,
                                            const charade_msg *msg, uint8_t kind)
{
    charade_mouse_event event;
    memset(&event,0,sizeof(event));
    event.kind = kind;
    event.x = msg->as.mouse.x;
    event.y = msg->as.mouse.y;
    event.dx = tracker->positioned ? msg->as.mouse.x - tracker->x : 0;
    event.dy = tracker->positioned ? msg->as.mouse.y - tracker->y : 0;
    event.button = msg->as.mouse.button;
    event.mods = msg->as.mouse.mods;
    event.region = tracker->hovering ? tracker->hovered : 0u;
    return event;
}

static charade_status charade__mouse_hover(charade_mouse_tracker *tracker,
                                       const charade_msg *msg,
                                       const charade_mouse_region *regions,
                                       size_t region_count,
                                       charade_mouse_event *events, size_t cap,
                                       size_t *written)
{
    uint64_t id = 0u;
    charade_status hit = charade_mouse_hit_regions(regions,region_count,
                                               msg->as.mouse.x,msg->as.mouse.y,&id);
    bool hovering = hit == CHARADE_OK;
    if (hit != CHARADE_OK && hit != CHARADE_AGAIN) return hit;
    if (tracker->hovering && (!hovering || tracker->hovered != id)) {
        charade_mouse_event event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_LEAVE);
        event.region = tracker->hovered;
        charade_status status = charade__mouse_emit(events,cap,written,event);
        if (status != CHARADE_OK) return status;
    }
    if (hovering && (!tracker->hovering || tracker->hovered != id)) {
        tracker->hovered = id;
        charade_mouse_event event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_ENTER);
        charade_status status;
        event.region = id;
        status = charade__mouse_emit(events,cap,written,event);
        if (status != CHARADE_OK) return status;
    }
    tracker->hovering = hovering;
    if (hovering) tracker->hovered = id;
    return CHARADE_OK;
}

static charade_status charade__mouse_tracker_track(charade_mouse_tracker *tracker,
                                               const charade_msg *msg, uint64_t now_ms,
                                               const charade_mouse_region *regions,
                                               size_t region_count,
                                               charade_mouse_event *events, size_t cap,
                                               size_t *written)
{
    uint8_t button, kind;
    uint8_t mask;
    charade_status status;
    if (tracker == NULL || msg == NULL || written == NULL ||
        (events == NULL && cap != 0u)) return CHARADE_ERR_NULL;
    *written = 0u;
    if (msg->type != CHARADE_MSG_MOUSE) return CHARADE_ERR_INVALID_ARGUMENT;
    button = msg->as.mouse.button;
    kind = msg->as.mouse.kind;
    if (button > 3u || kind > CHARADE_MOUSE_WHEEL) return CHARADE_ERR_INVALID_ARGUMENT;
    mask = (uint8_t)(1u << button);
    status = charade__mouse_hover(tracker,msg,regions,region_count,events,cap,written);
    if (status != CHARADE_OK) return status;
    if (kind == CHARADE_MOUSE_MOTION) {
        charade_mouse_event event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_MOVE);
        status = charade__mouse_emit(events,cap,written,event);
        if (status != CHARADE_OK) return status;
        if ((tracker->buttons & mask) != 0u) {
            int64_t dx = (int64_t)msg->as.mouse.x - tracker->press_x[button];
            int64_t dy = (int64_t)msg->as.mouse.y - tracker->press_y[button];
            uint64_t distance = (uint64_t)(dx < 0 ? -dx : dx) + (uint64_t)(dy < 0 ? -dy : dy);
            if ((tracker->dragging & mask) == 0u && distance >= tracker->drag_threshold) {
                tracker->dragging |= mask;
                tracker->dragged |= mask;
                event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_DRAG_START);
                status = charade__mouse_emit(events,cap,written,event);
                if (status != CHARADE_OK) return status;
            }
            if ((tracker->dragging & mask) != 0u) {
                event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_DRAG);
                status = charade__mouse_emit(events,cap,written,event);
                if (status != CHARADE_OK) return status;
            }
        }
    } else if (kind == CHARADE_MOUSE_PRESS) {
        charade_mouse_event event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_PRESS);
        tracker->buttons |= mask;
        tracker->press_x[button] = msg->as.mouse.x;
        tracker->press_y[button] = msg->as.mouse.y;
        tracker->dragged &= (uint8_t)~mask;
        status = charade__mouse_emit(events,cap,written,event);
        if (status != CHARADE_OK) return status;
    } else if (kind == CHARADE_MOUSE_RELEASE) {
        charade_mouse_event event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_RELEASE);
        status = charade__mouse_emit(events,cap,written,event);
        if (status != CHARADE_OK) return status;
        if ((tracker->buttons & mask) != 0u) {
            if ((tracker->dragging & mask) != 0u) {
                event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_DRAG_END);
                status = charade__mouse_emit(events,cap,written,event);
            } else {
                bool double_click = tracker->clicks[button] == 1u &&
                    now_ms >= tracker->last_click_ms[button] &&
                    now_ms - tracker->last_click_ms[button] <= tracker->double_click_ms &&
                    msg->as.mouse.x == tracker->last_click_x[button] &&
                    msg->as.mouse.y == tracker->last_click_y[button];
                event = charade__mouse_event(tracker,msg,double_click ? CHARADE_MOUSE_EVENT_DOUBLE_CLICK
                                                                    : CHARADE_MOUSE_EVENT_CLICK);
                event.clicks = double_click ? 2u : 1u;
                tracker->clicks[button] = double_click ? 0u : 1u;
                tracker->last_click_ms[button] = now_ms;
                tracker->last_click_x[button] = msg->as.mouse.x;
                tracker->last_click_y[button] = msg->as.mouse.y;
                status = charade__mouse_emit(events,cap,written,event);
            }
            if (status != CHARADE_OK) return status;
        }
        tracker->buttons &= (uint8_t)~mask;
        tracker->dragging &= (uint8_t)~mask;
        tracker->dragged &= (uint8_t)~mask;
    } else {
        charade_mouse_event event = charade__mouse_event(tracker,msg,CHARADE_MOUSE_EVENT_WHEEL);
        status = charade__mouse_emit(events,cap,written,event);
        if (status != CHARADE_OK) return status;
    }
    tracker->x = msg->as.mouse.x;
    tracker->y = msg->as.mouse.y;
    tracker->positioned = true;
    return CHARADE_OK;
}

charade_status charade_mouse_tracker_track(charade_mouse_tracker *tracker,
                                       const charade_msg *msg, uint64_t now_ms,
                                       const charade_mouse_region *regions,
                                       size_t region_count,
                                       charade_mouse_event *events, size_t cap,
                                       size_t *written)
{
    charade_mouse_tracker next;
    charade_status status;
    size_t produced = 0u;
    if (tracker == NULL || msg == NULL || written == NULL ||
        (events == NULL && cap != 0u)) return CHARADE_ERR_NULL;
    next = *tracker;
    status = charade__mouse_tracker_track(&next,msg,now_ms,regions,region_count,
                                        events,cap,&produced);
    if (status != CHARADE_OK) {
        *written = 0u;
        return status;
    }
    *tracker = next;
    *written = produced;
    return CHARADE_OK;
}

#endif
#endif
#endif
