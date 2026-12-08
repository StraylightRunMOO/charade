/*
 * charade_components.h -- fixed-storage, Bubbles-style stock terminal components
 * SPDX-License-Identifier: MIT
 * Include after charade.h. Define CHARADE_IMPLEMENTATION in the same single TU.
 * No component owns application text, item arrays, or filesystem state.
 */
#ifndef CHARADE_COMPONENTS_H_INCLUDED
#define CHARADE_COMPONENTS_H_INCLUDED

#include "charade_paint.h"

/* Prefer *_paint with a compact-first paint view. Legacy *_view wrappers
 * select the inline reference backend. Component state is caller-owned.
 * Paint may partially modify a canvas before reporting capacity/error. */

#ifdef __cplusplus
extern "C" {
#endif

/** Value-type key binding with inline key sets and borrowed help strings. */
typedef struct charade_key_binding {
    uint8_t codes[4];
    uint32_t runes[8];
    uint8_t code_count, rune_count, mods;
    bool enabled;
    charade_str help_key, help_description;
} charade_key_binding;

/** Test a key message against a binding; modifiers must match exactly. */
bool charade_key_binding_matches(const charade_key_binding *binding,
                               const charade_msg *msg);
/** Convenience predicate for one key code or Unicode scalar. */
bool charade_key_is(const charade_msg *msg, charade_key_code code,
                  uint32_t rune, uint8_t mods);

/** Virtual/real-cursor blink state shared by editable components. */
typedef struct charade_cursor {
    uint32_t interval_ms, elapsed_ms;
    bool focused, visible;
    charade_style style;
    charade_cursor_shape shape;
} charade_cursor;
charade_status charade_cursor_init(charade_cursor *cursor);
charade_status charade_cursor_step(charade_cursor *cursor, uint32_t dt_ms);
charade_status charade_cursor_focus(charade_cursor *cursor, bool focused);
charade_status charade_cursor_view(const charade_cursor *cursor, charade_canvas *canvas,
                               uint32_t x, uint32_t y,
                               const char *grapheme, size_t len);
charade_status charade_cursor_paint(const charade_cursor *cursor, charade_paint *canvas,
                               uint32_t x, uint32_t y,
                               const char *grapheme, size_t len);

/** Configurable frame spinner. */
typedef struct charade_spinner {
    const charade_str *frames;
    size_t frame_count, index;
    uint32_t interval_ms, elapsed_ms;
    charade_style style;
} charade_spinner;
charade_status charade_spinner_init(charade_spinner *spinner,
                                const charade_str *frames, size_t count,
                                uint32_t interval_ms);
charade_status charade_spinner_default(charade_spinner *spinner);
charade_status charade_spinner_step(charade_spinner *spinner, uint32_t dt_ms);
charade_status charade_spinner_view(const charade_spinner *spinner,
                                charade_canvas *canvas, uint32_t x, uint32_t y);
charade_status charade_spinner_paint(const charade_spinner *spinner,
                                charade_paint *canvas, uint32_t x, uint32_t y);

/** Solid or RGB-gradient progress bar. */
typedef struct charade_progress {
    double percent;
    uint32_t width;
    charade_str full, empty;
    charade_style full_style, empty_style, percent_style;
    charade_color gradient_from, gradient_to;
    bool gradient, show_percent;
} charade_progress;
charade_status charade_progress_init(charade_progress *progress, uint32_t width);
charade_status charade_progress_set(charade_progress *progress, double percent);
charade_status charade_progress_view(const charade_progress *progress,
                                 charade_canvas *canvas, uint32_t x, uint32_t y);
charade_status charade_progress_paint(const charade_progress *progress,
                                 charade_paint *canvas, uint32_t x, uint32_t y);

/** Pagination model with dot and numeric renderers. */
typedef enum charade_paginator_style {
    CHARADE_PAGINATOR_DOTS = 0,
    CHARADE_PAGINATOR_NUMERIC
} charade_paginator_style;
typedef struct charade_paginator {
    size_t total_items, per_page, page;
    uint8_t style;
    charade_style active_style, inactive_style;
} charade_paginator;
charade_status charade_paginator_init(charade_paginator *paginator,
                                  size_t total_items, size_t per_page);
size_t charade_paginator_pages(const charade_paginator *paginator);
charade_status charade_paginator_set_page(charade_paginator *paginator, size_t page);
charade_status charade_paginator_update(charade_paginator *paginator,
                                    const charade_msg *msg);
charade_status charade_paginator_view(const charade_paginator *paginator,
                                  charade_canvas *canvas, uint32_t x, uint32_t y);
charade_status charade_paginator_paint(const charade_paginator *paginator,
                                  charade_paint *canvas, uint32_t x, uint32_t y);

/** Countdown state. Feed matching tick messages or call step directly. */
typedef struct charade_timer_component {
    uint64_t id;
    uint64_t remaining_ms, duration_ms, interval_ms, last_tick_ms;
    bool running, timed_out, have_tick;
} charade_timer_component;
charade_status charade_timer_component_init(charade_timer_component *timer,
                                        uint64_t id, uint64_t duration_ms,
                                        uint64_t interval_ms);
charade_status charade_timer_component_start(charade_timer_component *timer);
charade_status charade_timer_component_stop(charade_timer_component *timer);
charade_status charade_timer_component_reset(charade_timer_component *timer,
                                         uint64_t duration_ms);
charade_status charade_timer_component_step(charade_timer_component *timer,
                                        uint64_t dt_ms);
charade_status charade_timer_component_update(charade_timer_component *timer,
                                          const charade_msg *msg);
charade_status charade_timer_component_view(const charade_timer_component *timer,
                                        charade_canvas *canvas, uint32_t x, uint32_t y);
charade_status charade_timer_component_paint(const charade_timer_component *timer,
                                        charade_paint *canvas, uint32_t x, uint32_t y);

/** Count-up state with the same explicit tick/step contract as the timer. */
typedef struct charade_stopwatch {
    uint64_t id, elapsed_ms, last_tick_ms;
    bool running, have_tick;
} charade_stopwatch;
charade_status charade_stopwatch_init(charade_stopwatch *watch, uint64_t id);
charade_status charade_stopwatch_start(charade_stopwatch *watch);
charade_status charade_stopwatch_stop(charade_stopwatch *watch);
charade_status charade_stopwatch_reset(charade_stopwatch *watch);
charade_status charade_stopwatch_step(charade_stopwatch *watch, uint64_t dt_ms);
charade_status charade_stopwatch_update(charade_stopwatch *watch, const charade_msg *msg);
charade_status charade_stopwatch_view(const charade_stopwatch *watch,
                                  charade_canvas *canvas, uint32_t x, uint32_t y);
charade_status charade_stopwatch_paint(const charade_stopwatch *watch,
                                  charade_paint *canvas, uint32_t x, uint32_t y);

/** Horizontal tabs with keyboard and direct mouse selection. */
typedef struct charade_tabs {
    const charade_str *names;
    size_t count, active;
    charade_style active_style, inactive_style;
} charade_tabs;
charade_status charade_tabs_init(charade_tabs *tabs, const charade_str *names, size_t count);
charade_status charade_tabs_update(charade_tabs *tabs, const charade_msg *msg);
charade_status charade_tabs_view(const charade_tabs *tabs, charade_canvas *canvas,
                             uint32_t x, uint32_t y);
charade_status charade_tabs_paint(const charade_tabs *tabs, charade_paint *canvas,
                             uint32_t x, uint32_t y);

/** Horizontal or expanded multi-line generated help. */
typedef struct charade_help {
    const charade_key_binding *bindings;
    size_t count;
    uint32_t width;
    bool show_all;
    charade_style key_style, description_style, separator_style;
} charade_help;
charade_status charade_help_init(charade_help *help,
                             const charade_key_binding *bindings, size_t count);
charade_status charade_help_view(const charade_help *help, charade_canvas *canvas,
                             uint32_t x, uint32_t y);
charade_status charade_help_paint(const charade_help *help, charade_paint *canvas,
                             uint32_t x, uint32_t y);

/** Single-line Unicode input with grapheme editing, paste, and scrolling. */
typedef struct charade_textinput {
    char *buffer;
    size_t cap, len, cursor_byte, view_byte, char_limit;
    uint32_t width;
    charade_str prompt, placeholder;
    charade_style prompt_style, text_style, placeholder_style;
    charade_cursor cursor;
    char echo;
} charade_textinput;
charade_status charade_textinput_init(charade_textinput *input, char *buffer, size_t cap);
charade_status charade_textinput_set(charade_textinput *input, const char *text, size_t len);
charade_status charade_textinput_clear(charade_textinput *input);
charade_status charade_textinput_update(charade_textinput *input, const charade_msg *msg);
charade_status charade_textinput_view(charade_textinput *input, charade_canvas *canvas,
                                  uint32_t x, uint32_t y);
charade_status charade_textinput_paint(charade_textinput *input, charade_paint *canvas,
                                  uint32_t x, uint32_t y);
/** Return the visible virtual/real cursor position relative to the component. */
charade_status charade_textinput_cursor_position(const charade_textinput *input,
                                             uint32_t *x, uint32_t *y);

/** Multi-line Unicode editor with logical-line vertical scrolling. */
typedef struct charade_textarea {
    char *buffer;
    size_t cap, len, cursor_byte, char_limit, preferred_column;
    uint32_t width, height, line_offset, column_offset;
    bool have_preferred_column;
    charade_str placeholder;
    charade_style text_style, placeholder_style;
    charade_cursor cursor;
} charade_textarea;
charade_status charade_textarea_init(charade_textarea *area, char *buffer, size_t cap);
charade_status charade_textarea_set(charade_textarea *area, const char *text, size_t len);
charade_status charade_textarea_update(charade_textarea *area, const charade_msg *msg);
charade_status charade_textarea_view(charade_textarea *area, charade_canvas *canvas,
                                 uint32_t x, uint32_t y);
charade_status charade_textarea_paint(charade_textarea *area, charade_paint *canvas,
                                 uint32_t x, uint32_t y);
charade_status charade_textarea_cursor_position(const charade_textarea *area,
                                            uint32_t *x, uint32_t *y);

/** Borrowed list item. id is passed through for application selection. */
typedef struct charade_list_item {
    charade_str title, description;
    uint64_t id;
    bool enabled;
} charade_list_item;
/** List with fuzzy subsequence filtering and caller-owned visible indices. */
typedef struct charade_list {
    const charade_list_item *items;
    size_t count;
    size_t *visible, visible_cap, visible_count, selected, offset;
    uint32_t width, height;
    bool filtering;
    charade_str filter, status;
    charade_style title_style, description_style, selected_style, status_style;
} charade_list;
charade_status charade_list_init(charade_list *list, const charade_list_item *items,
                             size_t count, size_t *visible, size_t visible_cap);
charade_status charade_list_set_filter(charade_list *list, const char *query, size_t len);
charade_status charade_list_update(charade_list *list, const charade_msg *msg);
charade_status charade_list_selected(const charade_list *list,
                                 const charade_list_item **item);
charade_status charade_list_view(charade_list *list, charade_canvas *canvas,
                             uint32_t x, uint32_t y);
charade_status charade_list_paint(charade_list *list, charade_paint *canvas,
                             uint32_t x, uint32_t y);

typedef struct charade_table_column {
    charade_str title;
    uint32_t width;
} charade_table_column;
typedef struct charade_table_row {
    const charade_str *cells;
    size_t cell_count;
    uint64_t id;
} charade_table_row;
/** Navigable table with fixed columns and vertical scrolling. */
typedef struct charade_table {
    const charade_table_column *columns;
    size_t column_count;
    const charade_table_row *rows;
    size_t row_count, selected, offset;
    uint32_t height;
    charade_style header_style, row_style, selected_style;
} charade_table;
charade_status charade_table_init(charade_table *table,
                              const charade_table_column *columns, size_t column_count,
                              const charade_table_row *rows, size_t row_count);
charade_status charade_table_update(charade_table *table, const charade_msg *msg);
charade_status charade_table_view(charade_table *table, charade_canvas *canvas,
                              uint32_t x, uint32_t y);
charade_status charade_table_paint(charade_table *table, charade_paint *canvas,
                              uint32_t x, uint32_t y);

/** Horizontally and vertically scrolling borrowed-text viewport. */
typedef struct charade_viewport {
    const char *content;
    size_t len;
    uint32_t width, height, x_offset, y_offset;
    charade_style style;
    bool mouse_wheel;
} charade_viewport;
charade_status charade_viewport_init(charade_viewport *viewport,
                                 uint32_t width, uint32_t height);
charade_status charade_viewport_set_content(charade_viewport *viewport,
                                        const char *content, size_t len);
charade_status charade_viewport_update(charade_viewport *viewport, const charade_msg *msg);
charade_status charade_viewport_scroll(charade_viewport *viewport, int32_t dx, int32_t dy);
charade_status charade_viewport_goto(charade_viewport *viewport, bool bottom);
double charade_viewport_percent(const charade_viewport *viewport);
charade_status charade_viewport_view(const charade_viewport *viewport,
                                 charade_canvas *canvas, uint32_t x, uint32_t y);
charade_status charade_viewport_paint(const charade_viewport *viewport,
                                 charade_paint *canvas, uint32_t x, uint32_t y);

/** Filesystem-independent picker entry; directory I/O belongs to the host. */
typedef struct charade_file_entry {
    charade_str name;
    uint64_t id;
    bool directory, hidden;
} charade_file_entry;
/** Picker navigation/filtering; activation requests are handled by the host. */
typedef struct charade_filepicker {
    const charade_file_entry *entries;
    size_t count, selected, offset;
    uint32_t height;
    bool show_hidden, activation_requested;
    charade_style directory_style, file_style, selected_style;
} charade_filepicker;
charade_status charade_filepicker_init(charade_filepicker *picker,
                                   const charade_file_entry *entries, size_t count);
charade_status charade_filepicker_update(charade_filepicker *picker, const charade_msg *msg);
charade_status charade_filepicker_selected(const charade_filepicker *picker,
                                       const charade_file_entry **entry);
charade_status charade_filepicker_view(const charade_filepicker *picker,
                                   charade_canvas *canvas, uint32_t x, uint32_t y);
charade_status charade_filepicker_paint(const charade_filepicker *picker,
                                   charade_paint *canvas, uint32_t x, uint32_t y);

#ifdef __cplusplus
}
#endif

#ifdef CHARADE_IMPLEMENTATION
#ifndef CHARADE_COMPONENTS_IMPLEMENTED
#define CHARADE_COMPONENTS_IMPLEMENTED

#include <math.h>
#include <stdio.h>
#include <string.h>

static charade_status charade__component_put(charade_paint *canvas, uint32_t x, uint32_t y,
                                         const char *text, size_t len, charade_style style,
                                         uint32_t max_width)
{
    size_t offset = 0u;
    uint32_t column = 0u;
    while (offset < len && column < max_width) {
        charade_cluster cluster;
        charade_status status = charade_grapheme_next(text,len,offset,&cluster);
        if (status != CHARADE_OK) return status;
        if (cluster.width > 0 && column + (uint32_t)cluster.width > max_width) break;
        status = charade_paint_put(canvas,x+column,y,text+offset,cluster.len,style);
        if (status != CHARADE_OK) return status;
        column += (uint32_t)(cluster.width > 0 ? cluster.width : 0);
        offset += cluster.len;
    }
    return CHARADE_OK;
}

static charade_status charade__component_text(charade_paint *canvas, uint32_t x, uint32_t y,
                                          charade_str text, charade_style style,
                                          uint32_t max_width)
{
    return charade__component_put(canvas,x,y,text.data,text.len,style,max_width);
}

bool charade_key_is(const charade_msg *msg, charade_key_code code,
                  uint32_t rune, uint8_t mods)
{
    if (msg == NULL || msg->type != CHARADE_MSG_KEY || msg->as.key.mods != mods) return false;
    return code != CHARADE_KEY_RUNE ? msg->as.key.code == code
                                  : msg->as.key.code == CHARADE_KEY_RUNE && msg->as.key.rune == rune;
}

bool charade_key_binding_matches(const charade_key_binding *binding,
                               const charade_msg *msg)
{
    size_t i;
    if (binding == NULL || msg == NULL || !binding->enabled ||
        msg->type != CHARADE_MSG_KEY || binding->mods != msg->as.key.mods) return false;
    for (i = 0u; i < binding->code_count && i < 4u; ++i) {
        if (msg->as.key.code == binding->codes[i]) return true;
    }
    if (msg->as.key.code == CHARADE_KEY_RUNE) {
        for (i = 0u; i < binding->rune_count && i < 8u; ++i) {
            if (msg->as.key.rune == binding->runes[i]) return true;
        }
    }
    return false;
}

charade_status charade_cursor_init(charade_cursor *cursor)
{
    if (cursor == NULL) return CHARADE_ERR_NULL;
    memset(cursor,0,sizeof(*cursor));
    cursor->interval_ms = 530u;
    cursor->visible = true;
    cursor->focused = true;
    cursor->style = charade_style_attributes(charade_style_new(),CHARADE_ATTR_REVERSE,true);
    cursor->shape = CHARADE_CURSOR_BAR_BLINK;
    return CHARADE_OK;
}

charade_status charade_cursor_step(charade_cursor *cursor, uint32_t dt_ms)
{
    uint64_t total;
    if (cursor == NULL) return CHARADE_ERR_NULL;
    if (cursor->interval_ms == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    total = (uint64_t)cursor->elapsed_ms + dt_ms;
    if (total >= cursor->interval_ms) {
        uint64_t toggles = total / cursor->interval_ms;
        cursor->elapsed_ms = (uint32_t)(total % cursor->interval_ms);
        if ((toggles & 1u) != 0u) cursor->visible = !cursor->visible;
    } else cursor->elapsed_ms = (uint32_t)total;
    return CHARADE_OK;
}

charade_status charade_cursor_focus(charade_cursor *cursor, bool focused)
{
    if (cursor == NULL) return CHARADE_ERR_NULL;
    cursor->focused = focused;
    cursor->visible = true;
    cursor->elapsed_ms = 0u;
    return CHARADE_OK;
}

charade_status charade_cursor_paint(const charade_cursor *cursor, charade_paint *canvas,
                               uint32_t x, uint32_t y,
                               const char *grapheme, size_t len)
{
    if (cursor == NULL) return CHARADE_ERR_NULL;
    if (!cursor->focused || !cursor->visible) return CHARADE_OK;
    return charade_paint_put(canvas,x,y,grapheme,len,cursor->style);
}

charade_status charade_spinner_init(charade_spinner *spinner,
                                const charade_str *frames, size_t count,
                                uint32_t interval_ms)
{
    if (spinner == NULL || (frames == NULL && count != 0u)) return CHARADE_ERR_NULL;
    if (count == 0u || interval_ms == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(spinner,0,sizeof(*spinner));
    spinner->frames = frames;
    spinner->frame_count = count;
    spinner->interval_ms = interval_ms;
    spinner->style = charade_style_new();
    return CHARADE_OK;
}

charade_status charade_spinner_default(charade_spinner *spinner)
{
    static const charade_str frames[] = {
        {"⠋",3u},{"⠙",3u},{"⠹",3u},{"⠸",3u},{"⠼",3u},
        {"⣴",3u},{"⣦",3u},{"⣧",3u},{"⣇",3u},{"⣏",3u}
    };
    return charade_spinner_init(spinner,frames,sizeof(frames)/sizeof(frames[0]),80u);
}

charade_status charade_spinner_step(charade_spinner *spinner, uint32_t dt_ms)
{
    uint64_t total, advance;
    if (spinner == NULL) return CHARADE_ERR_NULL;
    if (spinner->frame_count == 0u || spinner->interval_ms == 0u) return CHARADE_ERR_STATE;
    total = (uint64_t)spinner->elapsed_ms + dt_ms;
    advance = total / spinner->interval_ms;
    spinner->elapsed_ms = (uint32_t)(total % spinner->interval_ms);
    spinner->index = (size_t)(((uint64_t)spinner->index + advance) % spinner->frame_count);
    return CHARADE_OK;
}

charade_status charade_spinner_paint(const charade_spinner *spinner,
                                charade_paint *canvas, uint32_t x, uint32_t y)
{
    charade_str frame;
    if (spinner == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    if (spinner->frame_count == 0u || spinner->index >= spinner->frame_count) return CHARADE_ERR_STATE;
    frame = spinner->frames[spinner->index];
    return charade_paint_put(canvas,x,y,frame.data,frame.len,spinner->style);
}

charade_status charade_progress_init(charade_progress *progress, uint32_t width)
{
    if (progress == NULL) return CHARADE_ERR_NULL;
    if (width == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(progress,0,sizeof(*progress));
    progress->width = width;
    progress->full = (charade_str){"█",3u};
    progress->empty = (charade_str){"░",3u};
    progress->full_style = charade_style_fg(charade_style_new(),charade_color_ansi(2u));
    progress->empty_style = charade_style_fg(charade_style_new(),charade_color_ansi(8u));
    progress->percent_style = charade_style_new();
    progress->gradient_from = charade_color_rgb(80u,120u,255u);
    progress->gradient_to = charade_color_rgb(120u,255u,160u);
    progress->show_percent = true;
    return CHARADE_OK;
}

charade_status charade_progress_set(charade_progress *progress, double percent)
{
    if (progress == NULL) return CHARADE_ERR_NULL;
    if (isnan(percent)) return CHARADE_ERR_INVALID_ARGUMENT;
    if (percent < 0.0) percent = 0.0;
    if (percent > 1.0) percent = 1.0;
    progress->percent = percent;
    return CHARADE_OK;
}

charade_status charade_progress_paint(const charade_progress *progress,
                                 charade_paint *canvas, uint32_t x, uint32_t y)
{
    uint32_t i, filled, reserve = 0u, bar_width;
    char percent[16];
    int percent_len = 0;
    if (progress == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    if (progress->width == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    if (progress->show_percent && progress->width >= 5u) {
        percent_len = snprintf(percent,sizeof(percent),"%3.0f%%",progress->percent * 100.0);
        if (percent_len < 0 || (size_t)percent_len >= sizeof(percent)) return CHARADE_ERR_CAPACITY;
        reserve = (uint32_t)percent_len + 1u;
    }
    bar_width = progress->width - reserve;
    filled = (uint32_t)(progress->percent * (double)bar_width + 0.5);
    if (filled > bar_width) filled = bar_width;
    for (i = 0u; i < bar_width; ++i) {
        charade_style style = i < filled ? progress->full_style : progress->empty_style;
        charade_str glyph = i < filled ? progress->full : progress->empty;
        if (progress->gradient && i < filled) {
            double t = bar_width > 1u ? (double)i / (double)(bar_width - 1u) : 0.0;
            uint8_t r = (uint8_t)((double)progress->gradient_from.r +
                ((double)progress->gradient_to.r - progress->gradient_from.r) * t + 0.5);
            uint8_t g = (uint8_t)((double)progress->gradient_from.g +
                ((double)progress->gradient_to.g - progress->gradient_from.g) * t + 0.5);
            uint8_t b = (uint8_t)((double)progress->gradient_from.b +
                ((double)progress->gradient_to.b - progress->gradient_from.b) * t + 0.5);
            style = charade_style_fg(style,charade_color_rgb(r,g,b));
        }
        {
            charade_status status = charade_paint_put(canvas,x+i,y,glyph.data,glyph.len,style);
            if (status != CHARADE_OK) return status;
        }
    }
    if (reserve != 0u) {
        return charade__component_put(canvas,x+bar_width+1u,y,percent,(size_t)percent_len,
                                    progress->percent_style,(uint32_t)percent_len);
    }
    return CHARADE_OK;
}

charade_status charade_paginator_init(charade_paginator *paginator,
                                  size_t total_items, size_t per_page)
{
    if (paginator == NULL) return CHARADE_ERR_NULL;
    if (per_page == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(paginator,0,sizeof(*paginator));
    paginator->total_items = total_items;
    paginator->per_page = per_page;
    paginator->active_style = charade_style_new();
    paginator->inactive_style = charade_style_fg(charade_style_new(),charade_color_ansi(8u));
    return CHARADE_OK;
}

size_t charade_paginator_pages(const charade_paginator *paginator)
{
    if (paginator == NULL || paginator->per_page == 0u) return 0u;
    return paginator->total_items == 0u ? 1u
        : 1u + (paginator->total_items - 1u) / paginator->per_page;
}

charade_status charade_paginator_set_page(charade_paginator *paginator, size_t page)
{
    size_t pages;
    if (paginator == NULL) return CHARADE_ERR_NULL;
    pages = charade_paginator_pages(paginator);
    if (pages == 0u) return CHARADE_ERR_STATE;
    paginator->page = page >= pages ? pages - 1u : page;
    return CHARADE_OK;
}

charade_status charade_paginator_update(charade_paginator *paginator,
                                    const charade_msg *msg)
{
    size_t page;
    if (paginator == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (msg->type != CHARADE_MSG_KEY) return CHARADE_OK;
    page = paginator->page;
    if (charade_key_is(msg,CHARADE_KEY_LEFT,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'h',0u) ||
        charade_key_is(msg,CHARADE_KEY_PGUP,0u,0u)) page = page == 0u ? 0u : page - 1u;
    if (charade_key_is(msg,CHARADE_KEY_RIGHT,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'l',0u) ||
        charade_key_is(msg,CHARADE_KEY_PGDN,0u,0u)) ++page;
    return charade_paginator_set_page(paginator,page);
}

charade_status charade_paginator_paint(const charade_paginator *paginator,
                                  charade_paint *canvas, uint32_t x, uint32_t y)
{
    size_t i, pages;
    if (paginator == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    pages = charade_paginator_pages(paginator);
    if (paginator->style == CHARADE_PAGINATOR_NUMERIC) {
        char text[64];
        int len = snprintf(text,sizeof(text),"%lu/%lu",(unsigned long)(paginator->page + 1u),
                           (unsigned long)pages);
        if (len < 0 || (size_t)len >= sizeof(text)) return CHARADE_ERR_CAPACITY;
        return charade_paint_text(canvas,x,y,text,(size_t)len,paginator->active_style,NULL);
    }
    if (paginator->style != CHARADE_PAGINATOR_DOTS) return CHARADE_ERR_INVALID_ARGUMENT;
    for (i = 0u; i < pages; ++i) {
        charade_status status = charade_paint_put(canvas,x+(uint32_t)(2u*i),y,"•",3u,
            i == paginator->page ? paginator->active_style : paginator->inactive_style);
        if (status != CHARADE_OK) return status;
    }
    return CHARADE_OK;
}

static charade_status charade__component_clock_view(uint64_t elapsed_ms,
                                                charade_paint *canvas,
                                                uint32_t x, uint32_t y,
                                                charade_style style)
{
    uint64_t seconds = elapsed_ms / 1000u;
    char text[64];
    int len = snprintf(text,sizeof(text),"%02lu:%02lu:%02lu.%03lu",
        (unsigned long)(seconds / 3600u),(unsigned long)((seconds / 60u) % 60u),
        (unsigned long)(seconds % 60u),(unsigned long)(elapsed_ms % 1000u));
    if (len < 0 || (size_t)len >= sizeof(text)) return CHARADE_ERR_CAPACITY;
    return charade_paint_text(canvas,x,y,text,(size_t)len,style,NULL);
}

charade_status charade_timer_component_init(charade_timer_component *timer,
                                        uint64_t id, uint64_t duration_ms,
                                        uint64_t interval_ms)
{
    if (timer == NULL) return CHARADE_ERR_NULL;
    if (id == 0u || interval_ms == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(timer,0,sizeof(*timer));
    timer->id = id;
    timer->duration_ms = duration_ms;
    timer->remaining_ms = duration_ms;
    timer->interval_ms = interval_ms;
    timer->timed_out = duration_ms == 0u;
    return CHARADE_OK;
}

charade_status charade_timer_component_start(charade_timer_component *timer)
{
    if (timer == NULL) return CHARADE_ERR_NULL;
    timer->running = !timer->timed_out;
    timer->have_tick = false;
    return CHARADE_OK;
}

charade_status charade_timer_component_stop(charade_timer_component *timer)
{
    if (timer == NULL) return CHARADE_ERR_NULL;
    timer->running = false;
    timer->have_tick = false;
    return CHARADE_OK;
}

charade_status charade_timer_component_reset(charade_timer_component *timer,
                                         uint64_t duration_ms)
{
    if (timer == NULL) return CHARADE_ERR_NULL;
    timer->duration_ms = duration_ms;
    timer->remaining_ms = duration_ms;
    timer->timed_out = duration_ms == 0u;
    timer->running = false;
    timer->have_tick = false;
    return CHARADE_OK;
}

charade_status charade_timer_component_step(charade_timer_component *timer,
                                        uint64_t dt_ms)
{
    if (timer == NULL) return CHARADE_ERR_NULL;
    if (!timer->running || timer->timed_out) return CHARADE_OK;
    if (dt_ms >= timer->remaining_ms) {
        timer->remaining_ms = 0u;
        timer->timed_out = true;
        timer->running = false;
    } else timer->remaining_ms -= dt_ms;
    return CHARADE_OK;
}

charade_status charade_timer_component_update(charade_timer_component *timer,
                                          const charade_msg *msg)
{
    uint64_t dt = 0u;
    if (timer == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (msg->type != CHARADE_MSG_TICK || msg->as.tick.id != timer->id || !timer->running) {
        return CHARADE_OK;
    }
    if (timer->have_tick && msg->as.tick.time_ms >= timer->last_tick_ms) {
        dt = msg->as.tick.time_ms - timer->last_tick_ms;
    }
    timer->last_tick_ms = msg->as.tick.time_ms;
    timer->have_tick = true;
    return charade_timer_component_step(timer,dt);
}

charade_status charade_timer_component_paint(const charade_timer_component *timer,
                                        charade_paint *canvas, uint32_t x, uint32_t y)
{
    if (timer == NULL) return CHARADE_ERR_NULL;
    return charade__component_clock_view(timer->remaining_ms,canvas,x,y,charade_style_new());
}

charade_status charade_stopwatch_init(charade_stopwatch *watch, uint64_t id)
{
    if (watch == NULL) return CHARADE_ERR_NULL;
    if (id == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(watch,0,sizeof(*watch));
    watch->id = id;
    return CHARADE_OK;
}

charade_status charade_stopwatch_start(charade_stopwatch *watch)
{
    if (watch == NULL) return CHARADE_ERR_NULL;
    watch->running = true;
    watch->have_tick = false;
    return CHARADE_OK;
}

charade_status charade_stopwatch_stop(charade_stopwatch *watch)
{
    if (watch == NULL) return CHARADE_ERR_NULL;
    watch->running = false;
    watch->have_tick = false;
    return CHARADE_OK;
}

charade_status charade_stopwatch_reset(charade_stopwatch *watch)
{
    if (watch == NULL) return CHARADE_ERR_NULL;
    watch->elapsed_ms = 0u;
    watch->have_tick = false;
    return CHARADE_OK;
}

charade_status charade_stopwatch_step(charade_stopwatch *watch, uint64_t dt_ms)
{
    if (watch == NULL) return CHARADE_ERR_NULL;
    if (!watch->running) return CHARADE_OK;
    if (UINT64_MAX - watch->elapsed_ms < dt_ms) return CHARADE_ERR_CAPACITY;
    watch->elapsed_ms += dt_ms;
    return CHARADE_OK;
}

charade_status charade_stopwatch_update(charade_stopwatch *watch, const charade_msg *msg)
{
    uint64_t dt = 0u;
    if (watch == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (msg->type != CHARADE_MSG_TICK || msg->as.tick.id != watch->id || !watch->running) {
        return CHARADE_OK;
    }
    if (watch->have_tick && msg->as.tick.time_ms >= watch->last_tick_ms) {
        dt = msg->as.tick.time_ms - watch->last_tick_ms;
    }
    watch->last_tick_ms = msg->as.tick.time_ms;
    watch->have_tick = true;
    return charade_stopwatch_step(watch,dt);
}

charade_status charade_stopwatch_paint(const charade_stopwatch *watch,
                                  charade_paint *canvas, uint32_t x, uint32_t y)
{
    if (watch == NULL) return CHARADE_ERR_NULL;
    return charade__component_clock_view(watch->elapsed_ms,canvas,x,y,charade_style_new());
}

charade_status charade_tabs_init(charade_tabs *tabs, const charade_str *names, size_t count)
{
    if (tabs == NULL || (names == NULL && count != 0u)) return CHARADE_ERR_NULL;
    if (count == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(tabs,0,sizeof(*tabs));
    tabs->names = names;
    tabs->count = count;
    tabs->active_style = charade_style_attributes(charade_style_new(),CHARADE_ATTR_BOLD | CHARADE_ATTR_UNDERLINE,true);
    tabs->inactive_style = charade_style_fg(charade_style_new(),charade_color_ansi(8u));
    return CHARADE_OK;
}

charade_status charade_tabs_update(charade_tabs *tabs, const charade_msg *msg)
{
    size_t active;
    if (tabs == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (tabs->count == 0u) return CHARADE_ERR_STATE;
    active = tabs->active;
    if (charade_key_is(msg,CHARADE_KEY_LEFT,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'h',0u)) {
        active = active == 0u ? tabs->count - 1u : active - 1u;
    } else if (charade_key_is(msg,CHARADE_KEY_RIGHT,0u,0u) ||
               charade_key_is(msg,CHARADE_KEY_RUNE,'l',0u) || charade_key_is(msg,CHARADE_KEY_TAB,0u,0u)) {
        active = (active + 1u) % tabs->count;
    } else if (charade_key_is(msg,CHARADE_KEY_HOME,0u,0u)) active = 0u;
    else if (charade_key_is(msg,CHARADE_KEY_END,0u,0u)) active = tabs->count - 1u;
    else if (msg->type == CHARADE_MSG_MOUSE && msg->as.mouse.kind == CHARADE_MOUSE_PRESS) {
        size_t i;
        uint32_t at = 0u;
        for (i = 0u; i < tabs->count; ++i) {
            size_t width = charade_text_width(tabs->names[i].data,tabs->names[i].len);
            if (msg->as.mouse.y == 0 && msg->as.mouse.x >= 0 &&
                (uint32_t)msg->as.mouse.x >= at && (uint32_t)msg->as.mouse.x < at + width + 2u) {
                active = i;
                break;
            }
            at += (uint32_t)width + 4u;
        }
    }
    tabs->active = active;
    return CHARADE_OK;
}

charade_status charade_tabs_paint(const charade_tabs *tabs, charade_paint *canvas,
                             uint32_t x, uint32_t y)
{
    size_t i;
    uint32_t at = x;
    if (tabs == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    for (i = 0u; i < tabs->count; ++i) {
        charade_style style = i == tabs->active ? tabs->active_style : tabs->inactive_style;
        charade_status status = charade_paint_put(canvas,at,y," ",1u,style);
        size_t width = charade_text_width(tabs->names[i].data,tabs->names[i].len);
        if (status != CHARADE_OK) return status;
        status = charade__component_text(canvas,at+1u,y,tabs->names[i],style,
                                       (uint32_t)width);
        if (status != CHARADE_OK) return status;
        status = charade_paint_put(canvas,at+(uint32_t)width+1u,y," ",1u,style);
        if (status != CHARADE_OK) return status;
        at += (uint32_t)width + 4u;
    }
    return CHARADE_OK;
}

charade_status charade_help_init(charade_help *help,
                             const charade_key_binding *bindings, size_t count)
{
    if (help == NULL || (bindings == NULL && count != 0u)) return CHARADE_ERR_NULL;
    memset(help,0,sizeof(*help));
    help->bindings = bindings;
    help->count = count;
    help->key_style = charade_style_fg(charade_style_new(),charade_color_ansi(6u));
    help->description_style = charade_style_new();
    help->separator_style = charade_style_fg(charade_style_new(),charade_color_ansi(8u));
    return CHARADE_OK;
}

charade_status charade_help_paint(const charade_help *help, charade_paint *canvas,
                             uint32_t x, uint32_t y)
{
    size_t i;
    uint32_t at = x, line = y;
    if (help == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    for (i = 0u; i < help->count; ++i) {
        const charade_key_binding *binding = &help->bindings[i];
        size_t key_w, desc_w, total;
        charade_status status;
        if (!binding->enabled) continue;
        key_w = charade_text_width(binding->help_key.data,binding->help_key.len);
        desc_w = charade_text_width(binding->help_description.data,binding->help_description.len);
        total = (uint32_t)(key_w + desc_w + 3u);
        if (help->width != 0u && at != x && at - x + total > help->width) {
            if (!help->show_all) break;
            at = x;
            ++line;
        }
        status = charade__component_text(canvas,at,line,binding->help_key,help->key_style,
                                       (uint32_t)key_w);
        if (status != CHARADE_OK) return status;
        at += (uint32_t)key_w;
        status = charade_paint_text(canvas,at,line," ",1u,help->description_style,NULL);
        if (status != CHARADE_OK) return status;
        ++at;
        status = charade__component_text(canvas,at,line,binding->help_description,
                                       help->description_style,(uint32_t)desc_w);
        if (status != CHARADE_OK) return status;
        at += (uint32_t)desc_w;
        {
            static const char separator[] = " • ";
            status = charade_paint_text(canvas,at,line,separator,sizeof(separator)-1u,
                                            help->separator_style,NULL);
        }
        if (status != CHARADE_OK) return status;
        at += 3u;
    }
    return CHARADE_OK;
}

static charade_status charade__component_encode(uint32_t cp, char bytes[4], size_t *len)
{
    if (cp <= 0x7fu) { bytes[0] = (char)cp; *len = 1u; }
    else if (cp <= 0x7ffu) {
        bytes[0] = (char)(0xc0u | (cp >> 6));
        bytes[1] = (char)(0x80u | (cp & 0x3fu)); *len = 2u;
    } else if (cp <= 0xffffu && !(cp >= 0xd800u && cp <= 0xdfffu)) {
        bytes[0] = (char)(0xe0u | (cp >> 12));
        bytes[1] = (char)(0x80u | ((cp >> 6) & 0x3fu));
        bytes[2] = (char)(0x80u | (cp & 0x3fu)); *len = 3u;
    } else if (cp >= 0x10000u && cp <= 0x10ffffu) {
        bytes[0] = (char)(0xf0u | (cp >> 18));
        bytes[1] = (char)(0x80u | ((cp >> 12) & 0x3fu));
        bytes[2] = (char)(0x80u | ((cp >> 6) & 0x3fu));
        bytes[3] = (char)(0x80u | (cp & 0x3fu)); *len = 4u;
    } else return CHARADE_ERR_INVALID_UTF8;
    return CHARADE_OK;
}

static charade_status charade__component_validate(const char *text, size_t len)
{
    size_t offset = 0u;
    if (text == NULL && len != 0u) return CHARADE_ERR_NULL;
    while (offset < len) {
        uint32_t cp;
        size_t used;
        charade_status status = charade_utf8_decode(text+offset,len-offset,&cp,&used);
        if (status != CHARADE_OK) return status;
        offset += used;
    }
    return CHARADE_OK;
}

static size_t charade__component_chars(const char *text, size_t len)
{
    size_t offset = 0u, count = 0u;
    while (offset < len) {
        uint32_t cp;
        size_t used;
        if (charade_utf8_decode(text+offset,len-offset,&cp,&used) != CHARADE_OK) break;
        ++count;
        offset += used;
    }
    return count;
}

static size_t charade__component_previous(const char *text, size_t cursor)
{
    size_t offset = 0u, previous = 0u;
    while (offset < cursor) {
        charade_cluster cluster;
        previous = offset;
        if (charade_grapheme_next(text,cursor,offset,&cluster) != CHARADE_OK || cluster.len == 0u) break;
        offset += cluster.len;
    }
    return previous;
}

static size_t charade__component_next(const char *text, size_t len, size_t cursor)
{
    charade_cluster cluster;
    if (cursor >= len) return len;
    if (charade_grapheme_next(text,len,cursor,&cluster) != CHARADE_OK) return cursor + 1u;
    return cursor + cluster.len;
}

static size_t charade__component_word_left(const char *text, size_t cursor)
{
    cursor = charade__component_previous(text,cursor);
    while (cursor != 0u) {
        size_t previous = charade__component_previous(text,cursor);
        charade_cluster cluster;
        if (charade_grapheme_next(text,cursor,previous,&cluster) != CHARADE_OK) break;
        if (cluster.first_cp != ' ' && cluster.first_cp != '\n' && cluster.first_cp != '\t') break;
        cursor = previous;
    }
    while (cursor != 0u) {
        size_t previous = charade__component_previous(text,cursor);
        charade_cluster cluster;
        if (charade_grapheme_next(text,cursor,previous,&cluster) != CHARADE_OK) break;
        if (cluster.first_cp == ' ' || cluster.first_cp == '\n' || cluster.first_cp == '\t') break;
        cursor = previous;
    }
    return cursor;
}

static size_t charade__component_word_right(const char *text, size_t len, size_t cursor)
{
    while (cursor < len) {
        charade_cluster cluster;
        if (charade_grapheme_next(text,len,cursor,&cluster) != CHARADE_OK) break;
        if (cluster.first_cp != ' ' && cluster.first_cp != '\n' && cluster.first_cp != '\t') break;
        cursor += cluster.len;
    }
    while (cursor < len) {
        charade_cluster cluster;
        if (charade_grapheme_next(text,len,cursor,&cluster) != CHARADE_OK) break;
        if (cluster.first_cp == ' ' || cluster.first_cp == '\n' || cluster.first_cp == '\t') break;
        cursor += cluster.len;
    }
    return cursor;
}

static charade_status charade__component_insert(char *buffer, size_t cap, size_t *len,
                                            size_t *cursor, size_t char_limit,
                                            const char *text, size_t amount)
{
    size_t current_chars;
    size_t insert_chars;
    if ((buffer == NULL && cap != 0u) || (text == NULL && amount != 0u) ||
        len == NULL || cursor == NULL) return CHARADE_ERR_NULL;
    if (*len > cap || *cursor > *len) return CHARADE_ERR_STATE;
    if (charade__component_validate(text,amount) != CHARADE_OK) return CHARADE_ERR_INVALID_UTF8;
    current_chars = charade__component_chars(buffer,*len);
    insert_chars = charade__component_chars(text,amount);
    if (char_limit != 0u && insert_chars > char_limit -
        (current_chars < char_limit ? current_chars : char_limit)) return CHARADE_ERR_CAPACITY;
    if (amount > cap - *len) return CHARADE_ERR_CAPACITY;
    if (amount == 0u) return CHARADE_OK;
    memmove(buffer+*cursor+amount,buffer+*cursor,*len-*cursor);
    memmove(buffer+*cursor,text,amount);
    *len += amount;
    *cursor += amount;
    return CHARADE_OK;
}

static void charade__component_delete(char *buffer, size_t *len, size_t from, size_t to)
{
    if (to <= from || to > *len) return;
    memmove(buffer+from,buffer+to,*len-to);
    *len -= to-from;
}

static uint32_t charade__textinput_available(const charade_textinput *input,
                                           const charade_paint *canvas, uint32_t x)
{
    uint32_t prompt = (uint32_t)charade_text_width(input->prompt.data,input->prompt.len);
    uint32_t available = input->width;
    if (available == 0u && charade_paint_width(canvas) > x) available = charade_paint_width(canvas) - x;
    return available > prompt ? available - prompt : 0u;
}

static size_t charade__textinput_width(const charade_textinput *input, size_t from, size_t to)
{
    size_t count = 0u;
    if (input->echo == '\0') return charade_text_width(input->buffer+from,to-from);
    while (from < to) {
        size_t next = charade__component_next(input->buffer,to,from);
        if (next <= from) break;
        ++count;
        from = next;
    }
    return count;
}

static void charade__textinput_ensure(charade_textinput *input, uint32_t width)
{
    if (input->view_byte > input->cursor_byte) input->view_byte = input->cursor_byte;
    while (input->view_byte < input->cursor_byte &&
           charade__textinput_width(input,input->view_byte,input->cursor_byte) > width) {
        input->view_byte = charade__component_next(input->buffer,input->len,input->view_byte);
    }
    while (input->view_byte != 0u) {
        size_t previous = charade__component_previous(input->buffer,input->view_byte);
        if (charade__textinput_width(input,previous,input->cursor_byte) > width) break;
        input->view_byte = previous;
    }
}

charade_status charade_textinput_init(charade_textinput *input, char *buffer, size_t cap)
{
    if (input == NULL || (buffer == NULL && cap != 0u)) return CHARADE_ERR_NULL;
    memset(input,0,sizeof(*input));
    input->buffer = buffer;
    input->cap = cap;
    input->prompt = (charade_str){"> ",2u};
    input->text_style = charade_style_new();
    input->prompt_style = charade_style_fg(charade_style_new(),charade_color_ansi(6u));
    input->placeholder_style = charade_style_fg(charade_style_new(),charade_color_ansi(8u));
    return charade_cursor_init(&input->cursor);
}

/* Reject line-breaking and terminal/bidi control scalars transactionally. */
static charade_status charade__single_line(const char *text, size_t len)
{
    size_t at = 0;
    if (text == NULL && len != 0u) return CHARADE_ERR_NULL;
    while (at < len) {
        uint32_t cp; size_t used;
        if (charade_utf8_decode(text+at,len-at,&cp,&used) != CHARADE_OK) return CHARADE_ERR_INVALID_UTF8;
        if (charade_codepoint_width(cp) < 0 || cp == 0x2028u || cp == 0x2029u)
            return CHARADE_ERR_INVALID_ARGUMENT;
        at += used;
    }
    return CHARADE_OK;
}

charade_status charade_textinput_set(charade_textinput *input, const char *text, size_t len)
{
    charade_status status;
    size_t cursor = 0u, new_len = 0u;
    if (input == NULL) return CHARADE_ERR_NULL;
    status = charade__single_line(text,len);
    if (status != CHARADE_OK) return status;
    status = charade__component_insert(input->buffer,input->cap,&new_len,&cursor,
                                     input->char_limit,text,len);
    if (status != CHARADE_OK) return status;
    input->len = new_len;
    input->cursor_byte = cursor;
    input->view_byte = 0u;
    input->cursor.visible = true;
    input->cursor.elapsed_ms = 0u;
    return CHARADE_OK;
}

charade_status charade_textinput_clear(charade_textinput *input)
{
    if (input == NULL) return CHARADE_ERR_NULL;
    input->len = 0u;
    input->cursor_byte = 0u;
    input->view_byte = 0u;
    return CHARADE_OK;
}

charade_status charade_textinput_update(charade_textinput *input, const charade_msg *msg)
{
    size_t from, to;
    charade_status status;
    if (input == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (msg->type == CHARADE_MSG_FOCUS) return charade_cursor_focus(&input->cursor,msg->as.focus.focused);
    if (!input->cursor.focused) return CHARADE_OK;
    if (msg->type == CHARADE_MSG_PASTE) {
        if (msg->as.paste.truncated || msg->as.paste.len > sizeof(msg->as.paste.bytes)) return CHARADE_ERR_CAPACITY;
        status = charade__single_line(msg->as.paste.bytes,msg->as.paste.len);
        if (status != CHARADE_OK) return status;
        status = charade__component_insert(input->buffer,input->cap,&input->len,&input->cursor_byte,
                                         input->char_limit,msg->as.paste.bytes,msg->as.paste.len);
        if (status != CHARADE_OK) return status;
        input->cursor.visible = true;
        return CHARADE_OK;
    }
    if (msg->type != CHARADE_MSG_KEY) return CHARADE_OK;
    if (msg->as.key.code == CHARADE_KEY_LEFT) {
        input->cursor_byte = (msg->as.key.mods & CHARADE_MOD_ALT) != 0u
            ? charade__component_word_left(input->buffer,input->cursor_byte)
            : charade__component_previous(input->buffer,input->cursor_byte);
    } else if (msg->as.key.code == CHARADE_KEY_RIGHT) {
        input->cursor_byte = (msg->as.key.mods & CHARADE_MOD_ALT) != 0u
            ? charade__component_word_right(input->buffer,input->len,input->cursor_byte)
            : charade__component_next(input->buffer,input->len,input->cursor_byte);
    } else if (msg->as.key.code == CHARADE_KEY_HOME ||
               charade_key_is(msg,CHARADE_KEY_RUNE,'a',CHARADE_MOD_CTRL)) input->cursor_byte = 0u;
    else if (msg->as.key.code == CHARADE_KEY_END ||
             charade_key_is(msg,CHARADE_KEY_RUNE,'e',CHARADE_MOD_CTRL)) input->cursor_byte = input->len;
    else if (msg->as.key.code == CHARADE_KEY_BACKSPACE) {
        from = (msg->as.key.mods & CHARADE_MOD_ALT) != 0u
            ? charade__component_word_left(input->buffer,input->cursor_byte)
            : charade__component_previous(input->buffer,input->cursor_byte);
        charade__component_delete(input->buffer,&input->len,from,input->cursor_byte);
        input->cursor_byte = from;
    } else if (msg->as.key.code == CHARADE_KEY_DELETE ||
               charade_key_is(msg,CHARADE_KEY_RUNE,'d',CHARADE_MOD_CTRL)) {
        to = (msg->as.key.mods & CHARADE_MOD_ALT) != 0u
            ? charade__component_word_right(input->buffer,input->len,input->cursor_byte)
            : charade__component_next(input->buffer,input->len,input->cursor_byte);
        charade__component_delete(input->buffer,&input->len,input->cursor_byte,to);
    } else if (charade_key_is(msg,CHARADE_KEY_RUNE,'w',CHARADE_MOD_CTRL) ||
               charade_key_is(msg,CHARADE_KEY_RUNE,'u',CHARADE_MOD_CTRL)) {
        from = msg->as.key.rune == 'w' ? charade__component_word_left(input->buffer,input->cursor_byte) : 0u;
        charade__component_delete(input->buffer,&input->len,from,input->cursor_byte);
        input->cursor_byte = from;
    } else if (charade_key_is(msg,CHARADE_KEY_RUNE,'k',CHARADE_MOD_CTRL)) {
        charade__component_delete(input->buffer,&input->len,input->cursor_byte,input->len);
    } else if (msg->as.key.code == CHARADE_KEY_RUNE && msg->as.key.mods == 0u &&
               msg->as.key.rune >= 0x20u && msg->as.key.rune != 0x7fu) {
        char bytes[4];
        size_t amount;
        status = charade__component_encode(msg->as.key.rune,bytes,&amount);
        if (status != CHARADE_OK) return status;
        status = charade__single_line(bytes,amount);
        if (status != CHARADE_OK) return status;
        status = charade__component_insert(input->buffer,input->cap,&input->len,&input->cursor_byte,
                                         input->char_limit,bytes,amount);
        if (status != CHARADE_OK) return status;
    }
    input->cursor.visible = true;
    input->cursor.elapsed_ms = 0u;
    return CHARADE_OK;
}

charade_status charade_textinput_paint(charade_textinput *input, charade_paint *canvas,
                                  uint32_t x, uint32_t y)
{
    uint32_t prompt_w, width, column = 0u;
    size_t offset;
    if (input == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    prompt_w = (uint32_t)charade_text_width(input->prompt.data,input->prompt.len);
    width = charade__textinput_available(input,canvas,x);
    {
        charade_status status = charade__component_text(canvas,x,y,input->prompt,input->prompt_style,prompt_w);
        if (status != CHARADE_OK) return status;
    }
    x += prompt_w;
    charade__textinput_ensure(input,width);
    if (input->len == 0u && input->placeholder.len != 0u) {
        charade_status status = charade__component_text(canvas,x,y,input->placeholder,
                                                    input->placeholder_style,width);
        if (status != CHARADE_OK) return status;
    }
    offset = input->view_byte;
    while (offset < input->len && column < width) {
        charade_cluster cluster;
        charade_style style = input->text_style;
        const char *text;
        size_t amount;
        charade_status status = charade_grapheme_next(input->buffer,input->len,offset,&cluster);
        if (status != CHARADE_OK) return status;
        text = input->buffer + offset;
        amount = cluster.len;
        if (input->echo != '\0') { text = &input->echo; amount = 1u; cluster.width = 1; }
        if (cluster.width > 0 && column + (uint32_t)cluster.width > width) break;
        if (offset == input->cursor_byte && input->cursor.focused && input->cursor.visible) style = input->cursor.style;
        status = charade_paint_put(canvas,x+column,y,text,amount,style);
        if (status != CHARADE_OK) return status;
        column += (uint32_t)(cluster.width > 0 ? cluster.width : 0);
        offset += input->echo == '\0' ? amount : cluster.len;
    }
    if (input->cursor_byte == input->len && column < width) {
        return charade_cursor_paint(&input->cursor,canvas,x+column,y," ",1u);
    }
    return CHARADE_OK;
}

charade_status charade_textinput_cursor_position(const charade_textinput *input,
                                             uint32_t *x, uint32_t *y)
{
    if (input == NULL || x == NULL || y == NULL) return CHARADE_ERR_NULL;
    if (input->view_byte > input->cursor_byte || input->cursor_byte > input->len) return CHARADE_ERR_STATE;
    *x = (uint32_t)(charade_text_width(input->prompt.data,input->prompt.len) +
        charade__textinput_width(input,input->view_byte,input->cursor_byte));
    *y = 0u;
    return CHARADE_OK;
}

static size_t charade__line_start(const char *text, size_t cursor)
{
    while (cursor != 0u && text[cursor - 1u] != '\n') --cursor;
    return cursor;
}

static size_t charade__line_end(const char *text, size_t len, size_t cursor)
{
    while (cursor < len && text[cursor] != '\n') ++cursor;
    return cursor;
}

static size_t charade__line_number(const char *text, size_t cursor)
{
    size_t i, line = 0u;
    for (i = 0u; i < cursor; ++i) if (text[i] == '\n') ++line;
    return line;
}

static uint32_t charade__line_column(const char *text, size_t start, size_t cursor)
{
    return (uint32_t)charade_text_width(text+start,cursor-start);
}

static size_t charade__line_at_column(const char *text, size_t start, size_t end,
                                    size_t wanted)
{
    size_t offset = start;
    size_t column = 0u;
    while (offset < end) {
        charade_cluster cluster;
        if (column >= wanted) break;
        if (charade_grapheme_next(text,end,offset,&cluster) != CHARADE_OK) break;
        if (column + (size_t)(cluster.width > 0 ? cluster.width : 0) > wanted) break;
        column += (size_t)(cluster.width > 0 ? cluster.width : 0);
        offset += cluster.len;
    }
    return offset;
}

static charade_status charade__component_draw_line(charade_paint *canvas, uint32_t x, uint32_t y,
                                               const char *text, size_t len,
                                               uint32_t column_offset, uint32_t width,
                                               charade_style style)
{
    size_t offset = 0u;
    uint32_t column = 0u, drawn = 0u;
    while (offset < len && drawn < width) {
        charade_cluster cluster;
        charade_status status = charade_grapheme_next(text,len,offset,&cluster);
        uint32_t w;
        if (status != CHARADE_OK) return status;
        w = (uint32_t)(cluster.width > 0 ? cluster.width : 0);
        if (column + w <= column_offset) { column += w; offset += cluster.len; continue; }
        if (column < column_offset) {
            drawn = column + w - column_offset;
            column += w; offset += cluster.len; continue;
        }
        if (drawn + w > width) break;
        status = charade_paint_put(canvas,x+drawn,y,text+offset,cluster.len,style);
        if (status != CHARADE_OK) return status;
        column += w;
        drawn += w;
        offset += cluster.len;
    }
    return CHARADE_OK;
}

static void charade__textarea_ensure(charade_textarea *area);

charade_status charade_textarea_init(charade_textarea *area, char *buffer, size_t cap)
{
    if (area == NULL || (buffer == NULL && cap != 0u)) return CHARADE_ERR_NULL;
    memset(area,0,sizeof(*area));
    area->buffer = buffer;
    area->cap = cap;
    area->width = 40u;
    area->height = 5u;
    area->text_style = charade_style_new();
    area->placeholder_style = charade_style_fg(charade_style_new(),charade_color_ansi(8u));
    return charade_cursor_init(&area->cursor);
}

charade_status charade_textarea_set(charade_textarea *area, const char *text, size_t len)
{
    size_t cursor = 0u, new_len = 0u;
    charade_status status;
    if (area == NULL) return CHARADE_ERR_NULL;
    status = charade__component_insert(area->buffer,area->cap,&new_len,&cursor,
                                     area->char_limit,text,len);
    if (status != CHARADE_OK) return status;
    area->len = new_len;
    area->cursor_byte = cursor;
    area->line_offset = 0u;
    area->column_offset = 0u;
    area->have_preferred_column = false;
    area->cursor.visible = true;
    area->cursor.elapsed_ms = 0u;
    charade__textarea_ensure(area);
    return CHARADE_OK;
}

static void charade__textarea_vertical(charade_textarea *area, bool down, size_t count)
{
    size_t start = charade__line_start(area->buffer,area->cursor_byte);
    size_t end = charade__line_end(area->buffer,area->len,area->cursor_byte);
    size_t column = area->have_preferred_column ? area->preferred_column
        : charade__line_column(area->buffer,start,area->cursor_byte);
    if (!area->have_preferred_column) {
        area->preferred_column = column;
        area->have_preferred_column = true;
    }
    while (count-- != 0u) {
        if (down) {
            if (end == area->len) break;
            start = end + 1u;
            end = charade__line_end(area->buffer,area->len,start);
        } else {
            if (start == 0u) break;
            end = start - 1u;
            start = charade__line_start(area->buffer,end);
        }
    }
    area->cursor_byte = charade__line_at_column(area->buffer,start,end,column);
}

static void charade__textarea_ensure(charade_textarea *area)
{
    size_t line = charade__line_number(area->buffer,area->cursor_byte);
    size_t start = charade__line_start(area->buffer,area->cursor_byte);
    uint32_t column = charade__line_column(area->buffer,start,area->cursor_byte);
    if (line < area->line_offset) area->line_offset = (uint32_t)line;
    if (area->height != 0u && line >= area->line_offset + area->height) {
        area->line_offset = (uint32_t)(line - area->height + 1u);
    }
    if (column < area->column_offset) area->column_offset = column;
    if (area->width != 0u && column >= area->column_offset + area->width) {
        area->column_offset = column - area->width + 1u;
    }
}

charade_status charade_textarea_update(charade_textarea *area, const charade_msg *msg)
{
    charade_status status;
    if (area == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (msg->type == CHARADE_MSG_FOCUS) return charade_cursor_focus(&area->cursor,msg->as.focus.focused);
    if (!area->cursor.focused) return CHARADE_OK;
    if (msg->type == CHARADE_MSG_PASTE) {
        if (msg->as.paste.truncated || msg->as.paste.len > sizeof(msg->as.paste.bytes)) return CHARADE_ERR_CAPACITY;
        status = charade__component_insert(area->buffer,area->cap,&area->len,&area->cursor_byte,
                                         area->char_limit,msg->as.paste.bytes,msg->as.paste.len);
        if (status != CHARADE_OK) return status;
    } else if (msg->type == CHARADE_MSG_KEY) {
        if (msg->as.key.code == CHARADE_KEY_LEFT) {
            area->cursor_byte = (msg->as.key.mods & CHARADE_MOD_ALT) != 0u
                ? charade__component_word_left(area->buffer,area->cursor_byte)
                : charade__component_previous(area->buffer,area->cursor_byte);
        } else if (msg->as.key.code == CHARADE_KEY_RIGHT) {
            area->cursor_byte = (msg->as.key.mods & CHARADE_MOD_ALT) != 0u
                ? charade__component_word_right(area->buffer,area->len,area->cursor_byte)
                : charade__component_next(area->buffer,area->len,area->cursor_byte);
        } else if (msg->as.key.code == CHARADE_KEY_UP) charade__textarea_vertical(area,false,1u);
        else if (msg->as.key.code == CHARADE_KEY_DOWN) charade__textarea_vertical(area,true,1u);
        else if (msg->as.key.code == CHARADE_KEY_PGUP) charade__textarea_vertical(area,false,area->height);
        else if (msg->as.key.code == CHARADE_KEY_PGDN) charade__textarea_vertical(area,true,area->height);
        else if (msg->as.key.code == CHARADE_KEY_HOME) area->cursor_byte = charade__line_start(area->buffer,area->cursor_byte);
        else if (msg->as.key.code == CHARADE_KEY_END) area->cursor_byte = charade__line_end(area->buffer,area->len,area->cursor_byte);
        else if (msg->as.key.code == CHARADE_KEY_BACKSPACE) {
            size_t from = charade__component_previous(area->buffer,area->cursor_byte);
            charade__component_delete(area->buffer,&area->len,from,area->cursor_byte);
            area->cursor_byte = from;
        } else if (msg->as.key.code == CHARADE_KEY_DELETE) {
            charade__component_delete(area->buffer,&area->len,area->cursor_byte,
                charade__component_next(area->buffer,area->len,area->cursor_byte));
        } else if (msg->as.key.code == CHARADE_KEY_ENTER ||
                   (msg->as.key.code == CHARADE_KEY_RUNE && msg->as.key.mods == 0u &&
                    msg->as.key.rune >= 0x20u && msg->as.key.rune != 0x7fu)) {
            char bytes[4];
            size_t amount;
            uint32_t rune = msg->as.key.code == CHARADE_KEY_ENTER ? '\n' : msg->as.key.rune;
            status = charade__component_encode(rune,bytes,&amount);
            if (status != CHARADE_OK) return status;
            status = charade__component_insert(area->buffer,area->cap,&area->len,&area->cursor_byte,
                                             area->char_limit,bytes,amount);
            if (status != CHARADE_OK) return status;
        }
    }
    if (msg->type == CHARADE_MSG_KEY &&
        (msg->as.key.code == CHARADE_KEY_UP || msg->as.key.code == CHARADE_KEY_DOWN ||
         msg->as.key.code == CHARADE_KEY_PGUP || msg->as.key.code == CHARADE_KEY_PGDN)) {
        /* Preserve the preferred display column across repeated vertical moves. */
    } else if (msg->type == CHARADE_MSG_KEY || msg->type == CHARADE_MSG_PASTE) {
        area->have_preferred_column = false;
    }
    charade__textarea_ensure(area);
    area->cursor.visible = true;
    area->cursor.elapsed_ms = 0u;
    return CHARADE_OK;
}

charade_status charade_textarea_paint(charade_textarea *area, charade_paint *canvas,
                                 uint32_t x, uint32_t y)
{
    size_t offset = 0u;
    uint32_t line = 0u, row = 0u;
    if (area == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    if (area->len == 0u && area->placeholder.len != 0u) {
        charade_status status = charade__component_text(canvas,x,y,area->placeholder,
                                                    area->placeholder_style,area->width);
        if (status != CHARADE_OK) return status;
    }
    while (line < area->line_offset && offset < area->len) {
        if (area->buffer[offset++] == '\n') ++line;
    }
    while (row < area->height && offset <= area->len) {
        size_t end = charade__line_end(area->buffer,area->len,offset);
        charade_status status = charade__component_draw_line(canvas,x,y+row,area->buffer+offset,
            end-offset,area->column_offset,area->width,area->text_style);
        if (status != CHARADE_OK) return status;
        ++row;
        if (end == area->len) break;
        offset = end + 1u;
        ++line;
    }
    if (area->cursor.focused && area->cursor.visible) {
        uint32_t cx, cy;
        size_t end = charade__line_end(area->buffer,area->len,area->cursor_byte);
        size_t amount = area->cursor_byte < end ? charade__component_next(area->buffer,end,area->cursor_byte) : 0u;
        charade_status status = charade_textarea_cursor_position(area,&cx,&cy);
        if (status != CHARADE_OK) return status;
        if (cx < area->width && cy < area->height) {
            status = charade_cursor_paint(&area->cursor,canvas,x+cx,y+cy,
                amount != 0u ? area->buffer+area->cursor_byte : " ",amount != 0u ? amount-area->cursor_byte : 1u);
            if (status != CHARADE_OK) return status;
        }
    }
    return CHARADE_OK;
}

charade_status charade_textarea_cursor_position(const charade_textarea *area,
                                            uint32_t *x, uint32_t *y)
{
    size_t start, line;
    uint32_t column;
    if (area == NULL || x == NULL || y == NULL) return CHARADE_ERR_NULL;
    start = charade__line_start(area->buffer,area->cursor_byte);
    line = charade__line_number(area->buffer,area->cursor_byte);
    column = charade__line_column(area->buffer,start,area->cursor_byte);
    *x = column >= area->column_offset ? column - area->column_offset : 0u;
    *y = line >= area->line_offset ? (uint32_t)(line - area->line_offset) : 0u;
    return CHARADE_OK;
}

static bool charade__component_fuzzy(charade_str text, const char *query, size_t len)
{
    size_t at = 0u, i;
    for (i = 0u; i < text.len && at < len; ++i) {
        unsigned char a = (unsigned char)text.data[i];
        unsigned char b = (unsigned char)query[at];
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + ('a' - 'A'));
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b + ('a' - 'A'));
        if (a == b) ++at;
    }
    return at == len;
}

static size_t charade__list_position(const charade_list *list)
{
    size_t i;
    for (i = 0u; i < list->visible_count; ++i) if (list->visible[i] == list->selected) return i;
    return 0u;
}

static void charade__list_ensure(charade_list *list)
{
    size_t position = charade__list_position(list);
    if (position < list->offset) list->offset = position;
    if (list->height != 0u && position >= list->offset + list->height) {
        list->offset = position - list->height + 1u;
    }
}

charade_status charade_list_init(charade_list *list, const charade_list_item *items,
                             size_t count, size_t *visible, size_t visible_cap)
{
    if (list == NULL || (items == NULL && count != 0u) ||
        (visible == NULL && visible_cap != 0u)) return CHARADE_ERR_NULL;
    if (count > visible_cap) return CHARADE_ERR_CAPACITY;
    memset(list,0,sizeof(*list));
    list->items = items;
    list->count = count;
    list->visible = visible;
    list->visible_cap = visible_cap;
    list->width = 40u;
    list->height = 10u;
    list->title_style = charade_style_new();
    list->description_style = charade_style_fg(charade_style_new(),charade_color_ansi(8u));
    list->selected_style = charade_style_attributes(charade_style_new(),CHARADE_ATTR_REVERSE,true);
    list->status_style = charade_style_fg(charade_style_new(),charade_color_ansi(6u));
    return charade_list_set_filter(list,NULL,0u);
}

charade_status charade_list_set_filter(charade_list *list, const char *query, size_t len)
{
    size_t i;
    if (list == NULL || (query == NULL && len != 0u) ||
        (list->items == NULL && list->count != 0u) ||
        (list->visible == NULL && list->count != 0u)) return CHARADE_ERR_NULL;
    if (list->count > list->visible_cap) return CHARADE_ERR_CAPACITY;
    list->visible_count = 0u;
    list->filter.data = query;
    list->filter.len = len;
    list->filtering = len != 0u;
    for (i = 0u; i < list->count; ++i) {
        if (charade__component_fuzzy(list->items[i].title,query,len) ||
            charade__component_fuzzy(list->items[i].description,query,len)) {
            list->visible[list->visible_count++] = i;
        }
    }
    list->selected = list->visible_count == 0u ? 0u : list->visible[0];
    list->offset = 0u;
    return CHARADE_OK;
}

charade_status charade_list_update(charade_list *list, const charade_msg *msg)
{
    size_t position;
    if (list == NULL || msg == NULL || (list->visible == NULL && list->visible_count != 0u)) {
        return CHARADE_ERR_NULL;
    }
    if (list->visible_count > list->visible_cap || list->visible_count > list->count) {
        return CHARADE_ERR_STATE;
    }
    if (list->visible_count == 0u || msg->type != CHARADE_MSG_KEY) return CHARADE_OK;
    position = charade__list_position(list);
    if (charade_key_is(msg,CHARADE_KEY_UP,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'k',0u)) {
        position = position == 0u ? 0u : position - 1u;
    } else if (charade_key_is(msg,CHARADE_KEY_DOWN,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'j',0u)) {
        if (position + 1u < list->visible_count) ++position;
    } else if (charade_key_is(msg,CHARADE_KEY_HOME,0u,0u)) position = 0u;
    else if (charade_key_is(msg,CHARADE_KEY_END,0u,0u)) position = list->visible_count - 1u;
    else if (charade_key_is(msg,CHARADE_KEY_PGUP,0u,0u)) position = position > list->height ? position-list->height : 0u;
    else if (charade_key_is(msg,CHARADE_KEY_PGDN,0u,0u)) {
        position += list->height;
        if (position >= list->visible_count) position = list->visible_count - 1u;
    }
    list->selected = list->visible[position];
    charade__list_ensure(list);
    return CHARADE_OK;
}

charade_status charade_list_selected(const charade_list *list,
                                 const charade_list_item **item)
{
    if (list == NULL || item == NULL) return CHARADE_ERR_NULL;
    if (list->visible_count > list->visible_cap || list->visible_count > list->count) {
        return CHARADE_ERR_STATE;
    }
    if (list->visible_count == 0u || list->selected >= list->count) return CHARADE_AGAIN;
    {
        size_t i;
        bool found = false;
        for (i = 0u; i < list->visible_count; ++i) {
            if (list->visible[i] == list->selected) { found = true; break; }
        }
        if (!found) return CHARADE_AGAIN;
    }
    *item = &list->items[list->selected];
    return CHARADE_OK;
}

charade_status charade_list_paint(charade_list *list, charade_paint *canvas,
                             uint32_t x, uint32_t y)
{
    uint32_t row = 0u;
    size_t at;
    if (list == NULL || canvas == NULL || (list->visible == NULL && list->visible_count != 0u)) {
        return CHARADE_ERR_NULL;
    }
    if (list->visible_count > list->visible_cap || list->visible_count > list->count) {
        return CHARADE_ERR_STATE;
    }
    if (list->filtering || list->status.len != 0u) {
        charade_str text = list->filtering ? list->filter : list->status;
        charade_style style = list->filtering ? list->title_style : list->status_style;
        charade_status status = charade__component_text(canvas,x,y,text,style,list->width);
        if (status != CHARADE_OK) return status;
        ++row;
    }
    at = list->offset;
    while (row < list->height && at < list->visible_count) {
        size_t index = list->visible[at];
        const charade_list_item *item;
        if (index >= list->count) return CHARADE_ERR_STATE;
        item = &list->items[index];
        charade_style style = index == list->selected ? list->selected_style : list->title_style;
        uint32_t used = 0u;
        charade_status status = charade_paint_text(canvas,x,y+row,index == list->selected ? "> " : "  ",
                                                     2u,style,NULL);
        if (status != CHARADE_OK) return status;
        used = 2u;
        status = charade__component_text(canvas,x+used,y+row,item->title,style,
                                       list->width > used ? list->width-used : 0u);
        if (status != CHARADE_OK) return status;
        used += (uint32_t)charade_text_width(item->title.data,item->title.len);
        if (item->description.len != 0u && used + 3u < list->width) {
            status = charade_paint_text(canvas,x+used,y+row," — ",5u,
                                            list->description_style,NULL);
            if (status != CHARADE_OK) return status;
            used += 3u;
            status = charade__component_text(canvas,x+used,y+row,item->description,
                                           list->description_style,list->width-used);
            if (status != CHARADE_OK) return status;
        }
        ++row;
        ++at;
    }
    return CHARADE_OK;
}

charade_status charade_table_init(charade_table *table,
                              const charade_table_column *columns, size_t column_count,
                              const charade_table_row *rows, size_t row_count)
{
    if (table == NULL || (columns == NULL && column_count != 0u) ||
        (rows == NULL && row_count != 0u)) return CHARADE_ERR_NULL;
    if (column_count == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(table,0,sizeof(*table));
    table->columns = columns;
    table->column_count = column_count;
    table->rows = rows;
    table->row_count = row_count;
    table->height = 10u;
    table->header_style = charade_style_attributes(charade_style_new(),CHARADE_ATTR_BOLD,true);
    table->row_style = charade_style_new();
    table->selected_style = charade_style_attributes(charade_style_new(),CHARADE_ATTR_REVERSE,true);
    return CHARADE_OK;
}

charade_status charade_table_update(charade_table *table, const charade_msg *msg)
{
    if (table == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (msg->type != CHARADE_MSG_KEY || table->row_count == 0u) return CHARADE_OK;
    if (charade_key_is(msg,CHARADE_KEY_UP,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'k',0u)) {
        if (table->selected != 0u) --table->selected;
    } else if (charade_key_is(msg,CHARADE_KEY_DOWN,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'j',0u)) {
        if (table->selected + 1u < table->row_count) ++table->selected;
    } else if (charade_key_is(msg,CHARADE_KEY_HOME,0u,0u)) table->selected = 0u;
    else if (charade_key_is(msg,CHARADE_KEY_END,0u,0u)) table->selected = table->row_count-1u;
    if (table->selected < table->offset) table->offset = table->selected;
    if (table->height > 1u && table->selected >= table->offset + table->height - 1u) {
        table->offset = table->selected - table->height + 2u;
    }
    return CHARADE_OK;
}

charade_status charade_table_paint(charade_table *table, charade_paint *canvas,
                              uint32_t x, uint32_t y)
{
    size_t column, row;
    uint32_t at;
    if (table == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    at = x;
    for (column = 0u; column < table->column_count; ++column) {
        const charade_table_column *c = &table->columns[column];
        charade_status status = charade__component_text(canvas,at,y,c->title,table->header_style,c->width);
        if (status != CHARADE_OK) return status;
        at += c->width + 1u;
    }
    for (row = table->offset; row < table->row_count && row-table->offset+1u < table->height; ++row) {
        const charade_table_row *r = &table->rows[row];
        uint32_t screen_y = y + 1u + (uint32_t)(row-table->offset);
        charade_style style = row == table->selected ? table->selected_style : table->row_style;
        at = x;
        for (column = 0u; column < table->column_count; ++column) {
            const charade_table_column *c = &table->columns[column];
            if (column < r->cell_count) {
                charade_status status = charade__component_text(canvas,at,screen_y,r->cells[column],style,c->width);
                if (status != CHARADE_OK) return status;
            }
            at += c->width + 1u;
        }
    }
    return CHARADE_OK;
}

charade_status charade_viewport_init(charade_viewport *viewport,
                                 uint32_t width, uint32_t height)
{
    if (viewport == NULL) return CHARADE_ERR_NULL;
    if (width == 0u || height == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(viewport,0,sizeof(*viewport));
    viewport->width = width;
    viewport->height = height;
    viewport->style = charade_style_new();
    viewport->mouse_wheel = true;
    return CHARADE_OK;
}

charade_status charade_viewport_set_content(charade_viewport *viewport,
                                        const char *content, size_t len)
{
    if (viewport == NULL || (content == NULL && len != 0u)) return CHARADE_ERR_NULL;
    viewport->content = content;
    viewport->len = len;
    viewport->x_offset = 0u;
    viewport->y_offset = 0u;
    return CHARADE_OK;
}

charade_status charade_viewport_scroll(charade_viewport *viewport, int32_t dx, int32_t dy)
{
    charade_extent extent;
    int64_t x, y;
    uint32_t max_x, max_y;
    if (viewport == NULL) return CHARADE_ERR_NULL;
    extent = charade_text_measure(viewport->content,viewport->len);
    max_x = extent.width > viewport->width ? extent.width-viewport->width : 0u;
    max_y = extent.height > viewport->height ? extent.height-viewport->height : 0u;
    x = (int64_t)viewport->x_offset + dx;
    y = (int64_t)viewport->y_offset + dy;
    viewport->x_offset = x < 0 ? 0u : x > max_x ? max_x : (uint32_t)x;
    viewport->y_offset = y < 0 ? 0u : y > max_y ? max_y : (uint32_t)y;
    return CHARADE_OK;
}

charade_status charade_viewport_goto(charade_viewport *viewport, bool bottom)
{
    charade_extent extent;
    if (viewport == NULL) return CHARADE_ERR_NULL;
    if (!bottom) return charade_viewport_scroll(viewport,0,INT32_MIN);
    extent = charade_text_measure(viewport->content,viewport->len);
    viewport->y_offset = extent.height > viewport->height ? extent.height-viewport->height : 0u;
    return CHARADE_OK;
}

double charade_viewport_percent(const charade_viewport *viewport)
{
    uint32_t lines, max;
    if (viewport == NULL) return 0.0;
    lines = charade_text_measure(viewport->content,viewport->len).height;
    if (lines <= viewport->height) return 1.0;
    max = lines-viewport->height;
    return (double)viewport->y_offset / (double)max;
}

charade_status charade_viewport_update(charade_viewport *viewport, const charade_msg *msg)
{
    if (viewport == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (msg->type == CHARADE_MSG_KEY) {
        if (charade_key_is(msg,CHARADE_KEY_UP,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'k',0u)) return charade_viewport_scroll(viewport,0,-1);
        if (charade_key_is(msg,CHARADE_KEY_DOWN,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'j',0u)) return charade_viewport_scroll(viewport,0,1);
        if (charade_key_is(msg,CHARADE_KEY_LEFT,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'h',0u)) return charade_viewport_scroll(viewport,-1,0);
        if (charade_key_is(msg,CHARADE_KEY_RIGHT,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'l',0u)) return charade_viewport_scroll(viewport,1,0);
        if (charade_key_is(msg,CHARADE_KEY_PGUP,0u,0u)) return charade_viewport_scroll(viewport,0,-(int32_t)viewport->height);
        if (charade_key_is(msg,CHARADE_KEY_PGDN,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,' ',0u)) return charade_viewport_scroll(viewport,0,(int32_t)viewport->height);
        if (charade_key_is(msg,CHARADE_KEY_HOME,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'g',0u)) return charade_viewport_goto(viewport,false);
        if (charade_key_is(msg,CHARADE_KEY_END,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'G',0u)) return charade_viewport_goto(viewport,true);
    } else if (viewport->mouse_wheel && msg->type == CHARADE_MSG_MOUSE &&
               msg->as.mouse.kind == CHARADE_MOUSE_WHEEL) {
        return charade_viewport_scroll(viewport,0,msg->as.mouse.button == 0u ? -3 : 3);
    }
    return CHARADE_OK;
}

charade_status charade_viewport_paint(const charade_viewport *viewport,
                                 charade_paint *canvas, uint32_t x, uint32_t y)
{
    size_t offset = 0u;
    uint32_t line = 0u, row = 0u;
    if (viewport == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    while (line < viewport->y_offset && offset < viewport->len) {
        if (viewport->content[offset++] == '\n') ++line;
    }
    while (row < viewport->height && offset <= viewport->len) {
        size_t end = charade__line_end(viewport->content,viewport->len,offset);
        charade_status status = charade__component_draw_line(canvas,x,y+row,viewport->content+offset,
            end-offset,viewport->x_offset,viewport->width,viewport->style);
        if (status != CHARADE_OK) return status;
        ++row;
        if (end == viewport->len) break;
        offset = end+1u;
    }
    return CHARADE_OK;
}

static bool charade__file_visible(const charade_filepicker *picker,
                                const charade_file_entry *entry)
{
    return entry->hidden ? picker->show_hidden : true;
}

charade_status charade_filepicker_init(charade_filepicker *picker,
                                   const charade_file_entry *entries, size_t count)
{
    size_t i;
    if (picker == NULL || (entries == NULL && count != 0u)) return CHARADE_ERR_NULL;
    memset(picker,0,sizeof(*picker));
    picker->entries = entries;
    picker->count = count;
    picker->height = 10u;
    picker->directory_style = charade_style_fg(charade_style_new(),charade_color_ansi(4u));
    picker->file_style = charade_style_new();
    picker->selected_style = charade_style_attributes(charade_style_new(),CHARADE_ATTR_REVERSE,true);
    for (i = 0u; i < count; ++i) if (charade__file_visible(picker,&entries[i])) { picker->selected = i; break; }
    return CHARADE_OK;
}

charade_status charade_filepicker_update(charade_filepicker *picker, const charade_msg *msg)
{
    size_t next, i;
    if (picker == NULL || msg == NULL) return CHARADE_ERR_NULL;
    if (msg->type != CHARADE_MSG_KEY || picker->count == 0u) return CHARADE_OK;
    if (picker->selected >= picker->count) return CHARADE_ERR_STATE;
    next = picker->selected;
    if (!charade__file_visible(picker,&picker->entries[next])) {
        for (i = 0u; i < picker->count; ++i) {
            if (charade__file_visible(picker,&picker->entries[i])) { next = i; break; }
        }
    }
    if (charade_key_is(msg,CHARADE_KEY_UP,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'k',0u)) {
        size_t candidate = next;
        while (candidate != 0u) {
            --candidate;
            if (charade__file_visible(picker,&picker->entries[candidate])) { next = candidate; break; }
        }
    } else if (charade_key_is(msg,CHARADE_KEY_DOWN,0u,0u) || charade_key_is(msg,CHARADE_KEY_RUNE,'j',0u)) {
        size_t candidate = next;
        while (candidate + 1u < picker->count) {
            ++candidate;
            if (charade__file_visible(picker,&picker->entries[candidate])) { next = candidate; break; }
        }
    } else if (charade_key_is(msg,CHARADE_KEY_HOME,0u,0u)) {
        for (i = 0u; i < picker->count; ++i) {
            if (charade__file_visible(picker,&picker->entries[i])) { next = i; break; }
        }
    } else if (charade_key_is(msg,CHARADE_KEY_END,0u,0u)) {
        for (i = picker->count; i != 0u; --i) {
            if (charade__file_visible(picker,&picker->entries[i-1u])) { next = i-1u; break; }
        }
    } else if (charade_key_is(msg,CHARADE_KEY_ENTER,0u,0u) &&
               charade__file_visible(picker,&picker->entries[next])) {
        picker->activation_requested = true;
    }
    picker->selected = next;
    if (picker->selected < picker->offset) picker->offset = picker->selected;
    if (picker->height != 0u && picker->selected >= picker->offset + picker->height) {
        picker->offset = picker->selected-picker->height+1u;
    }
    return CHARADE_OK;
}

charade_status charade_filepicker_selected(const charade_filepicker *picker,
                                       const charade_file_entry **entry)
{
    if (picker == NULL || entry == NULL) return CHARADE_ERR_NULL;
    if (picker->selected >= picker->count ||
        !charade__file_visible(picker,&picker->entries[picker->selected])) return CHARADE_AGAIN;
    *entry = &picker->entries[picker->selected];
    return CHARADE_OK;
}

charade_status charade_filepicker_paint(const charade_filepicker *picker,
                                   charade_paint *canvas, uint32_t x, uint32_t y)
{
    size_t i;
    uint32_t row = 0u;
    if (picker == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    for (i = picker->offset; i < picker->count && row < picker->height; ++i) {
        const charade_file_entry *entry = &picker->entries[i];
        charade_style style;
        charade_status status;
        if (!charade__file_visible(picker,entry)) continue;
        style = entry->directory ? picker->directory_style : picker->file_style;
        if (i == picker->selected) style = picker->selected_style;
        status = charade_paint_text(canvas,x,y+row,i == picker->selected ? "> " : "  ",2u,style,NULL);
        if (status != CHARADE_OK) return status;
        {
            uint32_t available = charade_paint_width(canvas) > x && charade_paint_width(canvas) - x > 2u
                ? charade_paint_width(canvas)-x-2u : 0u;
            size_t width = charade_text_width(entry->name.data,entry->name.len);
            status = charade__component_text(canvas,x+2u,y+row,entry->name,style,available);
            if (status != CHARADE_OK) return status;
            if (entry->directory && width < available) {
                status = charade_paint_put(canvas,x+2u+(uint32_t)width,y+row,"/",1u,style);
                if (status != CHARADE_OK) return status;
            }
        }
        ++row;
    }
    return CHARADE_OK;
}

#endif
charade_status charade_cursor_view(const charade_cursor *cursor, charade_canvas *canvas,
                               uint32_t x, uint32_t y,
                               const char *grapheme, size_t len)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_cursor_paint(cursor, &paint, x, y, grapheme, len):st;
}

charade_status charade_spinner_view(const charade_spinner *spinner,
                                charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_spinner_paint(spinner, &paint, x, y):st;
}

charade_status charade_progress_view(const charade_progress *progress,
                                 charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_progress_paint(progress, &paint, x, y):st;
}

charade_status charade_paginator_view(const charade_paginator *paginator,
                                  charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_paginator_paint(paginator, &paint, x, y):st;
}

charade_status charade_timer_component_view(const charade_timer_component *timer,
                                        charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_timer_component_paint(timer, &paint, x, y):st;
}

charade_status charade_stopwatch_view(const charade_stopwatch *watch,
                                  charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_stopwatch_paint(watch, &paint, x, y):st;
}

charade_status charade_tabs_view(const charade_tabs *tabs, charade_canvas *canvas,
                             uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_tabs_paint(tabs, &paint, x, y):st;
}

charade_status charade_help_view(const charade_help *help, charade_canvas *canvas,
                             uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_help_paint(help, &paint, x, y):st;
}

charade_status charade_textinput_view(charade_textinput *input, charade_canvas *canvas,
                                  uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_textinput_paint(input, &paint, x, y):st;
}

charade_status charade_textarea_view(charade_textarea *area, charade_canvas *canvas,
                                 uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_textarea_paint(area, &paint, x, y):st;
}

charade_status charade_list_view(charade_list *list, charade_canvas *canvas,
                             uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_list_paint(list, &paint, x, y):st;
}

charade_status charade_table_view(charade_table *table, charade_canvas *canvas,
                              uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_table_paint(table, &paint, x, y):st;
}

charade_status charade_viewport_view(const charade_viewport *viewport,
                                 charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_viewport_paint(viewport, &paint, x, y):st;
}

charade_status charade_filepicker_view(const charade_filepicker *picker,
                                   charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_paint paint;
    charade_status st=charade_paint_init_inline(&paint,canvas);
    return st==CHARADE_OK?charade_filepicker_paint(picker, &paint, x, y):st;
}
#endif
#endif
