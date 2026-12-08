/*
 * charade.h -- styled, message-driven terminal programs in strict C11
 *
 * SPDX-License-Identifier: MIT
 * Version: 0.1.0
 *
 * Define CHARADE_IMPLEMENTATION in exactly one translation unit before including
 * this file. The core uses neither allocation nor hidden global state. All
 * storage, including cells, events, commands, timers and output, is owned by
 * the caller. The optional POSIX and Notcurses adapters live in their own
 * headers and do not affect the portable core.
 */
#ifndef CHARADE_H_INCLUDED
#define CHARADE_H_INCLUDED

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "charade_damage.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CHARADE_VERSION_MAJOR 0
#define CHARADE_VERSION_MINOR 1
#define CHARADE_VERSION_PATCH 0
#define CHARADE_VERSION_STRING "0.1.0"

/* Maximum UTF-8 bytes retained for one displayed grapheme. */
#ifndef CHARADE_CELL_TEXT_CAP
#define CHARADE_CELL_TEXT_CAP 16u
#endif

/* Maximum bytes copied from one bracketed paste into its message. */
#ifndef CHARADE_PASTE_CAP
#define CHARADE_PASTE_CAP 256u
#endif

#if CHARADE_CELL_TEXT_CAP > 255u
#error "CHARADE_CELL_TEXT_CAP must fit charade_cell.len"
#endif

#if CHARADE_CELL_TEXT_CAP < 8u
#error "CHARADE_CELL_TEXT_CAP must hold at least one extended grapheme"
#endif

/** Explicit result codes; production paths never assert. */
typedef enum charade_status {
    CHARADE_OK = 0,
    CHARADE_ERR_NULL,
    CHARADE_ERR_BOUNDS,
    CHARADE_ERR_CAPACITY,
    CHARADE_ERR_INVALID_UTF8,
    CHARADE_ERR_INVALID_ARGUMENT,
    CHARADE_ERR_STATE,
    CHARADE_ERR_UNSUPPORTED,
    CHARADE_ERR_IO,
    CHARADE_AGAIN,
    CHARADE_QUIT
} charade_status;

/** Non-owning immutable byte string; text is UTF-8 unless documented otherwise. */
typedef struct charade_str {
    const char *data;
    size_t len;
} charade_str;

/** Construct a charade_str from a string literal without a runtime strlen. */
#define CHARADE_LITERAL(literal_) { (literal_), sizeof(literal_) - 1u }

/** Bounded output accumulator. len is the required length, even on overflow. */
typedef struct charade_out {
    char *data;
    size_t cap;
    size_t len;
    charade_status error;
} charade_out;

/** Terminal color capability used when lowering styles to SGR sequences. */
typedef enum charade_color_profile {
    CHARADE_PROFILE_MONO = 0,
    CHARADE_PROFILE_ANSI16,
    CHARADE_PROFILE_XTERM256,
    CHARADE_PROFILE_TRUECOLOR
} charade_color_profile;

/** A terminal color: terminal default, ANSI 0-15, indexed 0-255, or sRGB. */
typedef struct charade_color {
    uint8_t kind;
    uint8_t index;
    uint8_t r;
    uint8_t g;
    uint8_t b;
} charade_color;

enum {
    CHARADE_COLOR_DEFAULT = 0,
    CHARADE_COLOR_ANSI = 1,
    CHARADE_COLOR_INDEXED = 2,
    CHARADE_COLOR_RGB = 3
};

/** Character attributes; values are bit flags and may be ORed. */
typedef enum charade_attr {
    CHARADE_ATTR_NONE       = 0u,
    CHARADE_ATTR_BOLD       = 1u << 0,
    CHARADE_ATTR_FAINT      = 1u << 1,
    CHARADE_ATTR_ITALIC     = 1u << 2,
    CHARADE_ATTR_UNDERLINE  = 1u << 3,
    CHARADE_ATTR_BLINK      = 1u << 4,
    CHARADE_ATTR_REVERSE    = 1u << 5,
    CHARADE_ATTR_CONCEAL    = 1u << 6,
    CHARADE_ATTR_STRIKE     = 1u << 7,
    CHARADE_ATTR_OVERLINE   = 1u << 8
} charade_attr;

/** Value-type character style. Copy it freely; it owns no memory. */
typedef struct charade_style {
    charade_color fg;
    charade_color bg;
    charade_color underline_color;
    uint16_t attrs;
} charade_style;

/** Horizontal or vertical alignment within a laid-out block. */
typedef enum charade_align {
    CHARADE_ALIGN_START = 0,
    CHARADE_ALIGN_CENTER,
    CHARADE_ALIGN_END
} charade_align;

/** Line-breaking policy for styled blocks. */
typedef enum charade_wrap {
    CHARADE_WRAP_NONE = 0,
    CHARADE_WRAP_CHAR,
    CHARADE_WRAP_WORD
} charade_wrap;

/** Border glyphs are borrowed UTF-8 strings and must outlive the value. */
typedef struct charade_border {
    charade_str top_left, top, top_right;
    charade_str right, bottom_right, bottom;
    charade_str bottom_left, left;
} charade_border;

/** Built-in border sets. CHARADE_BORDER_NONE emits no border. */
typedef enum charade_border_kind {
    CHARADE_BORDER_NONE = 0,
    CHARADE_BORDER_PLAIN,
    CHARADE_BORDER_ROUNDED,
    CHARADE_BORDER_DOUBLE,
    CHARADE_BORDER_THICK,
    CHARADE_BORDER_ASCII
} charade_border_kind;

/** Lip Gloss-like block layout. Zero dimensions mean automatic sizing. */
typedef struct charade_box_style {
    charade_style text;
    charade_style border_text;
    charade_border border;
    uint16_t width;
    uint16_t height;
    uint16_t max_width;
    uint16_t max_height;
    uint8_t padding[4];   /* top, right, bottom, left */
    uint8_t margin[4];    /* top, right, bottom, left */
    uint8_t border_kind;
    uint8_t align;
    uint8_t valign;
    uint8_t wrap;
} charade_box_style;

/** One terminal cell. width==0 marks the continuation of a wide glyph. */
typedef struct charade_cell {
    char text[CHARADE_CELL_TEXT_CAP];
    charade_style style;
    uint8_t len;
    uint8_t width;
    uint8_t continuation;
    uint8_t reserved;
} charade_cell;

/** Caller-owned two-dimensional cell grid with an explicit row stride. */
typedef struct charade_canvas {
    _Alignas(64) unsigned char alignment_cookie;
    charade_cell *cells;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t backing_width, backing_x; /* horizontal root extent and origin */
    uint32_t backing_y, backing_height;
    charade_damage *damage; /* optional borrowed root map */
} charade_canvas;

/** Rectangle in terminal-cell coordinates. */
typedef struct charade_rect {
    uint32_t x, y, w, h;
} charade_rect;

/** Measured terminal-cell text extent. */
typedef struct charade_extent {
    uint32_t width, height;
} charade_extent;

/** One decoded extended grapheme cluster. */
typedef struct charade_cluster {
    size_t offset;
    size_t len;
    uint32_t first_cp;
    int width;
} charade_cluster;

/** Output sink; write must consume all bytes or return an error. */
typedef charade_status (*charade_write_fn)(void *ctx, const char *data, size_t len);

/** Runtime terminal capabilities. */
typedef struct charade_caps {
    charade_color_profile color;
    bool utf8;
    bool mouse;
    bool bracketed_paste;
    bool alternate_screen;
} charade_caps;

/** DECSCUSR cursor appearance used by the optional real-cursor path. */
typedef enum charade_cursor_shape {
    CHARADE_CURSOR_DEFAULT = 0,
    CHARADE_CURSOR_BLOCK_BLINK = 1,
    CHARADE_CURSOR_BLOCK = 2,
    CHARADE_CURSOR_UNDERLINE_BLINK = 3,
    CHARADE_CURSOR_UNDERLINE = 4,
    CHARADE_CURSOR_BAR_BLINK = 5,
    CHARADE_CURSOR_BAR = 6
} charade_cursor_shape;

/** Double-buffered, allocation-free ANSI screen renderer.
 * Front and presentation metadata are library-maintained. Caller owns disjoint
 * backing arrays and output storage for the screen lifetime. Use invalidate or
 * recover after external terminal changes. Same-thread, exclusive stream. */
typedef struct charade_screen {
    _Alignas(64) unsigned char alignment_cookie;
    charade_canvas front;
    charade_canvas back;
    charade_caps caps;
    charade_write_fn write;
    void *write_ctx;
    char *output;
    size_t output_cap;
    bool front_valid;
    bool retained;
    bool presented_cursor_requested, presented_cursor_visible;
    uint32_t presented_cursor_x, presented_cursor_y;
    uint8_t presented_cursor_shape;
    bool modes_initialized;
    bool stream_uncertain;
    uint64_t frame;
    uint64_t changed_cells;
    uint64_t emitted_bytes;
    uint32_t cursor_x, cursor_y;
    uint8_t cursor_shape;
    bool cursor_requested;
    bool cursor_visible;
} charade_screen;

/** Message categories delivered to a program's update callback. */
typedef enum charade_msg_type {
    CHARADE_MSG_NONE = 0,
    CHARADE_MSG_KEY,
    CHARADE_MSG_RESIZE,
    CHARADE_MSG_MOUSE,
    CHARADE_MSG_PASTE,
    CHARADE_MSG_FOCUS,
    CHARADE_MSG_TICK,
    CHARADE_MSG_USER,
    CHARADE_MSG_QUIT,
    CHARADE_MSG_INTERRUPT
} charade_msg_type;

/** Portable key codes. CHARADE_KEY_RUNE carries a decoded Unicode scalar. */
typedef enum charade_key_code {
    CHARADE_KEY_RUNE = 0,
    CHARADE_KEY_ENTER,
    CHARADE_KEY_TAB,
    CHARADE_KEY_BACKTAB,
    CHARADE_KEY_BACKSPACE,
    CHARADE_KEY_ESCAPE,
    CHARADE_KEY_UP,
    CHARADE_KEY_DOWN,
    CHARADE_KEY_LEFT,
    CHARADE_KEY_RIGHT,
    CHARADE_KEY_HOME,
    CHARADE_KEY_END,
    CHARADE_KEY_INSERT,
    CHARADE_KEY_DELETE,
    CHARADE_KEY_PGUP,
    CHARADE_KEY_PGDN,
    CHARADE_KEY_F1,
    CHARADE_KEY_F2,
    CHARADE_KEY_F3,
    CHARADE_KEY_F4,
    CHARADE_KEY_F5,
    CHARADE_KEY_F6,
    CHARADE_KEY_F7,
    CHARADE_KEY_F8,
    CHARADE_KEY_F9,
    CHARADE_KEY_F10,
    CHARADE_KEY_F11,
    CHARADE_KEY_F12
} charade_key_code;

enum {
    CHARADE_MOD_SHIFT = 1u << 0,
    CHARADE_MOD_ALT   = 1u << 1,
    CHARADE_MOD_CTRL  = 1u << 2
};

/** Mouse event kinds and button identifiers. */
typedef enum charade_mouse_kind {
    CHARADE_MOUSE_PRESS = 0,
    CHARADE_MOUSE_RELEASE,
    CHARADE_MOUSE_MOTION,
    CHARADE_MOUSE_WHEEL
} charade_mouse_kind;

/** Owned-by-value message. Paste bytes beyond CHARADE_PASTE_CAP are truncated. */
typedef struct charade_msg {
    uint16_t type;
    uint16_t flags;
    union {
        struct { uint32_t rune; uint8_t code; uint8_t mods; } key;
        struct { uint32_t width, height; } resize;
        struct { int32_t x, y; uint8_t button; uint8_t kind; uint8_t mods; } mouse;
        struct { size_t len; bool truncated; char bytes[CHARADE_PASTE_CAP]; } paste;
        struct { bool focused; } focus;
        struct { uint64_t id; uint64_t time_ms; } tick;
        struct { uint64_t u64; void *ptr; } user;
    } as;
} charade_msg;

/** Incremental UTF-8, CSI/SS3, SGR-mouse and bracketed-paste decoder. */
typedef struct charade_input_parser {
    unsigned char seq[32];
    size_t seq_len;
    uint8_t expected;
    bool paste;
    bool discard_csi;
    char paste_bytes[CHARADE_PASTE_CAP];
    size_t paste_len;
    bool paste_truncated;
} charade_input_parser;

/** Scheduled one-shot or repeating timer owned by a program. */
typedef struct charade_timer {
    uint64_t id;
    uint64_t deadline_ms;
    uint64_t interval_ms;
    bool active;
    bool periodic;
} charade_timer;

/** A custom command may produce one message without allocating or blocking. */
typedef charade_status (*charade_command_fn)(void *ctx, charade_msg *out);

/** Commands returned by update through a fixed-capacity queue. */
typedef enum charade_cmd_kind {
    CHARADE_CMD_NONE = 0,
    CHARADE_CMD_CUSTOM,
    CHARADE_CMD_QUIT,
    CHARADE_CMD_TICK,
    CHARADE_CMD_EVERY,
    CHARADE_CMD_CANCEL_TIMER
} charade_cmd_kind;

typedef struct charade_cmd {
    uint8_t kind;
    uint64_t id;
    uint64_t duration_ms;
    charade_command_fn fn;
    void *ctx;
} charade_cmd;

typedef struct charade_cmd_queue {
    charade_cmd *items;
    size_t cap;
    size_t len;
} charade_cmd_queue;

struct charade_program;

/** Optional model initialization hook; commands are harvested immediately. */
typedef charade_status (*charade_init_fn)(void *model, charade_cmd_queue *cmds, void *ctx);
/** Bubble Tea-style update: mutate model and append value-type commands. */
typedef charade_status (*charade_update_fn)(void *model, const charade_msg *msg,
                                        charade_cmd_queue *cmds, void *ctx);
/** Draw the current model into the supplied back buffer. */
typedef charade_status (*charade_view_fn)(void *model, charade_canvas *canvas, void *ctx);

/** Platform polling backend. read is called only after poll reports input. */
typedef struct charade_backend {
    void *ctx;
    charade_status (*poll)(void *ctx, int timeout_ms);
    charade_status (*read)(void *ctx, char *data, size_t cap, size_t *len);
    charade_write_fn write;
    uint64_t (*monotonic_ms)(void *ctx);
} charade_backend;

/** All buffers passed to charade_program_init remain application property. */
typedef struct charade_program_config {
    void *model;
    void *ctx;
    charade_init_fn init;
    charade_update_fn update;
    charade_view_fn view;
    charade_backend backend;
    charade_caps caps;
    charade_cell *front_cells;
    charade_cell *back_cells;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    char *output;
    size_t output_cap;
    charade_msg *events;
    size_t event_cap;
    charade_cmd *commands;
    size_t command_cap;
    charade_timer *timers;
    size_t timer_cap;
    char *read_buffer;
    size_t read_cap;
} charade_program_config;

/** Deterministic message loop. External sends are same-thread only. */
/* Optional presentation driver; owns no storage. Called on the loop thread.
 * Render updates and presents a complete frame or retained scene. Shutdown
 * restores backend modes. Both callbacks borrow driver_ctx until retirement. */
typedef charade_status (*charade_program_render_fn)(void *model, void *ctx, void *driver_ctx);
typedef charade_status (*charade_program_shutdown_fn)(void *driver_ctx);
typedef struct charade_program {
    _Alignas(64) unsigned char alignment_cookie;
    charade_screen screen;
    charade_backend backend;
    charade_input_parser input;
    void *model;
    void *ctx;
    charade_init_fn init_fn;
    charade_update_fn update_fn;
    charade_view_fn view_fn;
    charade_program_render_fn render_fn;
    charade_program_shutdown_fn shutdown_fn;
    void *driver_ctx;
    charade_msg *events;
    size_t event_cap;
    size_t event_head;
    size_t event_len;
    charade_cmd *commands;
    size_t command_cap;
    charade_timer *timers;
    size_t timer_cap;
    size_t timer_cursor;
    char *read_buffer;
    size_t read_cap;
    size_t read_offset, read_pending; /* unread bytes in caller read_buffer */
    uint64_t next_timer_id;
    uint64_t escape_deadline_ms;
    uint64_t ticks;
    bool started;
    bool quitting;
    bool dirty;
    charade_status terminal_error;
} charade_program;

/* ---- output ----------------------------------------------------------- */

/** Initialize an output accumulator; data may be NULL when cap is zero. */
void charade_out_init(charade_out *out, char *data, size_t cap);
/** Append bytes without allocation. On overflow, len still records demand. */
charade_status charade_out_write(charade_out *restrict out,
                             const char *restrict data, size_t len);
/** Append one byte without allocation. */
charade_status charade_out_byte(charade_out *out, char byte);
/** Append a printf-formatted fragment using a fixed internal 128-byte buffer. */
charade_status charade_out_format(charade_out *out, const char *fmt, ...);
/** NUL-terminate if spare capacity exists (or truncate on error); successful
 * exact-fit output is a byte span without a terminator. Return first error. */
charade_status charade_out_finish(charade_out *out);

/* ---- UTF-8 and graphemes ---------------------------------------------- */

/** Strictly decode one scalar; rejects overlongs, surrogates and truncation. */
charade_status charade_utf8_decode(const char *data, size_t len,
                               uint32_t *cp, size_t *used);
/** Return terminal width 0, 1 or 2, or -1 for a control scalar. */
int charade_codepoint_width(uint32_t cp);
/** Decode the next common extended grapheme; invalid bytes become U+FFFD. */
charade_status charade_grapheme_next(const char *data, size_t len, size_t offset,
                                 charade_cluster *cluster);
/** Measure the widest line and line count in terminal cells. */
charade_extent charade_text_measure(const char *data, size_t len);
/** Count display columns in one line; control scalars have zero width. */
size_t charade_text_width(const char *data, size_t len);

/* ---- color ------------------------------------------------------------ */

/** Construct the terminal-default color. */
charade_color charade_color_default(void);
/** Construct an ANSI color; index is clamped to 0-15. */
charade_color charade_color_ansi(uint8_t index);
/** Construct an xterm indexed color. */
charade_color charade_color_indexed(uint8_t index);
/** Construct a 24-bit sRGB color. */
charade_color charade_color_rgb(uint8_t r, uint8_t g, uint8_t b);
/** Parse #rgb, #rrggbb, or ansi0-ansi255. */
charade_status charade_color_parse(const char *text, size_t len, charade_color *color);
/** Exact sRGB for an xterm-256 palette entry. */
void charade_xterm256_rgb(uint8_t index, uint8_t *r, uint8_t *g, uint8_t *b);
/** Lower sRGB to the nearest xterm cube/grayscale entry (indices 16-255). */
uint8_t charade_xterm256_from_rgb(uint8_t r, uint8_t g, uint8_t b);
/** Lower sRGB to the nearest ANSI-16 entry using integer RGB distance. */
uint8_t charade_ansi16_from_rgb(uint8_t r, uint8_t g, uint8_t b);
/** Infer a color profile from TERM/COLORTERM values; NULL is permitted. */
charade_color_profile charade_color_profile_detect(const char *term,
                                                const char *colorterm);

/* ---- styles and SGR --------------------------------------------------- */

/** Return an unset/default style. */
charade_style charade_style_new(void);
/** Return a copy with a foreground color. */
charade_style charade_style_fg(charade_style s, charade_color color);
/** Return a copy with a background color. */
charade_style charade_style_bg(charade_style s, charade_color color);
/** Return a copy with an underline color. */
charade_style charade_style_underline_color(charade_style s, charade_color color);
/** Return a copy with attributes enabled or disabled according to enabled. */
charade_style charade_style_attributes(charade_style s, uint16_t attrs, bool enabled);
/** Compare all style fields, including reserved bytes normalized by helpers. */
bool charade_style_equal(charade_style a, charade_style b);
/** Emit a complete reset followed by the requested SGR style. */
charade_status charade_sgr(charade_out *out, charade_style style,
                       charade_color_profile profile);
/** Emit nothing for equal styles, otherwise reset and apply the new style. */
charade_status charade_sgr_transition(charade_out *out, charade_style previous,
                                  charade_style next,
                                  charade_color_profile profile);

/* ---- canvas and layout ------------------------------------------------ */

/** Bind a canvas to caller storage. stride==0 selects width. */
charade_status charade_canvas_init(charade_canvas *canvas, charade_cell *cells,
                               uint32_t width, uint32_t height, uint32_t stride);
/** Attach/detach a root damage map; binding marks the entire root. Existing
 * views must be discarded before rebinding. Map outlives root and all views;
 * same-thread, disjoint backing storage. Direct writes require explicit marks.
 * For screens attach only to retained back canvas; resize detaches. */
charade_status charade_canvas_bind_damage(charade_canvas *canvas, charade_damage *damage);
/** Fill every cell with spaces in a given style. */
charade_status charade_canvas_clear(charade_canvas *canvas, charade_style style);
/** Clear cells to transparent zero values for use in composition layers. */
charade_status charade_canvas_clear_transparent(charade_canvas *canvas);
/** Bind a shared-buffer subview; rect must lie completely within parent.
 * Writes may clear a wide glyph partner just outside the clip. Backing storage
 * must outlive the view; same-thread use only. Initialize before mutation. */
charade_status charade_canvas_window(charade_canvas *window,
                                 const charade_canvas *parent, charade_rect rect);
/** Clone an equal-sized grid, preserving text, style, and continuation cells.
 * Initialized backing storage must be disjoint, except identical descriptors.
 * Source cells must be canonical; clipped wide halves become spaces. */
charade_status charade_canvas_clone(charade_canvas *restrict dst,
                                const charade_canvas *restrict src);
/** Fill a clipped rectangle with one repeated UTF-8 grapheme. */
charade_status charade_canvas_fill(charade_canvas *canvas, charade_rect rect,
                               const char *grapheme, size_t len,
                               charade_style style);
/** Place one UTF-8 grapheme at x,y, clipping at the canvas edge. */
/** Validate a single printable glyph cell (not transparency or continuation).
 * Pair consistency is a separate row-level invariant. */
bool charade_cell_glyph_valid(const charade_cell *cell);
/** Construct one canonical printable cell; empty input means space.
 * Zero-width input returns CHARADE_AGAIN; output unchanged on error.
 * Caller-owned output, input may alias it; no allocation, reentrant. */
charade_status charade_cell_make(charade_cell *out, const char *text, size_t len, charade_style style);
charade_status charade_canvas_put(charade_canvas *canvas, uint32_t x, uint32_t y,
                              const char *grapheme, size_t len,
                              charade_style style);
/** Draw unstyled UTF-8 text with newlines; returns the next x coordinate. */
charade_status charade_canvas_draw_text(charade_canvas *canvas, uint32_t x, uint32_t y,
                                    const char *text, size_t len,
                                    charade_style style, uint32_t *next_x);
/** Copy a source canvas into dst with clipping and wide-glyph repair.
 * Both canvases and backing storage must be initialized, live and disjoint.
 * Nontransparent source glyphs must be canonical; invalid glyphs return an
 * error and may leave partial output. No allocation; same-thread use. */
charade_status charade_canvas_blit(charade_canvas *restrict dst,
                               const charade_canvas *restrict src,
                               uint32_t x, uint32_t y);
/** Return a built-in border descriptor with static-lifetime glyphs. */
charade_border charade_border_get(charade_border_kind kind);
/** Return an empty block style (no border, auto size, word wrap disabled). */
charade_box_style charade_box_style_new(void);
/** Render wrapping, alignment, padding, margin and border into a rectangle. */
charade_status charade_canvas_draw_block(charade_canvas *canvas, charade_rect rect,
                                     const char *text, size_t len,
                                     const charade_box_style *style);
/** Horizontally join canvases with a common vertical alignment. */
charade_status charade_join_horizontal(charade_canvas *dst,
                                   const charade_canvas *sources, size_t count,
                                   charade_align alignment);
/** Vertically join canvases with a common horizontal alignment. */
charade_status charade_join_vertical(charade_canvas *dst,
                                 const charade_canvas *sources, size_t count,
                                 charade_align alignment);

/* ---- ANSI renderer ---------------------------------------------------- */

/** Bind a double-buffered renderer to caller-owned cells and output storage. */
charade_status charade_screen_init(charade_screen *screen, charade_cell *front_cells,
                               charade_cell *back_cells, uint32_t width,
                               uint32_t height, uint32_t stride,
                               char *output, size_t output_cap,
                               charade_caps caps, charade_write_fn write,
                               void *write_ctx);
/** Access the back canvas; drawing must complete before present. */
charade_canvas *charade_screen_canvas(charade_screen *screen);
/** Clear the back canvas and invalidate neither the front nor terminal. */
charade_status charade_screen_begin(charade_screen *screen, charade_style style);
/** Diff and emit the back buffer, then swap front/back on complete success. */
charade_status charade_screen_present(charade_screen *screen);
/** Retained mode keeps back as canonical canvas, front as presented snapshot.
 * Switching mode invalidates front. Full present remains checked. Same-thread. */
charade_status charade_screen_set_retained(charade_screen *screen, bool enabled);
/** Present retained canvas with caller-declared damage. Every modified cell
 * must be marked, including repaired wide partners and direct writes. Marked
 * runs are checked; unmarked cells are trusted unchanged. Dense maps may
 * use full-frame comparison. First frame/resize/invalidation force
 * full validation. Map storage borrowed, disjoint, cleared only on success.
 * Use full present if damage completeness is uncertain. Same-thread only. */
charade_status charade_screen_present_damage(charade_screen *screen, charade_damage *damage);
/** Present with bound retained map if available; otherwise checked full present. */
charade_status charade_screen_present_tracked(charade_screen *screen);
/** Force the next present to perform a full redraw. */
charade_status charade_screen_invalidate(charade_screen *screen);
/** Rebind disjoint caller-owned grids (at least stride*height cells each).
 * Clears both grids; failure leaves screen unchanged. Invalidates old canvas views.
 * Does not change terminal modes. Same-thread only; not during present. */
charade_status charade_screen_resize(charade_screen *screen, charade_cell *front_cells,
                                  size_t front_cap, charade_cell *back_cells,
                                  size_t back_cap, uint32_t width, uint32_t height,
                                  uint32_t stride);
/** Acknowledge an externally reset/replaced terminal stream, with normal modes
 * restored. Required after a sink error; does not perform the reset itself. */
charade_status charade_screen_recover(charade_screen *screen);
/** Request an optional real terminal cursor at a back-buffer cell. */
charade_status charade_screen_set_cursor(charade_screen *screen, uint32_t x, uint32_t y,
                                     bool visible, charade_cursor_shape shape);
/** Restore cursor, color, mouse, paste and alternate-screen modes. */
charade_status charade_screen_shutdown(charade_screen *screen);

/* ---- input ------------------------------------------------------------ */

/** Reset an incremental input parser. */
void charade_input_init(charade_input_parser *parser);
/** Decode bytes into a caller message array. Returns CHARADE_ERR_CAPACITY if full. */
charade_status charade_input_feed(charade_input_parser *parser,
                              const char *data, size_t len,
                              charade_msg *messages, size_t cap, size_t *written);
/** Resumable decoder. Consumes a prefix, writes at most cap messages.
 * CHARADE_AGAIN means retry the remaining bytes after draining messages.
 * No allocation; parser, data, messages and counters must not overlap.
 * All storage caller-owned; same parser must not be used concurrently. */
charade_status charade_input_feed_ex(charade_input_parser *parser,
    const char *data, size_t len, size_t *consumed,
    charade_msg *messages, size_t cap, size_t *written);
/** Resolve a pending standalone Escape key after an ESC-timeout. */
charade_status charade_input_flush(charade_input_parser *parser, charade_msg *message);

/* ---- program ---------------------------------------------------------- */

/** Append a command; no command is silently dropped on overflow. */
charade_status charade_cmd_push(charade_cmd_queue *queue, charade_cmd cmd);
/** Construct a command that requests program termination. */
charade_cmd charade_cmd_quit(void);
/** Construct a one-shot timer command. id==0 allocates a program-local id. */
charade_cmd charade_cmd_tick(uint64_t id, uint64_t delay_ms);
/** Construct a repeating timer command. interval_ms must be nonzero. */
charade_cmd charade_cmd_every(uint64_t id, uint64_t interval_ms);
/** Construct a timer cancellation command. */
charade_cmd charade_cmd_cancel(uint64_t id);
/** Construct a synchronous custom command. */
charade_cmd charade_cmd_custom(charade_command_fn fn, void *ctx);
/** Enqueue a message from the program thread without blocking. */
charade_status charade_program_send(charade_program *program, charade_msg msg);
/** Initialize a program and all fixed-capacity queues. */
charade_status charade_program_init(charade_program *program,
                                const charade_program_config *config);
/** Initialize only the event loop with an external render driver. Inline
 * view/front/back/output fields of config are ignored; all event/timer/read
 * buffers remain caller-owned. Driver must be initialized before this call.
 * Same-thread only. On success use normal send/step/run APIs; legacy resize
 * is rejected. Driver owns resize and must enqueue the resize event. */
charade_status charade_program_init_driven(charade_program *program,
    const charade_program_config *config, charade_program_render_fn render,
    charade_program_shutdown_fn shutdown, void *driver_ctx);

/** Between steps, rebind screen grids and enqueue one resize message.
 * Same contracts as charade_screen_resize; on queue/capacity failure no change.
 * Application/backend detects the physical size and supplies storage. */
charade_status charade_program_resize(charade_program *program, charade_cell *front_cells,
                                   size_t front_cap, charade_cell *back_cells,
                                   size_t back_cap, uint32_t width, uint32_t height,
                                   uint32_t stride);
/** Execute one poll/timer/update/render step; timeout_ms=-1 uses next timer. */
charade_status charade_program_step(charade_program *program, int timeout_ms);
/** Run steps until quit or the first error. */
charade_status charade_program_run(charade_program *program);
/** Request termination after the current update. */
void charade_program_quit(charade_program *program);
/** Cancel a timer by id. Unknown ids are harmless. */
charade_status charade_program_cancel_timer(charade_program *program, uint64_t id);

/** Human-readable static string for a status code. */
const char *charade_status_string(charade_status status);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* CHARADE_H_INCLUDED */

#ifdef CHARADE_IMPLEMENTATION
#ifndef CHARADE_IMPLEMENTATION_ONCE
#define CHARADE_IMPLEMENTATION_ONCE

/* IMPLEMENTATION: output and Unicode */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static charade_status charade__fail(charade_out *out, charade_status error)
{
    if (out->error == CHARADE_OK) out->error = error;
    return error;
}

void charade_out_init(charade_out *out, char *data, size_t cap)
{
    if (out == NULL) return;
    out->data = data;
    out->cap = cap;
    out->len = 0u;
    out->error = (data == NULL && cap != 0u) ? CHARADE_ERR_NULL : CHARADE_OK;
}

charade_status charade_out_write(charade_out *restrict out,
                             const char *restrict data, size_t len)
{
    size_t available;
    if (out == NULL || (data == NULL && len != 0u)) return CHARADE_ERR_NULL;
    if (len > SIZE_MAX - out->len) return charade__fail(out, CHARADE_ERR_CAPACITY);
    if (out->error != CHARADE_OK) {
        out->len += len;
        return out->error;
    }
    available = out->len < out->cap ? out->cap - out->len : 0u;
    if (len > available) {
        if (available != 0u) memcpy(out->data + out->len, data, available);
        out->len += len;
        return charade__fail(out, CHARADE_ERR_CAPACITY);
    }
    if (len != 0u) memcpy(out->data + out->len, data, len);
    out->len += len;
    return CHARADE_OK;
}

charade_status charade_out_byte(charade_out *out, char byte)
{
    return charade_out_write(out, &byte, 1u);
}

charade_status charade_out_format(charade_out *out, const char *fmt, ...)
{
    char local[128];
    va_list ap;
    va_list copy;
    int needed;
    if (out == NULL || fmt == NULL) return CHARADE_ERR_NULL;
    va_start(ap, fmt);
    va_copy(copy, ap);
    needed = vsnprintf(local, sizeof(local), fmt, ap);
    va_end(ap);
    if (needed < 0) {
        va_end(copy);
        return charade__fail(out, CHARADE_ERR_IO);
    }
    if ((size_t)needed < sizeof(local)) {
        va_end(copy);
        return charade_out_write(out, local, (size_t)needed);
    }
    /* Avoid a second, unbounded formatting pass. The caller sees exact demand. */
    va_end(copy);
    if ((size_t)needed > SIZE_MAX - out->len) {
        return charade__fail(out, CHARADE_ERR_CAPACITY);
    }
    out->len += (size_t)needed;
    return charade__fail(out, CHARADE_ERR_CAPACITY);
}

charade_status charade_out_finish(charade_out *out)
{
    size_t at;
    if (out == NULL) return CHARADE_ERR_NULL;
    if (out->cap != 0u && out->data != NULL) {
        /* Successful exact-capacity output is a byte span, not a C string. */
        if (out->len < out->cap || out->error != CHARADE_OK) {
            at = out->len < out->cap ? out->len : out->cap - 1u;
            out->data[at] = '\0';
        }
    }
    return out->error;
}

charade_status charade_utf8_decode(const char *data, size_t len,
                               uint32_t *cp, size_t *used)
{
    const unsigned char *s = (const unsigned char *)data;
    uint32_t value;
    size_t need;
    size_t i;
    if (data == NULL || cp == NULL || used == NULL) return CHARADE_ERR_NULL;
    if (len == 0u) return CHARADE_AGAIN;
    *used = 0u;
    if (s[0] < 0x80u) {
        *cp = s[0];
        *used = 1u;
        return CHARADE_OK;
    }
    if (s[0] >= 0xc2u && s[0] <= 0xdfu) {
        value = s[0] & 0x1fu;
        need = 2u;
    } else if (s[0] >= 0xe0u && s[0] <= 0xefu) {
        value = s[0] & 0x0fu;
        need = 3u;
    } else if (s[0] >= 0xf0u && s[0] <= 0xf4u) {
        value = s[0] & 0x07u;
        need = 4u;
    } else {
        return CHARADE_ERR_INVALID_UTF8;
    }
    if (len < need) return CHARADE_AGAIN;
    for (i = 1u; i < need; ++i) {
        if ((s[i] & 0xc0u) != 0x80u) return CHARADE_ERR_INVALID_UTF8;
        value = (value << 6) | (uint32_t)(s[i] & 0x3fu);
    }
    if ((need == 3u && value < 0x800u) ||
        (need == 4u && value < 0x10000u) ||
        (value >= 0xd800u && value <= 0xdfffu) || value > 0x10ffffu) {
        return CHARADE_ERR_INVALID_UTF8;
    }
    *cp = value;
    *used = need;
    return CHARADE_OK;
}

typedef struct charade__interval {
    uint32_t first;
    uint32_t last;
} charade__interval;

static bool charade__in_table(uint32_t cp, const charade__interval *table, size_t n)
{
    size_t lo = 0u;
    size_t hi = n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        if (cp < table[mid].first) hi = mid;
        else if (cp > table[mid].last) lo = mid + 1u;
        else return true;
    }
    return false;
}

int charade_codepoint_width(uint32_t cp)
{
    static const charade__interval zero[] = {
        {0x0300u,0x036fu},{0x0483u,0x0489u},{0x0591u,0x05bdu},
        {0x05bfu,0x05bfu},{0x05c1u,0x05c2u},{0x05c4u,0x05c5u},
        {0x05c7u,0x05c7u},{0x0610u,0x061au},{0x064bu,0x065fu},
        {0x0670u,0x0670u},{0x06d6u,0x06dcu},{0x06dfu,0x06e4u},
        {0x06e7u,0x06e8u},{0x06eau,0x06edu},{0x0711u,0x0711u},
        {0x0730u,0x074au},{0x07a6u,0x07b0u},{0x07ebu,0x07f3u},
        {0x0816u,0x0819u},{0x081bu,0x0823u},{0x0825u,0x0827u},
        {0x0829u,0x082du},{0x0859u,0x085bu},{0x08d4u,0x08e1u},
        {0x08e3u,0x0902u},{0x093au,0x093au},{0x093cu,0x093cu},
        {0x0941u,0x0948u},{0x094du,0x094du},{0x0951u,0x0957u},
        {0x0962u,0x0963u},{0x0981u,0x0981u},{0x09bcu,0x09bcu},
        {0x09c1u,0x09c4u},{0x09cdu,0x09cdu},{0x09e2u,0x09e3u},
        {0x0a01u,0x0a02u},{0x0a3cu,0x0a3cu},{0x0a41u,0x0a42u},
        {0x0a47u,0x0a48u},{0x0a4bu,0x0a4du},{0x0a51u,0x0a51u},
        {0x0a70u,0x0a71u},{0x0a75u,0x0a75u},{0x0abcu,0x0abcu},
        {0x0ac1u,0x0ac5u},{0x0ac7u,0x0ac8u},{0x0acdu,0x0acdu},
        {0x0ae2u,0x0ae3u},{0x0b01u,0x0b01u},{0x0b3cu,0x0b3cu},
        {0x0b3fu,0x0b3fu},{0x0b41u,0x0b44u},{0x0b4du,0x0b4du},
        {0x0b56u,0x0b56u},{0x0b62u,0x0b63u},{0x0b82u,0x0b82u},
        {0x0bc0u,0x0bc0u},{0x0bcdu,0x0bcdu},{0x0c00u,0x0c00u},
        {0x0c3eu,0x0c40u},{0x0c46u,0x0c48u},{0x0c4au,0x0c4du},
        {0x0c55u,0x0c56u},{0x0c62u,0x0c63u},{0x0c81u,0x0c81u},
        {0x0cbcu,0x0cbcu},{0x0cbfu,0x0cbfu},{0x0cc6u,0x0cc6u},
        {0x0cccu,0x0ccdu},{0x0ce2u,0x0ce3u},{0x0d00u,0x0d01u},
        {0x0d3bu,0x0d3cu},{0x0d41u,0x0d44u},{0x0d4du,0x0d4du},
        {0x0d62u,0x0d63u},{0x0dcau,0x0dcau},{0x0dd2u,0x0dd4u},
        {0x0dd6u,0x0dd6u},{0x0e31u,0x0e31u},{0x0e34u,0x0e3au},
        {0x0e47u,0x0e4eu},{0x0eb1u,0x0eb1u},{0x0eb4u,0x0eb9u},
        {0x0ebbu,0x0ebcu},{0x0ec8u,0x0ecdu},{0x0f18u,0x0f19u},
        {0x0f35u,0x0f35u},{0x0f37u,0x0f37u},{0x0f39u,0x0f39u},
        {0x0f71u,0x0f7eu},{0x0f80u,0x0f84u},{0x0f86u,0x0f87u},
        {0x0f8du,0x0f97u},{0x0f99u,0x0fbcu},{0x0fc6u,0x0fc6u},
        {0x102du,0x1030u},{0x1032u,0x1037u},{0x1039u,0x103au},
        {0x103du,0x103eu},{0x1058u,0x1059u},{0x105eu,0x1060u},
        {0x1071u,0x1074u},{0x1082u,0x1082u},{0x1085u,0x1086u},
        {0x108du,0x108du},{0x109du,0x109du},{0x135du,0x135fu},
        {0x1712u,0x1714u},{0x1732u,0x1734u},{0x1752u,0x1753u},
        {0x1772u,0x1773u},{0x17b4u,0x17b5u},{0x17b7u,0x17bdu},
        {0x17c6u,0x17c6u},{0x17c9u,0x17d3u},{0x17ddu,0x17ddu},
        {0x180bu,0x180eu},{0x1885u,0x1886u},{0x18a9u,0x18a9u},
        {0x1920u,0x1922u},{0x1927u,0x1928u},{0x1932u,0x1932u},
        {0x1939u,0x193bu},{0x1a17u,0x1a18u},{0x1a1bu,0x1a1bu},
        {0x1a56u,0x1a56u},{0x1a58u,0x1a5eu},{0x1a60u,0x1a60u},
        {0x1a62u,0x1a62u},{0x1a65u,0x1a6cu},{0x1a73u,0x1a7cu},
        {0x1a7fu,0x1a7fu},{0x1ab0u,0x1aceu},{0x1b00u,0x1b03u},
        {0x1b34u,0x1b34u},{0x1b36u,0x1b3au},{0x1b3cu,0x1b3cu},
        {0x1b42u,0x1b42u},{0x1b6bu,0x1b73u},{0x1b80u,0x1b81u},
        {0x1ba2u,0x1ba5u},{0x1ba8u,0x1ba9u},{0x1babu,0x1badu},
        {0x1be6u,0x1be6u},{0x1be8u,0x1be9u},{0x1bedu,0x1bedu},
        {0x1befu,0x1bf1u},{0x1c2cu,0x1c33u},{0x1c36u,0x1c37u},
        {0x1cd0u,0x1cd2u},{0x1cd4u,0x1ce0u},{0x1ce2u,0x1ce8u},
        {0x1cedu,0x1cedu},{0x1cf4u,0x1cf4u},{0x1cf8u,0x1cf9u},
        {0x1dc0u,0x1dffu},{0x200bu,0x200fu},{0x202au,0x202eu},
        {0x2060u,0x2064u},{0x2066u,0x206fu},{0x20d0u,0x20f0u},
        {0x2cefu,0x2cf1u},{0x2d7fu,0x2d7fu},{0x2de0u,0x2dffu},
        {0x302au,0x302fu},{0x3099u,0x309au},{0xa66fu,0xa672u},
        {0xa674u,0xa67du},{0xa69eu,0xa69fu},{0xa6f0u,0xa6f1u},
        {0xa802u,0xa802u},{0xa806u,0xa806u},{0xa80bu,0xa80bu},
        {0xa825u,0xa826u},{0xa8c4u,0xa8c5u},{0xa8e0u,0xa8f1u},
        {0xa8ffu,0xa8ffu},{0xa926u,0xa92du},{0xa947u,0xa951u},
        {0xa980u,0xa982u},{0xa9b3u,0xa9b3u},{0xa9b6u,0xa9b9u},
        {0xa9bcu,0xa9bdu},{0xa9e5u,0xa9e5u},{0xaa29u,0xaa2eu},
        {0xaa31u,0xaa32u},{0xaa35u,0xaa36u},{0xaa43u,0xaa43u},
        {0xaa4cu,0xaa4cu},{0xaa7cu,0xaa7cu},{0xaab0u,0xaab0u},
        {0xaab2u,0xaab4u},{0xaab7u,0xaab8u},{0xaabeu,0xaabfu},
        {0xaac1u,0xaac1u},{0xaaecu,0xaaedu},{0xaaf6u,0xaaf6u},
        {0xabe5u,0xabe5u},{0xabe8u,0xabe8u},{0xabedu,0xabedu},
        {0xfb1eu,0xfb1eu},{0xfe00u,0xfe0fu},{0xfe20u,0xfe2fu},
        {0xfeffu,0xfeffu},{0xfff9u,0xfffbu},{0x101fdu,0x101fdu},
        {0x102e0u,0x102e0u},{0x10376u,0x1037au},{0x10a01u,0x10a03u},
        {0x10a05u,0x10a06u},{0x10a0cu,0x10a0fu},{0x10a38u,0x10a3au},
        {0x10a3fu,0x10a3fu},{0x10ae5u,0x10ae6u},{0x11001u,0x11001u},
        {0x11038u,0x11046u},{0x1107fu,0x11081u},{0x110b3u,0x110b6u},
        {0x110b9u,0x110bau},{0x11100u,0x11102u},{0x11127u,0x1112bu},
        {0x1112du,0x11134u},{0x11173u,0x11173u},{0x11180u,0x11181u},
        {0x111b6u,0x111beu},{0x111c9u,0x111ccu},{0x1122fu,0x11231u},
        {0x11234u,0x11234u},{0x11236u,0x11237u},{0x1123eu,0x1123eu},
        {0x112dfu,0x112dfu},{0x112e3u,0x112eau},{0x11300u,0x11301u},
        {0x1133bu,0x1133cu},{0x11340u,0x11340u},{0x11366u,0x1136cu},
        {0x11370u,0x11374u},{0x11438u,0x1143fu},{0x11442u,0x11444u},
        {0x11446u,0x11446u},{0x1145eu,0x1145eu},{0x114b3u,0x114b8u},
        {0x114bau,0x114bau},{0x114bfu,0x114c0u},{0x114c2u,0x114c3u},
        {0x115b2u,0x115b5u},{0x115bcu,0x115bdu},{0x115bfu,0x115c0u},
        {0x115dcu,0x115ddu},{0x11633u,0x1163au},{0x1163du,0x1163du},
        {0x1163fu,0x11640u},{0x116abu,0x116abu},{0x116adu,0x116adu},
        {0x116b0u,0x116b5u},{0x116b7u,0x116b7u},{0x1171du,0x1171fu},
        {0x11722u,0x11725u},{0x11727u,0x1172bu},{0x1182fu,0x11837u},
        {0x11839u,0x1183au},{0x1193bu,0x1193cu},{0x1193eu,0x1193eu},
        {0x11943u,0x11943u},{0x119d4u,0x119d7u},{0x119dau,0x119dbu},
        {0x119e0u,0x119e0u},{0x11a01u,0x11a0au},{0x11a33u,0x11a38u},
        {0x11a3bu,0x11a3eu},{0x11a47u,0x11a47u},{0x11a51u,0x11a56u},
        {0x11a59u,0x11a5bu},{0x11a8au,0x11a96u},{0x11a98u,0x11a99u},
        {0x11c30u,0x11c36u},{0x11c38u,0x11c3du},{0x11c3fu,0x11c3fu},
        {0x11c92u,0x11ca7u},{0x11caau,0x11cb0u},{0x11cb2u,0x11cb3u},
        {0x11cb5u,0x11cb6u},{0x11d31u,0x11d36u},{0x11d3au,0x11d3au},
        {0x11d3cu,0x11d3du},{0x11d3fu,0x11d45u},{0x11d47u,0x11d47u},
        {0x11d90u,0x11d91u},{0x11d95u,0x11d95u},{0x11d97u,0x11d97u},
        {0x11ef3u,0x11ef4u},{0x16af0u,0x16af4u},{0x16b30u,0x16b36u},
        {0x16f4fu,0x16f4fu},{0x16f8fu,0x16f92u},{0x16fe4u,0x16fe4u},
        {0x1bc9du,0x1bc9eu},{0x1bca0u,0x1bcafu},{0x1d167u,0x1d169u},
        {0x1d17bu,0x1d182u},{0x1d185u,0x1d18bu},{0x1d1aau,0x1d1adu},
        {0x1d242u,0x1d244u},{0x1da00u,0x1da36u},{0x1da3bu,0x1da6cu},
        {0x1da75u,0x1da75u},{0x1da84u,0x1da84u},{0x1da9bu,0x1da9fu},
        {0x1daa1u,0x1daafu},{0x1e000u,0x1e006u},{0x1e008u,0x1e018u},
        {0x1e01bu,0x1e021u},{0x1e023u,0x1e024u},{0x1e026u,0x1e02au},
        {0x1e130u,0x1e136u},{0x1e2aeu,0x1e2aeu},{0x1e2ecu,0x1e2efu},
        {0x1e8d0u,0x1e8d6u},{0x1e944u,0x1e94au},{0xe0001u,0xe0001u},
        {0xe0020u,0xe007fu},{0xe0100u,0xe01efu}
    };
    static const charade__interval wide[] = {
        {0x1100u,0x115fu},{0x231au,0x231bu},{0x2329u,0x232au},
        {0x23e9u,0x23ecu},{0x23f0u,0x23f0u},{0x23f3u,0x23f3u},
        {0x25fdu,0x25feu},{0x2614u,0x2615u},{0x2648u,0x2653u},
        {0x267fu,0x267fu},{0x2693u,0x2693u},{0x26a1u,0x26a1u},
        {0x26aau,0x26abu},{0x26bdu,0x26beu},{0x26c4u,0x26c5u},
        {0x26ceu,0x26ceu},{0x26d4u,0x26d4u},{0x26eau,0x26eau},
        {0x26f2u,0x26f3u},{0x26f5u,0x26f5u},{0x26fau,0x26fau},
        {0x26fdu,0x26fdu},{0x2705u,0x2705u},{0x270au,0x270bu},
        {0x2728u,0x2728u},{0x274cu,0x274cu},{0x274eu,0x274eu},
        {0x2753u,0x2755u},{0x2757u,0x2757u},{0x2795u,0x2797u},
        {0x27b0u,0x27b0u},{0x27bfu,0x27bfu},{0x2b1bu,0x2b1cu},
        {0x2b50u,0x2b50u},{0x2b55u,0x2b55u},{0x2e80u,0x2ffdu},
        {0x3000u,0x303eu},{0x3041u,0x33ffu},{0x3400u,0x4dbfu},
        {0x4e00u,0x9fffu},{0xa000u,0xa4cfu},{0xa960u,0xa97fu},
        {0xac00u,0xd7a3u},{0xf900u,0xfaffu},{0xfe10u,0xfe19u},
        {0xfe30u,0xfe6bu},{0xff00u,0xff60u},{0xffe0u,0xffe6u},
        {0x16fe0u,0x16fe4u},{0x17000u,0x187f7u},{0x18800u,0x18cd5u},
        {0x1b000u,0x1b152u},{0x1f004u,0x1f004u},{0x1f0cfu,0x1f0cfu},
        {0x1f18eu,0x1f18eu},{0x1f191u,0x1f19au},{0x1f200u,0x1f202u},
        {0x1f210u,0x1f23bu},{0x1f240u,0x1f248u},{0x1f250u,0x1f251u},
        {0x1f260u,0x1f265u},{0x1f300u,0x1f64fu},{0x1f680u,0x1f6ffu},
        {0x1f900u,0x1f9ffu},{0x1fa70u,0x1faffu},{0x20000u,0x2fffd},
        {0x30000u,0x3fffdu}
    };
    if (cp > 0x10ffffu || (cp >= 0xd800u && cp <= 0xdfffu)) return -1;
    if (cp == 0u || cp < 32u || (cp >= 0x7fu && cp < 0xa0u)) return -1;
    if (cp == 0x061cu || cp == 0x200eu || cp == 0x200fu ||
        (cp >= 0x202au && cp <= 0x202eu) || (cp >= 0x2066u && cp <= 0x2069u)) return -1;
    if (cp <= 0x7eu) return 1;
    if (charade__in_table(cp, zero, sizeof(zero) / sizeof(zero[0]))) return 0;
    if (charade__in_table(cp, wide, sizeof(wide) / sizeof(wide[0]))) return 2;
    return 1;
}

static bool charade__regional_indicator(uint32_t cp)
{
    return cp >= 0x1f1e6u && cp <= 0x1f1ffu;
}

static bool charade__emoji_modifier(uint32_t cp)
{
    return cp >= 0x1f3fbu && cp <= 0x1f3ffu;
}

charade_status charade_grapheme_next(const char *data, size_t len, size_t offset,
                                 charade_cluster *cluster)
{
    charade_status status;
    uint32_t cp;
    size_t used;
    size_t at;
    bool joined = false;
    bool ri_pair = false;
    bool emoji_presentation = false;
    int width;
    if (data == NULL || cluster == NULL) return CHARADE_ERR_NULL;
    if (offset >= len) return CHARADE_AGAIN;
    /* ASCII cannot absorb another ASCII scalar under the current cluster policy.
     * Keep the general scanner at non-ASCII boundaries (combining marks/ZWJ). */
    if ((unsigned char)data[offset] >= 0x20u && (unsigned char)data[offset] <= 0x7eu &&
        (offset + 1u == len || (unsigned char)data[offset + 1u] < 0x80u)) {
        *cluster = (charade_cluster){offset,1u,(unsigned char)data[offset],1};
        return CHARADE_OK;
    }
    at = offset;
    status = charade_utf8_decode(data + at, len - at, &cp, &used);
    if (status != CHARADE_OK) {
        cp = 0xfffdu;
        used = 1u;
    }
    cluster->offset = offset;
    cluster->first_cp = cp;
    at += used;
    width = charade_codepoint_width(cp);
    if (width < 0 || status != CHARADE_OK) {
        cluster->len = used;
        cluster->width = width < 0 ? 0 : 1;
        return CHARADE_OK;
    }
    if (charade__regional_indicator(cp) && at < len) {
        uint32_t next;
        size_t n;
        if (charade_utf8_decode(data + at, len - at, &next, &n) == CHARADE_OK &&
            charade__regional_indicator(next)) {
            at += n;
            ri_pair = true;
        }
    }
    while (at < len) {
        uint32_t next;
        size_t n;
        bool extend;
        if (charade_utf8_decode(data + at, len - at, &next, &n) != CHARADE_OK) break;
        extend = charade_codepoint_width(next) == 0 || charade__emoji_modifier(next);
        if (next == 0xfe0fu) {
            extend = true;
            emoji_presentation = true;
        }
        if (next == 0x200du) {
            uint32_t after;
            size_t m;
            if (at + n < len &&
                charade_utf8_decode(data + at + n, len - at - n, &after, &m) == CHARADE_OK &&
                charade_codepoint_width(after) > 0) {
                at += n + m;
                joined = true;
                continue;
            }
        }
        if (!extend) break;
        at += n;
    }
    cluster->len = at - offset;
    if (joined || ri_pair || emoji_presentation) width = 2;
    cluster->width = width;
    return CHARADE_OK;
}

charade_extent charade_text_measure(const char *data, size_t len)
{
    charade_extent result = {0u, 1u};
    size_t offset = 0u;
    uint32_t line = 0u;
    if (data == NULL && len != 0u) return result;
    while (offset < len) {
        charade_cluster c;
        if (data[offset] == '\n' || data[offset] == '\r') {
            if (line > result.width) result.width = line;
            line = 0u;
            if (result.height != UINT32_MAX) ++result.height;
            if (data[offset++] == '\r' && offset < len && data[offset] == '\n') ++offset;
            continue;
        }
        if (data[offset] == '\t') {
            uint32_t step = 4u - line % 4u;
            line = line > UINT32_MAX - step ? UINT32_MAX : line + step;
            ++offset;
            continue;
        }
        if ((unsigned char)data[offset] >= 0x20u && (unsigned char)data[offset] <= 0x7eu) {
            size_t end = offset + 1u;
            while (end < len && (unsigned char)data[end] >= 0x20u &&
                   (unsigned char)data[end] <= 0x7eu) ++end;
            if (end < len && (unsigned char)data[end] >= 0x80u) --end;
            if (end > offset) {
                size_t n = end - offset;
                line = n > UINT32_MAX - line ? UINT32_MAX : line + (uint32_t)n;
                offset = end;
                continue;
            }
        }
        if (charade_grapheme_next(data, len, offset, &c) != CHARADE_OK) break;
        if (c.width > 0) line = line > UINT32_MAX - (uint32_t)c.width
            ? UINT32_MAX : line + (uint32_t)c.width;
        offset += c.len;
    }
    if (line > result.width) result.width = line;
    if (len == 0u) result.height = 1u;
    return result;
}

size_t charade_text_width(const char *data, size_t len)
{
    charade_extent extent = charade_text_measure(data, len);
    return extent.width;
}

/* IMPLEMENTATION: color and SGR */
charade_color charade_color_default(void)
{
    charade_color c;
    memset(&c, 0, sizeof(c));
    return c;
}

charade_color charade_color_ansi(uint8_t index)
{
    charade_color c = charade_color_default();
    c.kind = CHARADE_COLOR_ANSI;
    c.index = index > 15u ? 15u : index;
    return c;
}

charade_color charade_color_indexed(uint8_t index)
{
    charade_color c = charade_color_default();
    c.kind = CHARADE_COLOR_INDEXED;
    c.index = index;
    return c;
}

charade_color charade_color_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    charade_color c = charade_color_default();
    c.kind = CHARADE_COLOR_RGB;
    c.r = r;
    c.g = g;
    c.b = b;
    return c;
}

static int charade__hex(uint8_t c)
{
    if (c >= (uint8_t)'0' && c <= (uint8_t)'9') return (int)(c - (uint8_t)'0');
    if (c >= (uint8_t)'a' && c <= (uint8_t)'f') return (int)(c - (uint8_t)'a') + 10;
    if (c >= (uint8_t)'A' && c <= (uint8_t)'F') return (int)(c - (uint8_t)'A') + 10;
    return -1;
}

charade_status charade_color_parse(const char *text, size_t len, charade_color *color)
{
    size_t i;
    unsigned value = 0u;
    if (text == NULL || color == NULL) return CHARADE_ERR_NULL;
    if (len == 4u && text[0] == '#') {
        int r = charade__hex((uint8_t)text[1]);
        int g = charade__hex((uint8_t)text[2]);
        int b = charade__hex((uint8_t)text[3]);
        if (r < 0 || g < 0 || b < 0) return CHARADE_ERR_INVALID_ARGUMENT;
        *color = charade_color_rgb((uint8_t)(r * 17), (uint8_t)(g * 17),
                                 (uint8_t)(b * 17));
        return CHARADE_OK;
    }
    if (len == 7u && text[0] == '#') {
        int v[6];
        for (i = 0u; i < 6u; ++i) {
            v[i] = charade__hex((uint8_t)text[i + 1u]);
            if (v[i] < 0) return CHARADE_ERR_INVALID_ARGUMENT;
        }
        *color = charade_color_rgb((uint8_t)(v[0] * 16 + v[1]),
                                 (uint8_t)(v[2] * 16 + v[3]),
                                 (uint8_t)(v[4] * 16 + v[5]));
        return CHARADE_OK;
    }
    if (len >= 5u && len <= 7u && memcmp(text, "ansi", 4u) == 0) {
        for (i = 4u; i < len; ++i) {
            if (text[i] < '0' || text[i] > '9') return CHARADE_ERR_INVALID_ARGUMENT;
            value = value * 10u + (unsigned)(text[i] - '0');
            if (value > 255u) return CHARADE_ERR_INVALID_ARGUMENT;
        }
        *color = charade_color_indexed((uint8_t)value);
        return CHARADE_OK;
    }
    return CHARADE_ERR_INVALID_ARGUMENT;
}

void charade_xterm256_rgb(uint8_t index, uint8_t *r, uint8_t *g, uint8_t *b)
{
    static const uint8_t base[16][3] = {
        {0,0,0},{128,0,0},{0,128,0},{128,128,0},
        {0,0,128},{128,0,128},{0,128,128},{192,192,192},
        {128,128,128},{255,0,0},{0,255,0},{255,255,0},
        {0,0,255},{255,0,255},{0,255,255},{255,255,255}
    };
    static const uint8_t levels[6] = {0u,95u,135u,175u,215u,255u};
    unsigned ri;
    unsigned gi;
    unsigned bi;
    unsigned gray;
    if (r == NULL || g == NULL || b == NULL) return;
    if (index < 16u) {
        *r = base[index][0]; *g = base[index][1]; *b = base[index][2];
    } else if (index < 232u) {
        unsigned n = (unsigned)index - 16u;
        ri = n / 36u;
        gi = (n / 6u) % 6u;
        bi = n % 6u;
        *r = levels[ri]; *g = levels[gi]; *b = levels[bi];
    } else {
        gray = 8u + 10u * ((unsigned)index - 232u);
        *r = (uint8_t)gray; *g = (uint8_t)gray; *b = (uint8_t)gray;
    }
}

static uint32_t charade__distance(uint8_t r, uint8_t g, uint8_t b,
                                uint8_t pr, uint8_t pg, uint8_t pb)
{
    int32_t dr = (int32_t)r - (int32_t)pr;
    int32_t dg = (int32_t)g - (int32_t)pg;
    int32_t db = (int32_t)b - (int32_t)pb;
    return (uint32_t)(dr * dr + dg * dg + db * db);
}

static uint8_t charade__nearest_level(uint8_t value)
{
    static const uint8_t levels[6] = {0u,95u,135u,175u,215u,255u};
    uint8_t best = 0u;
    unsigned distance = 256u;
    uint8_t i;
    for (i = 0u; i < 6u; ++i) {
        unsigned d = value > levels[i] ? (unsigned)(value - levels[i])
                                       : (unsigned)(levels[i] - value);
        if (d < distance) { distance = d; best = i; }
    }
    return best;
}

uint8_t charade_xterm256_from_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    static const uint8_t levels[6] = {0u,95u,135u,175u,215u,255u};
    uint8_t ri = charade__nearest_level(r);
    uint8_t gi = charade__nearest_level(g);
    uint8_t bi = charade__nearest_level(b);
    uint32_t cube_distance = charade__distance(r,g,b,levels[ri],levels[gi],levels[bi]);
    unsigned average = ((unsigned)r + (unsigned)g + (unsigned)b) / 3u;
    unsigned gray_index = average < 8u ? 0u : (average - 8u) / 10u;
    unsigned gray;
    uint32_t gray_distance;
    if (gray_index > 23u) gray_index = 23u;
    gray = 8u + 10u * gray_index;
    gray_distance = charade__distance(r,g,b,(uint8_t)gray,(uint8_t)gray,(uint8_t)gray);
    if (gray_distance < cube_distance) return (uint8_t)(232u + gray_index);
    return (uint8_t)(16u + 36u * ri + 6u * gi + bi);
}

uint8_t charade_ansi16_from_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t best = 0u;
    uint32_t best_distance = UINT32_MAX;
    uint8_t i;
    for (i = 0u; i < 16u; ++i) {
        uint8_t pr, pg, pb;
        uint32_t d;
        charade_xterm256_rgb(i, &pr, &pg, &pb);
        d = charade__distance(r,g,b,pr,pg,pb);
        if (d < best_distance) { best_distance = d; best = i; }
    }
    return best;
}

charade_color_profile charade_color_profile_detect(const char *term,
                                                const char *colorterm)
{
    if (colorterm != NULL &&
        (strstr(colorterm, "truecolor") != NULL || strstr(colorterm, "24bit") != NULL)) {
        return CHARADE_PROFILE_TRUECOLOR;
    }
    if (term != NULL) {
        if (strstr(term, "256color") != NULL) return CHARADE_PROFILE_XTERM256;
        if (strstr(term, "dumb") != NULL || strstr(term, "mono") != NULL) {
            return CHARADE_PROFILE_MONO;
        }
    }
    return CHARADE_PROFILE_ANSI16;
}

charade_style charade_style_new(void)
{
    charade_style s;
    memset(&s, 0, sizeof(s));
    return s;
}

charade_style charade_style_fg(charade_style s, charade_color color)
{
    s.fg = color;
    return s;
}

charade_style charade_style_bg(charade_style s, charade_color color)
{
    s.bg = color;
    return s;
}

charade_style charade_style_underline_color(charade_style s, charade_color color)
{
    s.underline_color = color;
    return s;
}

charade_style charade_style_attributes(charade_style s, uint16_t attrs, bool enabled)
{
    if (enabled) s.attrs = (uint16_t)(s.attrs | attrs);
    else s.attrs = (uint16_t)(s.attrs & (uint16_t)~attrs);
    return s;
}

static bool charade__color_equal(charade_color a, charade_color b)
{
    return a.kind == b.kind && a.index == b.index && a.r == b.r &&
           a.g == b.g && a.b == b.b;
}

bool charade_style_equal(charade_style a, charade_style b)
{
    return a.attrs == b.attrs && charade__color_equal(a.fg,b.fg) &&
           charade__color_equal(a.bg,b.bg) &&
           charade__color_equal(a.underline_color,b.underline_color);
}

static charade_status charade__sgr_color(charade_out *out, charade_color color,
                                     bool background, bool underline,
                                     charade_color_profile profile)
{
    unsigned selector = underline ? 58u : (background ? 48u : 38u);
    unsigned default_selector = underline ? 59u : (background ? 49u : 39u);
    if (profile == CHARADE_PROFILE_MONO) return CHARADE_OK;
    if (color.kind == CHARADE_COLOR_DEFAULT) {
        return charade_out_format(out, "\033[%um", default_selector);
    }
    if (color.kind == CHARADE_COLOR_ANSI ||
        (color.kind == CHARADE_COLOR_INDEXED && color.index < 16u &&
         profile == CHARADE_PROFILE_ANSI16)) {
        unsigned index = color.index & 15u;
        unsigned code;
        if (underline) return charade_out_format(out, "\033[58;5;%um", index);
        if (index < 8u) code = (background ? 40u : 30u) + index;
        else code = (background ? 100u : 90u) + (index - 8u);
        return charade_out_format(out, "\033[%um", code);
    }
    if (color.kind == CHARADE_COLOR_INDEXED && profile == CHARADE_PROFILE_ANSI16) {
        charade_xterm256_rgb(color.index,&color.r,&color.g,&color.b);
        color.kind = CHARADE_COLOR_RGB;
    }
    if (color.kind == CHARADE_COLOR_INDEXED) {
        return charade_out_format(out, "\033[%u;5;%um", selector,
                                (unsigned)color.index);
    }
    if (color.kind == CHARADE_COLOR_RGB) {
        uint8_t r = color.r, g = color.g, b = color.b;
        if (profile == CHARADE_PROFILE_ANSI16) {
            unsigned index = charade_ansi16_from_rgb(r,g,b);
            unsigned code = index < 8u ? (background ? 40u : 30u) + index
                                       : (background ? 100u : 90u) + index - 8u;
            if (underline) return charade_out_format(out, "\033[58;5;%um", index);
            return charade_out_format(out, "\033[%um", code);
        }
        if (profile == CHARADE_PROFILE_XTERM256) {
            return charade_out_format(out, "\033[%u;5;%um", selector,
                                    charade_xterm256_from_rgb(r,g,b));
        }
        return charade_out_format(out, "\033[%u;2;%u;%u;%um", selector,
                                (unsigned)r, (unsigned)g, (unsigned)b);
    }
    return CHARADE_ERR_INVALID_ARGUMENT;
}

charade_status charade_sgr(charade_out *out, charade_style style,
                       charade_color_profile profile)
{
    static const uint16_t attrs[9] = {
        CHARADE_ATTR_BOLD,CHARADE_ATTR_FAINT,CHARADE_ATTR_ITALIC,
        CHARADE_ATTR_UNDERLINE,CHARADE_ATTR_BLINK,CHARADE_ATTR_REVERSE,
        CHARADE_ATTR_CONCEAL,CHARADE_ATTR_STRIKE,CHARADE_ATTR_OVERLINE
    };
    static const unsigned codes[9] = {1u,2u,3u,4u,5u,7u,8u,9u,53u};
    size_t i;
    charade_status status;
    if (out == NULL) return CHARADE_ERR_NULL;
    status = charade_out_write(out, "\033[0m", 4u);
    for (i = 0u; i < 9u && status == CHARADE_OK; ++i) {
        if ((style.attrs & attrs[i]) != 0u) {
            status = charade_out_format(out, "\033[%um", codes[i]);
        }
    }
    if (status == CHARADE_OK) status = charade__sgr_color(out,style.fg,false,false,profile);
    if (status == CHARADE_OK) status = charade__sgr_color(out,style.bg,true,false,profile);
    if (status == CHARADE_OK && (style.attrs & CHARADE_ATTR_UNDERLINE) != 0u) {
        status = charade__sgr_color(out,style.underline_color,false,true,profile);
    }
    return status;
}

charade_status charade_sgr_transition(charade_out *out, charade_style previous,
                                  charade_style next,
                                  charade_color_profile profile)
{
    if (charade_style_equal(previous,next)) return CHARADE_OK;
    return charade_sgr(out,next,profile);
}

/* IMPLEMENTATION: canvas and layout */
static void charade__cell_space(charade_cell *cell, charade_style style)
{
    memset(cell, 0, sizeof(*cell));
    cell->text[0] = ' ';
    cell->len = 1u;
    cell->width = 1u;
    cell->style = style;
}

charade_status charade_canvas_init(charade_canvas *canvas, charade_cell *cells,
                               uint32_t width, uint32_t height, uint32_t stride)
{
    if (canvas == NULL || (cells == NULL && width != 0u && height != 0u)) {
        return CHARADE_ERR_NULL;
    }
    if (stride == 0u) stride = width;
    if (stride < width) return CHARADE_ERR_INVALID_ARGUMENT;
    if (height != 0u && (size_t)stride > SIZE_MAX / sizeof(charade_cell) / (size_t)height) {
        return CHARADE_ERR_CAPACITY;
    }
    canvas->cells = cells;
    canvas->width = width;
    canvas->height = height;
    canvas->stride = stride;
    canvas->backing_width = width;
    canvas->backing_x = 0u;
    canvas->backing_y = 0u; canvas->backing_height = height; canvas->damage = NULL;
    return CHARADE_OK;
}

charade_status charade_canvas_bind_damage(charade_canvas *canvas,charade_damage *damage)
{
    if (!canvas) return CHARADE_ERR_NULL;
    if (canvas->backing_x || canvas->backing_y || canvas->width!=canvas->backing_width ||
        canvas->height!=canvas->backing_height) return CHARADE_ERR_INVALID_ARGUMENT;
    if (damage && (damage->width!=canvas->width || damage->height!=canvas->height))
        return CHARADE_ERR_INVALID_ARGUMENT;
    canvas->damage=damage;
    if (damage) (void)charade_damage_mark(damage,0,0,canvas->width,canvas->height);
    return CHARADE_OK;
}

static void charade__mark_canvas(charade_canvas *c,uint32_t x,uint32_t y,uint32_t w,uint32_t h)
{
    if (c->damage) (void)charade_damage_mark_wide(c->damage,c->backing_x+x,c->backing_y+y,w,h);
}

static void charade__repair_boundary(charade_canvas *canvas, charade_cell *row)
{
    uint32_t last = canvas->width - 1u;
    if (canvas->backing_x != 0u && row[0].continuation)
        charade__cell_space(row - 1, row[-1].style);
    if (canvas->backing_x + canvas->width < canvas->backing_width && row[last].width == 2u)
        charade__cell_space(&row[last + 1u],row[last + 1u].style);
}

/* Seed a short canonical pattern, then expand it with nonoverlapping copies.
 * Each memcpy's source has already been initialized, including the tail. */
static void charade__repeat_cells(charade_cell *dst, uint32_t n,
                                  const charade_cell *pattern, uint32_t period)
{
    uint32_t done = n < period ? n : period;
    if (done == 0u) return;
    memcpy(dst,pattern,(size_t)done*sizeof(*dst));
    while (done < n) {
        uint32_t add = n-done < done ? n-done : done;
        memcpy(dst+done,dst,(size_t)add*sizeof(*dst));
        done += add;
    }
}

charade_status charade_canvas_clear(charade_canvas *canvas, charade_style style)
{
    uint32_t y;
    if (canvas == NULL) return CHARADE_ERR_NULL;
    if (canvas->cells == NULL && canvas->width != 0u && canvas->height != 0u) {
        return CHARADE_ERR_NULL;
    }
    if (canvas->width == 0u) return CHARADE_OK;
    charade_cell blank;
    charade__cell_space(&blank,style);
    for (y = 0u; y < canvas->height; ++y) {
        charade_cell *row = canvas->cells + (size_t)y * canvas->stride;
        charade__repair_boundary(canvas,row);
        charade__repeat_cells(row,canvas->width,&blank,1u);
    }
    charade__mark_canvas(canvas,0,0,canvas->width,canvas->height);
    return CHARADE_OK;
}

charade_status charade_canvas_clear_transparent(charade_canvas *canvas)
{
    uint32_t y;
    if (canvas == NULL) return CHARADE_ERR_NULL;
    if (canvas->cells == NULL && canvas->width != 0u && canvas->height != 0u) {
        return CHARADE_ERR_NULL;
    }
    if (canvas->width == 0u) return CHARADE_OK;
    for (y = 0u; y < canvas->height; ++y) {
        charade_cell *row = canvas->cells + (size_t)y * canvas->stride;
        charade__repair_boundary(canvas,row);
        memset(row,0,(size_t)canvas->width * sizeof(*row));
    }
    charade__mark_canvas(canvas,0,0,canvas->width,canvas->height);
    return CHARADE_OK;
}

charade_status charade_canvas_window(charade_canvas *window,
                                 const charade_canvas *parent, charade_rect rect)
{
    charade_cell *cells = NULL;
    if (window == NULL || parent == NULL) return CHARADE_ERR_NULL;
    if (rect.x > parent->width || rect.y > parent->height ||
        rect.w > parent->width - rect.x || rect.h > parent->height - rect.y) {
        return CHARADE_ERR_BOUNDS;
    }
    if (parent->cells == NULL && rect.w != 0u && rect.h != 0u) return CHARADE_ERR_NULL;
    if (rect.w != 0u && rect.h != 0u) {
        cells = parent->cells + (size_t)rect.y * parent->stride + rect.x;
    }
    {
        uint32_t backing_x = parent->backing_x + rect.x;
        uint32_t backing_width = parent->backing_width;
        uint32_t backing_y=parent->backing_y+rect.y, backing_height=parent->backing_height;
        charade_damage *damage=parent->damage;
        charade_status status = charade_canvas_init(window,cells,rect.w,rect.h,parent->stride);
        if (status == CHARADE_OK) {
            window->backing_x = backing_x;
            window->backing_width = backing_width;
            window->backing_y=backing_y; window->backing_height=backing_height; window->damage=damage;
        }
        return status;
    }
}

charade_status charade_canvas_clone(charade_canvas *restrict dst,
                                const charade_canvas *restrict src)
{
    uint32_t y;
    if (dst == NULL || src == NULL) return CHARADE_ERR_NULL;
    if (dst == src) return CHARADE_OK;
    if (dst->width != src->width || dst->height != src->height) {
        return CHARADE_ERR_INVALID_ARGUMENT;
    }
    if ((dst->cells == NULL || src->cells == NULL) &&
        dst->width != 0u && dst->height != 0u) return CHARADE_ERR_NULL;
    if (dst->cells == src->cells && dst->width != 0u && dst->height != 0u) {
        return CHARADE_ERR_INVALID_ARGUMENT;
    }
    if (src->width == 0u) return CHARADE_OK;
    for (y = 0u; y < src->height; ++y) {
        const charade_cell *from = src->cells + (size_t)y * src->stride;
        charade_cell *to = dst->cells + (size_t)y * dst->stride;
        charade__repair_boundary(dst,to);
        memcpy(to,from,(size_t)src->width * sizeof(*to));
        if (to[0].continuation) charade__cell_space(&to[0],to[0].style);
        if (to[src->width - 1u].width == 2u)
            charade__cell_space(&to[src->width - 1u],to[src->width - 1u].style);
    }
    charade__mark_canvas(dst,0,0,dst->width,dst->height);
    return CHARADE_OK;
}

/* Construct a canonical cell from a cluster already scanned by this library.
 * A malformed leading byte is represented by U+FFFD, never copied verbatim. */
static charade_status charade__make_cell(charade_cell *out, const char *text,
                                     const charade_cluster *c, charade_style style)
{
    size_t len = c->len;
    if (len > CHARADE_CELL_TEXT_CAP) return CHARADE_ERR_CAPACITY;
    if (c->width <= 0) return CHARADE_AGAIN;
    if (c->first_cp == 0xfffdu) {
        uint32_t cp; size_t used;
        if (charade_utf8_decode(text,len,&cp,&used) != CHARADE_OK) {
            text = "\xef\xbf\xbd"; len = 3u;
        }
    }
    memset(out,0,sizeof(*out));
    memcpy(out->text,text,len);
    out->len = (uint8_t)len;
    out->width = (uint8_t)(c->width > 2 ? 2 : c->width);
    out->style = style;
    return CHARADE_OK;
}

charade_status charade_cell_make(charade_cell *out, const char *text, size_t len, charade_style style)
{
    charade_cluster c; charade_cell v; charade_status st;
    if (!out || (!text && len)) return CHARADE_ERR_NULL;
    if (!len) {text=" ";len=1;}
    if (len>CHARADE_CELL_TEXT_CAP) return CHARADE_ERR_CAPACITY;
    st=charade_grapheme_next(text,len,0,&c);
    if (st!=CHARADE_OK) return st;
    if (c.len!=len) return CHARADE_ERR_INVALID_ARGUMENT;
    st=charade__make_cell(&v,text,&c,style);
    if (st==CHARADE_OK) *out=v;
    return st;
}

static void charade__repair_cell(charade_canvas *canvas, uint32_t x, uint32_t y,
                               charade_style style)
{
    charade_cell *row = canvas->cells + (size_t)y * canvas->stride;
    if (row[x].continuation && canvas->backing_x + x != 0u) {
        charade__cell_space(row + x - 1,style);
    } else if (row[x].width == 2u && canvas->backing_x + x + 1u < canvas->backing_width) {
        charade__cell_space(&row[x + 1u],style);
    }
}

/* Internal primitive: canonical, nonaliasing source; destination is in bounds. */
static void charade__put_cell(charade_canvas *canvas, uint32_t x, uint32_t y,
                             const charade_cell *src)
{
    charade_cell *cell = canvas->cells + (size_t)y * canvas->stride + x;
    if (src->width == 2u && x + 1u >= canvas->width) return;
    charade__repair_cell(canvas,x,y,src->style);
    if (src->width == 2u) charade__repair_cell(canvas,x+1u,y,src->style);
    *cell = *src;
    if (src->width == 2u) {
        charade__cell_space(cell+1,src->style);
        cell[1].len = 0u;
        cell[1].width = 0u;
        cell[1].continuation = 1u;
    }
}

/* Shared checked boundary for public mutable cell storage. */
static bool charade__glyph_valid(const charade_cell *c)
{
    charade_cluster cluster;
    size_t at = 0;
#if CHARADE_CELL_TEXT_CAP < 255u
    if (c->len > CHARADE_CELL_TEXT_CAP) return false;
#endif
    if (c->continuation || c->len == 0u || c->width < 1u || c->width > 2u) return false;
    if (c->len == 1u && c->width == 1u &&
        (unsigned char)c->text[0] >= 0x20u && (unsigned char)c->text[0] <= 0x7eu) return true;
    while (at < c->len) {
        uint32_t cp; size_t used;
        if (charade_utf8_decode(c->text+at,c->len-at,&cp,&used) != CHARADE_OK ||
            charade_codepoint_width(cp) < 0) return false;
        at += used;
    }
    return charade_grapheme_next(c->text,c->len,0,&cluster) == CHARADE_OK &&
           cluster.len == c->len && cluster.width == c->width;
}

bool charade_cell_glyph_valid(const charade_cell *cell)
{ return cell && charade__glyph_valid(cell); }

charade_status charade_canvas_fill(charade_canvas *canvas, charade_rect rect,
                               const char *grapheme, size_t len, charade_style style)
{
    uint32_t x0, y0, x1, y1, y;
    uint64_t end;
    charade_cluster cluster;
    charade_cell cell, blank, cont;
    charade_status status;
    if (canvas == NULL || (grapheme == NULL && len != 0u)) return CHARADE_ERR_NULL;
    if (len == 0u) { grapheme = " "; len = 1u; }
    if (len > CHARADE_CELL_TEXT_CAP) return CHARADE_ERR_CAPACITY;
    if (charade_grapheme_next(grapheme,len,0u,&cluster) != CHARADE_OK || cluster.len != len)
        return CHARADE_ERR_INVALID_ARGUMENT;
    status = charade__make_cell(&cell,grapheme,&cluster,style);
    if (status == CHARADE_AGAIN) return CHARADE_OK;
    if (status != CHARADE_OK) return status;
    x0 = rect.x < canvas->width ? rect.x : canvas->width;
    y0 = rect.y < canvas->height ? rect.y : canvas->height;
    end = (uint64_t)rect.x + rect.w;
    x1 = end > canvas->width ? canvas->width : (uint32_t)end;
    end = (uint64_t)rect.y + rect.h;
    y1 = end > canvas->height ? canvas->height : (uint32_t)end;
    if (x0 == x1 || y0 == y1) return CHARADE_OK;
    charade__mark_canvas(canvas,x0,y0,x1-x0,y1-y0);
    charade__cell_space(&blank,style);
    cont = blank; cont.len = 0u; cont.width = 0u; cont.continuation = 1u;
    for (y = y0; y < y1; ++y) {
        charade_cell *row = canvas->cells + (size_t)y * canvas->stride;
        /* Only overwritten interval endpoints can have partners outside it. */
        charade__repair_cell(canvas,x0,y,style);
        if (x1-1u != x0) charade__repair_cell(canvas,x1-1u,y,style);
        if (cell.width == 1u) {
            charade__repeat_cells(row+x0,x1-x0,&cell,1u);
        } else {
            charade_cell pair[2] = {cell,cont};
            uint32_t even = (x1-x0)&~UINT32_C(1);
            charade__repeat_cells(row+x0,even,pair,2u);
            if (even != x1-x0) row[x1-1u] = blank;
        }
    }
    return CHARADE_OK;
}

charade_status charade_canvas_put(charade_canvas *canvas, uint32_t x, uint32_t y,
                              const char *grapheme, size_t len, charade_style style)
{
    charade_cluster cluster;
    charade_cell cell;
    charade_status status;
    if (canvas == NULL || (grapheme == NULL && len != 0u)) return CHARADE_ERR_NULL;
    if (x >= canvas->width || y >= canvas->height) return CHARADE_OK;
    if (len == 0u) { grapheme = " "; len = 1u; }
    if (len > CHARADE_CELL_TEXT_CAP) return CHARADE_ERR_CAPACITY;
    if (charade_grapheme_next(grapheme,len,0u,&cluster) != CHARADE_OK) return CHARADE_ERR_INVALID_UTF8;
    if (cluster.len != len) return CHARADE_ERR_INVALID_ARGUMENT;
    status = charade__make_cell(&cell,grapheme,&cluster,style);
    if (status == CHARADE_AGAIN) return CHARADE_OK;
    if (status != CHARADE_OK) return status;
    if (cell.width!=2u || x+1u<canvas->width) charade__mark_canvas(canvas,x,y,cell.width,1u);
    charade__put_cell(canvas,x,y,&cell);
    return CHARADE_OK;
}

/* Mark the written portion of a text line, including repaired neighbours. */
static void charade__mark_text_line(charade_canvas *canvas,uint32_t origin,uint32_t x,uint32_t y)
{
    if (canvas->damage && origin<canvas->width && x>origin && y<canvas->height) {
        uint32_t end=x<canvas->width?x:canvas->width;
        charade__mark_canvas(canvas,origin,y,end-origin,1u);
    }
}

charade_status charade_canvas_draw_text(charade_canvas *canvas, uint32_t x, uint32_t y,
                                    const char *text, size_t len,
                                    charade_style style, uint32_t *next_x)
{
    size_t offset = 0u;
    uint32_t origin = x;
    charade_status status=CHARADE_OK;
    if (canvas == NULL || (text == NULL && len != 0u)) return CHARADE_ERR_NULL;
    while (offset < len && y < canvas->height) {
        charade_cluster c;
        if (text[offset] == '\r' || text[offset] == '\n') {
            if (text[offset++] == '\r' && offset < len && text[offset] == '\n') ++offset;
            charade__mark_text_line(canvas,origin,x,y);
            ++y;
            x = origin;
            continue;
        }
        if (text[offset] == '\t') {
            uint32_t count = 4u - ((x - origin) % 4u);
            charade_cell blank;
            charade__cell_space(&blank,style);
            while (count-- != 0u) {
                if (x<canvas->width) charade__put_cell(canvas,x,y,&blank);
                if (x < UINT32_MAX) ++x;
            }
            ++offset;
            continue;
        }
        status = charade_grapheme_next(text,len,offset,&c);
        if (status != CHARADE_OK) break;
        if (c.width > 0) {
            if (x < canvas->width) {
                charade_cell cell;
                status = charade__make_cell(&cell,text+offset,&c,style);
                if (status != CHARADE_OK) break;
                charade__put_cell(canvas,x,y,&cell);
            }
            if (x <= UINT32_MAX - (uint32_t)c.width) x += (uint32_t)c.width;
        }
        offset += c.len;
    }
    charade__mark_text_line(canvas,origin,x,y);
    if (status!=CHARADE_OK) return status;
    if (next_x != NULL) *next_x = x;
    return CHARADE_OK;
}

/* Copy a clipped source row. Source and destination backing grids are disjoint.
 * Consecutive checked narrow cells need only endpoint repair, then one memcpy.
 * Wide glyphs remain atomic; transparent and clipped halves are skipped.
 * Optional hits points to the destination ownership row (not the backing root). */
static charade_status charade__blit_row(charade_canvas *dst, uint32_t x, uint32_t y,
                                    const charade_cell *src, uint32_t count,
                                    uint32_t *hits, uint32_t owner, uint64_t *copied)
{
    charade_cell *row = dst->cells + (size_t)y * dst->stride;
    uint32_t i = 0u;
    while (i < count) {
        const charade_cell *c = &src[i];
        uint32_t k = x+i;
        if (c->continuation || c->len == 0u || (c->width == 2u && count-i < 2u)) {
            ++i; continue;
        }
        if (!charade__glyph_valid(c)) return CHARADE_ERR_INVALID_ARGUMENT;
        if (c->width == 2u) {
            const charade_cell *next = c+1;
            if (next->continuation != 1u || next->len != 0u || next->width != 0u ||
                !charade_style_equal(c->style,next->style)) return CHARADE_ERR_INVALID_ARGUMENT;
            if (hits != NULL) {
                if (row[k].continuation && k != 0u) hits[k-1u] = UINT32_MAX;
                if (row[k+1u].width == 2u && k+2u < dst->width) hits[k+2u] = UINT32_MAX;
                hits[k] = hits[k+1u] = owner;
            }
            charade__mark_canvas(dst,k,y,2u,1u);
            charade__put_cell(dst,k,y,c);
            if (copied != NULL) ++*copied;
            i += 2u;
        } else {
            uint32_t end = i+1u, n;
            while (end < count && src[end].width == 1u && !src[end].continuation &&
                   src[end].len != 0u) {
                if (!charade__glyph_valid(&src[end])) break;
                ++end;
            }
            n = end-i;
            if (hits != NULL) {
                if (row[k].continuation && k != 0u) hits[k-1u] = UINT32_MAX;
                if (row[k+n-1u].width == 2u && k+n < dst->width) hits[k+n] = UINT32_MAX;
                for (uint32_t j=0u; j<n; ++j) hits[k+j] = owner;
            }
            charade__repair_cell(dst,k,y,c->style);
            if (n > 1u) charade__repair_cell(dst,k+n-1u,y,src[end-1u].style);
            charade__mark_canvas(dst,k,y,n,1u);
            memcpy(row+k,c,(size_t)n*sizeof(*row));
            if (copied != NULL) *copied += n;
            i = end;
        }
    }
    return CHARADE_OK;
}

charade_status charade_canvas_blit(charade_canvas *restrict dst,
                               const charade_canvas *restrict src,
                               uint32_t x, uint32_t y)
{
    uint32_t sy, count;
    if (dst == NULL || src == NULL) return CHARADE_ERR_NULL;
    if (x >= dst->width || y >= dst->height || src->width == 0u) return CHARADE_OK;
    count = src->width < dst->width-x ? src->width : dst->width-x;
    for (sy = 0u; sy < src->height && sy < dst->height-y; ++sy) {
        charade_status status = charade__blit_row(dst,x,y+sy,src->cells+(size_t)sy*src->stride,
                                             count,NULL,0u,NULL);
        if (status != CHARADE_OK) return status;
    }
    return CHARADE_OK;
}

charade_border charade_border_get(charade_border_kind kind)
{
    charade_border b;
    memset(&b,0,sizeof(b));
    switch (kind) {
    case CHARADE_BORDER_PLAIN:
        b.top_left=(charade_str)CHARADE_LITERAL("┌"); b.top=(charade_str)CHARADE_LITERAL("─");
        b.top_right=(charade_str)CHARADE_LITERAL("┐"); b.right=(charade_str)CHARADE_LITERAL("│");
        b.bottom_right=(charade_str)CHARADE_LITERAL("┘"); b.bottom=(charade_str)CHARADE_LITERAL("─");
        b.bottom_left=(charade_str)CHARADE_LITERAL("└"); b.left=(charade_str)CHARADE_LITERAL("│");
        break;
    case CHARADE_BORDER_ROUNDED:
        b.top_left=(charade_str)CHARADE_LITERAL("╭"); b.top=(charade_str)CHARADE_LITERAL("─");
        b.top_right=(charade_str)CHARADE_LITERAL("╮"); b.right=(charade_str)CHARADE_LITERAL("│");
        b.bottom_right=(charade_str)CHARADE_LITERAL("╯"); b.bottom=(charade_str)CHARADE_LITERAL("─");
        b.bottom_left=(charade_str)CHARADE_LITERAL("╰"); b.left=(charade_str)CHARADE_LITERAL("│");
        break;
    case CHARADE_BORDER_DOUBLE:
        b.top_left=(charade_str)CHARADE_LITERAL("╔"); b.top=(charade_str)CHARADE_LITERAL("═");
        b.top_right=(charade_str)CHARADE_LITERAL("╗"); b.right=(charade_str)CHARADE_LITERAL("║");
        b.bottom_right=(charade_str)CHARADE_LITERAL("╝"); b.bottom=(charade_str)CHARADE_LITERAL("═");
        b.bottom_left=(charade_str)CHARADE_LITERAL("╚"); b.left=(charade_str)CHARADE_LITERAL("║");
        break;
    case CHARADE_BORDER_THICK:
        b.top_left=(charade_str)CHARADE_LITERAL("┏"); b.top=(charade_str)CHARADE_LITERAL("━");
        b.top_right=(charade_str)CHARADE_LITERAL("┓"); b.right=(charade_str)CHARADE_LITERAL("┃");
        b.bottom_right=(charade_str)CHARADE_LITERAL("┛"); b.bottom=(charade_str)CHARADE_LITERAL("━");
        b.bottom_left=(charade_str)CHARADE_LITERAL("┗"); b.left=(charade_str)CHARADE_LITERAL("┃");
        break;
    case CHARADE_BORDER_ASCII:
        b.top_left=(charade_str)CHARADE_LITERAL("+"); b.top=(charade_str)CHARADE_LITERAL("-");
        b.top_right=(charade_str)CHARADE_LITERAL("+"); b.right=(charade_str)CHARADE_LITERAL("|");
        b.bottom_right=(charade_str)CHARADE_LITERAL("+"); b.bottom=(charade_str)CHARADE_LITERAL("-");
        b.bottom_left=(charade_str)CHARADE_LITERAL("+"); b.left=(charade_str)CHARADE_LITERAL("|");
        break;
    case CHARADE_BORDER_NONE:
    default:
        break;
    }
    return b;
}

charade_box_style charade_box_style_new(void)
{
    charade_box_style s;
    memset(&s,0,sizeof(s));
    s.wrap = CHARADE_WRAP_NONE;
    return s;
}

static size_t charade__line_bytes(const char *text, size_t len, size_t start)
{
    size_t at = start;
    while (at < len && text[at] != '\n' && text[at] != '\r') ++at;
    return at - start;
}

static charade_status charade__wrap_one(const char *line, size_t len,
                                    uint32_t width, uint8_t mode,
                                    size_t offset, size_t *chunk_start,
                                    size_t *chunk_len, size_t *next)
{
    size_t at = offset;
    size_t last_space = SIZE_MAX;
    size_t last_space_next = SIZE_MAX;
    uint32_t columns = 0u;
    if (offset >= len) {
        *chunk_start = offset; *chunk_len = 0u; *next = len;
        return CHARADE_OK;
    }
    if (width == 0u) return CHARADE_ERR_BOUNDS;
    while (at < len) {
        charade_cluster c;
        uint32_t w;
        if (charade_grapheme_next(line,len,at,&c) != CHARADE_OK) return CHARADE_ERR_INVALID_UTF8;
        w = line[at] == '\t' ? 4u - columns % 4u : (c.width > 0 ? (uint32_t)c.width : 0u);
        if (w > width - columns && at > offset) {
            if (mode == CHARADE_WRAP_WORD && last_space != SIZE_MAX && last_space > offset) {
                *chunk_start = offset;
                *chunk_len = last_space - offset;
                *next = last_space_next;
                return CHARADE_OK;
            }
            break;
        }
        columns += w;
        at += c.len;
        if (c.len == 1u && line[at - 1u] == ' ') {
            last_space = at - 1u;
            last_space_next = at;
        }
        if (columns >= width) break;
    }
    if (at == offset) {
        charade_cluster c;
        if (charade_grapheme_next(line,len,at,&c) != CHARADE_OK) return CHARADE_ERR_INVALID_UTF8;
        at += c.len;
    }
    *chunk_start = offset;
    *chunk_len = at - offset;
    while (*chunk_len != 0u && line[offset + *chunk_len - 1u] == ' ') --*chunk_len;
    *next = at;
    return CHARADE_OK;
}

static charade_status charade__wrapped_count(const char *text, size_t len,
                                         uint32_t width, uint8_t wrap,
                                         uint32_t *count)
{
    size_t offset = 0u;
    uint32_t lines = 0u;
    while (offset <= len) {
        size_t physical = charade__line_bytes(text,len,offset);
        size_t part = 0u;
        if (lines == UINT32_MAX) return CHARADE_ERR_CAPACITY;
        ++lines;
        if (wrap != CHARADE_WRAP_NONE && width != 0u) {
            bool first = true;
            while (part < physical) {
                size_t start, amount, next;
                charade_status status = charade__wrap_one(text+offset,physical,width,wrap,
                                                       part,&start,&amount,&next);
                (void)start; (void)amount;
                if (status != CHARADE_OK) return status;
                if (!first && lines == UINT32_MAX) return CHARADE_ERR_CAPACITY;
                if (!first) ++lines;
                first = false;
                if (next <= part) return CHARADE_ERR_STATE;
                part = next;
            }
        }
        if (offset + physical >= len) break;
        offset += physical + 1u;
        if (text[offset - 1u] == '\r' && offset < len && text[offset] == '\n') ++offset;
    }
    *count = lines;
    return CHARADE_OK;
}

charade_status charade_canvas_draw_block(charade_canvas *canvas, charade_rect rect,
                                     const char *text, size_t len,
                                     const charade_box_style *style)
{
    charade_box_style local;
    uint32_t margin_x, margin_y, avail_w, avail_h, frame = 0u;
    uint32_t content_w, content_h, natural_h = 0u, frame_w, frame_h;
    uint32_t bx, by, inner_x, inner_y, inner_w;
    uint32_t x, y;
    size_t offset;
    uint32_t line_index = 0u;
    bool bordered;
    charade_canvas content;
    charade_border border;
    if (canvas == NULL || style == NULL || (text == NULL && len != 0u)) {
        return CHARADE_ERR_NULL;
    }
    if (text == NULL) text = "";
    local = *style;
    if (local.border_kind > CHARADE_BORDER_ASCII || local.wrap > CHARADE_WRAP_WORD ||
        local.align > CHARADE_ALIGN_END || local.valign > CHARADE_ALIGN_END)
        return CHARADE_ERR_INVALID_ARGUMENT;
    bordered = local.border_kind != CHARADE_BORDER_NONE;
    frame = bordered ? 1u : 0u;
    margin_x = (uint32_t)local.margin[1] + (uint32_t)local.margin[3];
    margin_y = (uint32_t)local.margin[0] + (uint32_t)local.margin[2];
    if (rect.w <= margin_x || rect.h <= margin_y) return CHARADE_OK;
    if (rect.x >= canvas->width || rect.y >= canvas->height ||
        local.margin[3] >= canvas->width - rect.x ||
        local.margin[0] >= canvas->height - rect.y) return CHARADE_OK;
    bx = rect.x + local.margin[3];
    by = rect.y + local.margin[0];
    avail_w = rect.w - margin_x;
    avail_h = rect.h - margin_y;
    inner_w = 2u * frame + (uint32_t)local.padding[1] + (uint32_t)local.padding[3];
    if (avail_w <= inner_w) return CHARADE_OK;
    content_w = local.width != 0u ? local.width : avail_w - inner_w;
    if (local.max_width != 0u && content_w > local.max_width) content_w = local.max_width;
    if (content_w > avail_w - inner_w) content_w = avail_w - inner_w;
    if (content_w == 0u) return CHARADE_OK;
    if (charade__wrapped_count(text,len,content_w,local.wrap,&natural_h) != CHARADE_OK) {
        return CHARADE_ERR_INVALID_ARGUMENT;
    }
    content_h = local.height != 0u ? local.height : natural_h;
    if (local.max_height != 0u && content_h > local.max_height) content_h = local.max_height;
    inner_w = (uint32_t)local.padding[0] + (uint32_t)local.padding[2] + 2u * frame;
    if (avail_h < inner_w) return CHARADE_OK;
    if (content_h > avail_h - inner_w) content_h = avail_h - inner_w;
    frame_w = content_w + (uint32_t)local.padding[1] + (uint32_t)local.padding[3] + 2u * frame;
    frame_h = content_h + (uint32_t)local.padding[0] + (uint32_t)local.padding[2] + 2u * frame;
    if (bx >= canvas->width || by >= canvas->height) return CHARADE_OK;
    if (frame_w > canvas->width - bx) frame_w = canvas->width - bx;
    if (frame_h > canvas->height - by) frame_h = canvas->height - by;
    border = local.border.top.data != NULL ? local.border : charade_border_get(local.border_kind);
    if (bordered) {
        const charade_str parts[] = {border.top_left,border.top,border.top_right,border.right,
            border.bottom_right,border.bottom,border.bottom_left,border.left};
        size_t i;
        for (i = 0; i < sizeof(parts)/sizeof(parts[0]); ++i) {
            charade_cluster c;
            uint32_t cp; size_t used, at = 0;
            if (parts[i].data == NULL || parts[i].len == 0 || parts[i].len > CHARADE_CELL_TEXT_CAP ||
                charade_grapheme_next(parts[i].data,parts[i].len,0,&c) != CHARADE_OK ||
                c.len != parts[i].len || c.width != 1) return CHARADE_ERR_INVALID_ARGUMENT;
            while (at < parts[i].len) {
                if (charade_utf8_decode(parts[i].data+at,parts[i].len-at,&cp,&used) != CHARADE_OK ||
                    charade_codepoint_width(cp) < 0) return CHARADE_ERR_INVALID_ARGUMENT;
                at += used;
            }
        }
    }
    {
        charade_status status = charade_canvas_fill(canvas,(charade_rect){bx,by,frame_w,frame_h}," ",1u,local.text);
        if (status != CHARADE_OK) return status;
    }
    if (bordered && frame_w >= 2u && frame_h >= 2u) {
        charade_canvas_draw_text(canvas,bx,by,border.top_left.data,border.top_left.len,
                               local.border_text,NULL);
        charade_canvas_draw_text(canvas,bx+frame_w-1u,by,border.top_right.data,
                               border.top_right.len,local.border_text,NULL);
        charade_canvas_draw_text(canvas,bx,by+frame_h-1u,border.bottom_left.data,
                               border.bottom_left.len,local.border_text,NULL);
        charade_canvas_draw_text(canvas,bx+frame_w-1u,by+frame_h-1u,border.bottom_right.data,
                               border.bottom_right.len,local.border_text,NULL);
        for (x = 1u; x + 1u < frame_w; ++x) {
            charade_canvas_draw_text(canvas,bx+x,by,border.top.data,border.top.len,
                                   local.border_text,NULL);
            charade_canvas_draw_text(canvas,bx+x,by+frame_h-1u,border.bottom.data,
                                   border.bottom.len,local.border_text,NULL);
        }
        for (y = 1u; y + 1u < frame_h; ++y) {
            charade_canvas_draw_text(canvas,bx,by+y,border.left.data,border.left.len,
                                   local.border_text,NULL);
            charade_canvas_draw_text(canvas,bx+frame_w-1u,by+y,border.right.data,
                                   border.right.len,local.border_text,NULL);
        }
    }
    /* Clip text to the actual content box, never to the entire parent. */
    if (frame_w <= 2u*frame + (uint32_t)local.padding[1] + local.padding[3] ||
        frame_h <= 2u*frame + (uint32_t)local.padding[0] + local.padding[2]) return CHARADE_OK;
    inner_x = bx + frame + local.padding[3];
    inner_y = by + frame + local.padding[0];
    if (charade_canvas_window(&content,canvas,(charade_rect){inner_x,inner_y,
        frame_w - 2u*frame - local.padding[1] - local.padding[3],
        frame_h - 2u*frame - local.padding[0] - local.padding[2]}) != CHARADE_OK) return CHARADE_ERR_STATE;
    inner_x = 0u;
    inner_y = 0u;
    if (natural_h < content_h) {
        if (local.valign == CHARADE_ALIGN_CENTER) inner_y += (content_h - natural_h) / 2u;
        else if (local.valign == CHARADE_ALIGN_END) inner_y += content_h - natural_h;
    }
    offset = 0u;
    while (offset <= len && line_index < content_h && inner_y < content.height && line_index < content.height - inner_y) {
        size_t physical = charade__line_bytes(text,len,offset);
        size_t part = 0u;
        do {
            size_t start = part, amount = physical - part, next = physical;
            uint32_t columns = 0u;
            uint32_t at_x;
            if (local.wrap != CHARADE_WRAP_NONE && physical != 0u) {
                charade_status ws = charade__wrap_one(text+offset,physical,content_w,local.wrap,
                                                  part,&start,&amount,&next);
                if (ws != CHARADE_OK) return ws;
            }
            columns = charade_text_measure(text+offset+start,amount).width;
            at_x = inner_x;
            if (local.align == CHARADE_ALIGN_CENTER && columns < content_w) {
                at_x += (content_w - columns) / 2u;
            } else if (local.align == CHARADE_ALIGN_END && columns < content_w) {
                at_x += content_w - columns;
            }
            if (line_index < content_h) {
                charade_status ds = charade_canvas_draw_text(&content,at_x,inner_y+line_index,
                    text+offset+start,amount,local.text,NULL);
                if (ds != CHARADE_OK) return ds;
            }
            ++line_index;
            if (local.wrap == CHARADE_WRAP_NONE || physical == 0u) break;
            if (next <= part) return CHARADE_ERR_STATE;
            part = next;
        } while (part < physical);
        if (offset + physical >= len) break;
        offset += physical + 1u;
        if (text[offset - 1u] == '\r' && offset < len && text[offset] == '\n') ++offset;
    }
    return CHARADE_OK;
}

charade_status charade_join_horizontal(charade_canvas *dst,
                                   const charade_canvas *sources, size_t count,
                                   charade_align alignment)
{
    size_t i;
    uint32_t x = 0u;
    uint32_t max_h = 0u;
    if (dst == NULL || (sources == NULL && count != 0u)) return CHARADE_ERR_NULL;
    for (i = 0u; i < count; ++i) if (sources[i].height > max_h) max_h = sources[i].height;
    for (i = 0u; i < count; ++i) {
        uint32_t y = alignment == CHARADE_ALIGN_CENTER ? (max_h-sources[i].height)/2u
                    : alignment == CHARADE_ALIGN_END ? max_h-sources[i].height : 0u;
        charade_status status = charade_canvas_blit(dst,&sources[i],x,y);
        if (status != CHARADE_OK) return status;
        x += sources[i].width;
    }
    return CHARADE_OK;
}

charade_status charade_join_vertical(charade_canvas *dst,
                                 const charade_canvas *sources, size_t count,
                                 charade_align alignment)
{
    size_t i;
    uint32_t y = 0u;
    uint32_t max_w = 0u;
    if (dst == NULL || (sources == NULL && count != 0u)) return CHARADE_ERR_NULL;
    for (i = 0u; i < count; ++i) if (sources[i].width > max_w) max_w = sources[i].width;
    for (i = 0u; i < count; ++i) {
        uint32_t x = alignment == CHARADE_ALIGN_CENTER ? (max_w-sources[i].width)/2u
                    : alignment == CHARADE_ALIGN_END ? max_w-sources[i].width : 0u;
        charade_status status = charade_canvas_blit(dst,&sources[i],x,y);
        if (status != CHARADE_OK) return status;
        y += sources[i].height;
    }
    return CHARADE_OK;
}

/* IMPLEMENTATION: differential ANSI screen */
charade_status charade_screen_init(charade_screen *screen, charade_cell *front_cells,
                               charade_cell *back_cells, uint32_t width,
                               uint32_t height, uint32_t stride,
                               char *output, size_t output_cap,
                               charade_caps caps, charade_write_fn write,
                               void *write_ctx)
{
    charade_status status;
    if (screen == NULL || (output == NULL && output_cap != 0u)) return CHARADE_ERR_NULL;
    if (front_cells == back_cells && width != 0u && height != 0u) {
        return CHARADE_ERR_INVALID_ARGUMENT;
    }
    memset(screen,0,sizeof(*screen));
    status = charade_canvas_init(&screen->front,front_cells,width,height,stride);
    if (status != CHARADE_OK) return status;
    status = charade_canvas_init(&screen->back,back_cells,width,height,stride);
    if (status != CHARADE_OK) return status;
    screen->caps = caps;
    screen->write = write;
    screen->write_ctx = write_ctx;
    screen->output = output;
    screen->output_cap = output_cap;
    status = charade_canvas_clear(&screen->front,charade_style_new());
    if (status == CHARADE_OK) status = charade_canvas_clear(&screen->back,charade_style_new());
    return status;
}

charade_canvas *charade_screen_canvas(charade_screen *screen)
{
    return screen == NULL ? NULL : &screen->back;
}

charade_status charade_screen_begin(charade_screen *screen, charade_style style)
{
    if (screen == NULL) return CHARADE_ERR_NULL;
    return charade_canvas_clear(&screen->back,style);
}

charade_status charade_screen_invalidate(charade_screen *screen)
{
    if (screen == NULL) return CHARADE_ERR_NULL;
    screen->front_valid = false;
    return CHARADE_OK;
}

charade_status charade_screen_set_cursor(charade_screen *screen, uint32_t x, uint32_t y,
                                     bool visible, charade_cursor_shape shape)
{
    if (screen == NULL) return CHARADE_ERR_NULL;
    if ((unsigned)shape > (unsigned)CHARADE_CURSOR_BAR) return CHARADE_ERR_INVALID_ARGUMENT;
    if (visible && (x >= screen->back.width || y >= screen->back.height)) {
        return CHARADE_ERR_BOUNDS;
    }
    screen->cursor_x = x;
    screen->cursor_y = y;
    screen->cursor_shape = (uint8_t)shape;
    screen->cursor_requested = true;
    screen->cursor_visible = visible;
    return CHARADE_OK;
}

charade_status charade_screen_resize(charade_screen *screen, charade_cell *front_cells,
                                  size_t front_cap, charade_cell *back_cells,
                                  size_t back_cap, uint32_t width, uint32_t height,
                                  uint32_t stride)
{
    charade_canvas front, back;
    charade_status status;
    size_t required;
    if (screen == NULL) return CHARADE_ERR_NULL;
    if (stride == 0u) stride = width;
    status = charade_canvas_init(&front,front_cells,width,height,stride);
    if (status != CHARADE_OK) return status;
    status = charade_canvas_init(&back,back_cells,width,height,stride);
    if (status != CHARADE_OK) return status;
    required = (width == 0u || height == 0u) ? 0u : (size_t)stride * height;
    if (required > front_cap || required > back_cap) return CHARADE_ERR_CAPACITY;
    if (required != 0u && front_cells == back_cells) return CHARADE_ERR_INVALID_ARGUMENT;
    charade_canvas_clear(&front,charade_style_new());
    charade_canvas_clear(&back,charade_style_new());
    screen->front = front; screen->back = back;
    screen->front_valid = false;
    if (screen->cursor_x >= width || screen->cursor_y >= height) screen->cursor_visible = false;
    return CHARADE_OK;
}

charade_status charade_screen_recover(charade_screen *screen)
{
    if (screen == NULL) return CHARADE_ERR_NULL;
    screen->front_valid = false;
    screen->modes_initialized = false;
    screen->stream_uncertain = false;
    return CHARADE_OK;
}

/* Screen cells must be opaque and canonical; public cell writes are untrusted. */
static bool charade__screen_run_valid(const charade_cell *row, uint32_t width,uint32_t first,uint32_t end)
{
    uint32_t x;
    for (x = first; x < end; ++x) {
        const charade_cell *c = &row[x];
        if (c->continuation) {
            if (c->continuation != 1u || c->len != 0u || c->width != 0u ||
                x == 0u || row[x-1u].width != 2u || row[x-1u].continuation ||
                !charade_style_equal(c->style,row[x-1u].style)) return false;
            continue;
        }
        if (!charade__glyph_valid(c) ||
            (c->width == 2u && (x+1u >= width || row[x+1u].continuation!=1u ||
             row[x+1u].len || row[x+1u].width || !charade_style_equal(c->style,row[x+1u].style)))) return false;
    }
    return true;
}

static bool charade__cell_equal(const charade_cell *a, const charade_cell *b)
{
    return a->len == b->len && a->width == b->width &&
           a->continuation == b->continuation &&
           charade_style_equal(a->style,b->style) &&
           (a->len == 0u || memcmp(a->text,b->text,a->len) == 0);
}

static uint32_t charade__present_row(const charade_screen *s,const charade_damage *d,uint32_t y)
{ return d ? charade_damage_next_row(d,y) : (y<s->back.height?y:s->back.height); }

static bool charade__present_run(const charade_damage *d,uint32_t width,uint32_t y,
                                 uint32_t start,uint32_t *first,uint32_t *end)
{
    if (start>=width) return false;
    if (d) return charade_damage_next_run(d,y,start,first,end);
    *first=start; *end=width; return true;
}

static void charade__present_commit(charade_screen *s,const charade_damage *d)
{
    if (!s->retained) {
        charade_canvas swap=s->front; s->front=s->back; s->back=swap;
    } else if (s->back.width) {
        for (uint32_t y=charade__present_row(s,d,0); y<s->back.height;
             y=charade__present_row(s,d,y+1u)) {
            uint32_t a=0,e=0;
            while (charade__present_run(d,s->back.width,y,e,&a,&e))
                memcpy(s->front.cells+(size_t)y*s->front.stride+a,
                       s->back.cells+(size_t)y*s->back.stride+a,
                       (size_t)(e-a)*sizeof(charade_cell));
        }
    }
}

static charade_status charade__screen_present(charade_screen *screen,const charade_damage *damage)
{
    charade_out out;
    charade_style current = charade_style_new();
    uint32_t y;
    uint64_t changed = 0u;
    charade_status status;
    bool identical;
    if (screen == NULL) return CHARADE_ERR_NULL;
    if (screen->stream_uncertain) return CHARADE_ERR_STATE;
    identical = screen->front_valid && screen->modes_initialized;
    if (!identical || (damage && charade_damage_dense(damage))) damage=NULL;
    for (y = charade__present_row(screen,damage,0); screen->back.width != 0u && y < screen->back.height; y=charade__present_row(screen,damage,y+1u)) {
        const charade_cell *back = screen->back.cells+(size_t)y*screen->back.stride;
        const charade_cell *front = screen->front.cells+(size_t)y*screen->front.stride;
        uint32_t a=0,e=0;
        while (charade__present_run(damage,screen->back.width,y,e,&a,&e)) {
            if (!charade__screen_run_valid(back,screen->back.width,a,e)) return CHARADE_ERR_INVALID_ARGUMENT;
            if (screen->front_valid && memcmp(back+a,front+a,(size_t)(e-a)*sizeof(*back)) != 0) {
                identical = false;
                if (!charade__screen_run_valid(front,screen->front.width,a,e)) return CHARADE_ERR_INVALID_ARGUMENT;
            }
        }
    }
    /* Cursor state is independent of cell damage. A true no-op emits no bytes. */
    if (identical && screen->cursor_requested == screen->presented_cursor_requested &&
        (!screen->cursor_requested || (screen->cursor_visible == screen->presented_cursor_visible &&
         (!screen->cursor_visible || (screen->cursor_x == screen->presented_cursor_x &&
          screen->cursor_y == screen->presented_cursor_y &&
          screen->cursor_shape == screen->presented_cursor_shape))))) {
        /* Identical retained rows already match the snapshot byte-for-byte. */
        if (!screen->retained) charade__present_commit(screen,damage);
        if (screen->output_cap != 0u) screen->output[0] = '\0';
        ++screen->frame;
        screen->changed_cells = 0u;
        return CHARADE_OK;
    }
    charade_out_init(&out,screen->output,screen->output_cap);
    if (!screen->modes_initialized) {
        charade_out_write(&out,"\033[?25l",6u);
        if (screen->caps.alternate_screen) charade_out_write(&out,"\033[?1049h",8u);
        if (screen->caps.bracketed_paste) charade_out_write(&out,"\033[?2004h",8u);
        if (screen->caps.mouse) charade_out_write(&out,"\033[?1002h\033[?1006h",16u);
    }
    if (!screen->front_valid) {
        charade_out_write(&out,"\033[0m\033[H\033[2J",11u);
    }
    for (y = charade__present_row(screen,damage,0); screen->back.width != 0u && y < screen->back.height && out.error == CHARADE_OK; y=charade__present_row(screen,damage,y+1u)) {
        uint32_t x = 0u, limit=0u;
        const charade_cell *back = screen->back.cells + (size_t)y * screen->back.stride;
        const charade_cell *front = screen->front.cells + (size_t)y * screen->front.stride;
        while (charade__present_run(damage,screen->back.width,y,limit,&x,&limit)) {
        if (screen->front_valid && memcmp(back+x,front+x,(size_t)(limit-x)*sizeof(*back)) == 0) continue;
        while (x < limit) {
            uint32_t end;
            if ((screen->front_valid && charade__cell_equal(&back[x],&front[x])) ||
                back[x].continuation) {
                ++x;
                continue;
            }
            charade_out_format(&out,"\033[%u;%uH",(unsigned)y+1u,(unsigned)x+1u);
            charade_sgr_transition(&out,current,back[x].style,screen->caps.color);
            current = back[x].style;
            end = x;
            while (end < limit) {
                if (end != x && screen->front_valid &&
                    charade__cell_equal(&back[end],&front[end])) break;
                if (back[end].continuation) { ++end; continue; }
                if (!charade_style_equal(current,back[end].style)) break;
                charade_out_write(&out,back[end].text,back[end].len);
                ++changed;
                end += back[end].width == 2u ? 2u : 1u;
            }
            x = end > x ? end : x + 1u;
        }
        }
    }
    charade_sgr(&out,charade_style_new(),screen->caps.color);
    if (screen->cursor_requested && screen->cursor_visible) {
        charade_out_format(&out,"\033[%u q",(unsigned)screen->cursor_shape);
        charade_out_format(&out,"\033[%u;%uH",(unsigned)screen->cursor_y+1u,
                         (unsigned)screen->cursor_x+1u);
        charade_out_write(&out,"\033[?25h",6u);
    } else if (screen->cursor_requested) {
        charade_out_write(&out,"\033[?25l",6u);
    } else {
        charade_out_write(&out,"\033[?25h",6u);
    }
    status = charade_out_finish(&out);
    if (status != CHARADE_OK) return status;
    if (screen->write != NULL && out.len != 0u) {
        status = screen->write(screen->write_ctx,screen->output,out.len);
        if (status != CHARADE_OK) {
            screen->front_valid = false;
            screen->stream_uncertain = true;
            return status;
        }
    }
    screen->modes_initialized = true;
    screen->presented_cursor_requested = screen->cursor_requested;
    screen->presented_cursor_visible = screen->cursor_visible;
    screen->presented_cursor_x = screen->cursor_x;
    screen->presented_cursor_y = screen->cursor_y;
    screen->presented_cursor_shape = screen->cursor_shape;
    charade__present_commit(screen,damage);
    screen->front_valid = true;
    ++screen->frame;
    screen->changed_cells = changed;
    screen->emitted_bytes += out.len;
    return CHARADE_OK;
}

charade_status charade_screen_present(charade_screen *screen)
{
    if (!screen) return CHARADE_ERR_NULL;
    if (screen->front.damage || (!screen->retained && screen->back.damage)) return CHARADE_ERR_STATE;
    charade_status st=charade__screen_present(screen,NULL);
    if (st==CHARADE_OK && screen->back.damage) charade_damage_clear(screen->back.damage);
    return st;
}

charade_status charade_screen_set_retained(charade_screen *screen,bool enabled)
{
    if (!screen) return CHARADE_ERR_NULL;
    if (!enabled && (screen->back.damage || screen->front.damage)) return CHARADE_ERR_STATE;
    if (screen->retained!=enabled) {
        screen->retained=enabled; screen->front_valid=false;
    }
    return CHARADE_OK;
}

charade_status charade_screen_present_damage(charade_screen *screen,charade_damage *damage)
{
    charade_status status;
    if (!screen || !damage) return CHARADE_ERR_NULL;
    if (!screen->retained || screen->front.damage || (screen->back.damage && screen->back.damage!=damage)) return CHARADE_ERR_STATE;
    if (damage->width!=screen->back.width || damage->height!=screen->back.height)
        return CHARADE_ERR_INVALID_ARGUMENT;
    status=charade__screen_present(screen,damage);
    if (status==CHARADE_OK) charade_damage_clear(damage);
    return status;
}

charade_status charade_screen_present_tracked(charade_screen *screen)
{
    if (!screen) return CHARADE_ERR_NULL;
    return screen->back.damage?charade_screen_present_damage(screen,screen->back.damage):charade_screen_present(screen);
}

charade_status charade_screen_shutdown(charade_screen *screen)
{
    charade_out out;
    charade_status status;
    if (screen == NULL) return CHARADE_ERR_NULL;
    if (screen->stream_uncertain) return CHARADE_ERR_STATE;
    charade_out_init(&out,screen->output,screen->output_cap);
    charade_sgr(&out,charade_style_new(),screen->caps.color);
    if (screen->cursor_requested) charade_out_write(&out,"\033[0 q",5u);
    charade_out_write(&out,"\033[?25h",6u);
    if (screen->caps.mouse) charade_out_write(&out,"\033[?1006l\033[?1002l",16u);
    if (screen->caps.bracketed_paste) charade_out_write(&out,"\033[?2004l",8u);
    if (screen->caps.alternate_screen) charade_out_write(&out,"\033[?1049l",8u);
    status = charade_out_finish(&out);
    if (status == CHARADE_OK && screen->write != NULL && out.len != 0u) {
        status = screen->write(screen->write_ctx,screen->output,out.len);
        if (status != CHARADE_OK) screen->stream_uncertain = true;
    }
    if (status == CHARADE_OK) screen->modes_initialized = false;
    screen->front_valid = false;
    return status;
}

/* IMPLEMENTATION: input protocol */
void charade_input_init(charade_input_parser *parser)
{
    if (parser != NULL) memset(parser,0,sizeof(*parser));
}

static charade_status charade__emit_message(charade_msg *messages, size_t cap,
                                        size_t *written, const charade_msg *msg)
{
    if (*written >= cap) return CHARADE_ERR_CAPACITY;
    messages[*written] = *msg;
    ++*written;
    return CHARADE_OK;
}

static charade_msg charade__key_message(uint8_t code, uint32_t rune, uint8_t mods)
{
    charade_msg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_KEY;
    msg.as.key.code = code;
    msg.as.key.rune = rune;
    msg.as.key.mods = mods;
    return msg;
}

static uint8_t charade__csi_modifiers(unsigned value)
{
    return value == 0u ? 0u : (uint8_t)((value - 1u) & 7u);
}

static charade_msg charade__csi_key(const unsigned char *seq, size_t len)
{
    unsigned params[5] = {0u,0u,0u,0u,0u};
    size_t count = 0u;
    size_t i = 2u;
    unsigned value = 0u;
    bool have = false;
    bool private_mouse = false;
    unsigned char final;
    charade_msg msg = charade__key_message(CHARADE_KEY_ESCAPE,0x1bu,0u);
    if (len < 3u) return msg;
    final = seq[len - 1u];
    if (i < len && seq[i] == '<') { private_mouse = true; ++i; }
    if (i < len && (seq[i] == '?' || seq[i] == '>')) { msg.type = CHARADE_MSG_NONE; return msg; }
    for (; i + 1u < len; ++i) {
        if (seq[i] >= '0' && seq[i] <= '9') {
            value = value * 10u + (unsigned)(seq[i] - '0');
            if (value > 1000000u) value = 1000000u;
            have = true;
        } else if (seq[i] == ';') {
            if (count < 5u) params[count++] = have ? value : 0u;
            value = 0u; have = false;
        } else { msg.type = CHARADE_MSG_NONE; return msg; }
    }
    if ((have || count != 0u) && count < 5u) params[count++] = have ? value : 0u;
    if (private_mouse && (final == 'M' || final == 'm')) {
        unsigned b = params[0];
        memset(&msg,0,sizeof(msg));
        msg.type = CHARADE_MSG_MOUSE;
        msg.as.mouse.x = (int32_t)(params[1] == 0u ? 0u : params[1] - 1u);
        msg.as.mouse.y = (int32_t)(params[2] == 0u ? 0u : params[2] - 1u);
        msg.as.mouse.button = (uint8_t)(b & 3u);
        msg.as.mouse.kind = (b & 64u) != 0u ? CHARADE_MOUSE_WHEEL
                            : (b & 32u) != 0u ? CHARADE_MOUSE_MOTION
                            : final == 'm' ? CHARADE_MOUSE_RELEASE : CHARADE_MOUSE_PRESS;
        msg.as.mouse.mods = (uint8_t)(((b & 4u) != 0u ? CHARADE_MOD_SHIFT : 0u) |
                                      ((b & 8u) != 0u ? CHARADE_MOD_ALT : 0u) |
                                      ((b & 16u) != 0u ? CHARADE_MOD_CTRL : 0u));
        return msg;
    }
    if (final == 'I' || final == 'O') {
        memset(&msg,0,sizeof(msg));
        msg.type = CHARADE_MSG_FOCUS;
        msg.as.focus.focused = final == 'I';
        return msg;
    }
    msg.as.key.mods = charade__csi_modifiers(count > 1u ? params[1] : 0u);
    switch (final) {
    case 'A': msg.as.key.code = CHARADE_KEY_UP; break;
    case 'B': msg.as.key.code = CHARADE_KEY_DOWN; break;
    case 'C': msg.as.key.code = CHARADE_KEY_RIGHT; break;
    case 'D': msg.as.key.code = CHARADE_KEY_LEFT; break;
    case 'H': msg.as.key.code = CHARADE_KEY_HOME; break;
    case 'F': msg.as.key.code = CHARADE_KEY_END; break;
    case 'Z': msg.as.key.code = CHARADE_KEY_BACKTAB; msg.as.key.mods = CHARADE_MOD_SHIFT; break;
    case '~':
        switch (params[0]) {
        case 1u: case 7u: msg.as.key.code = CHARADE_KEY_HOME; break;
        case 2u: msg.as.key.code = CHARADE_KEY_INSERT; break;
        case 3u: msg.as.key.code = CHARADE_KEY_DELETE; break;
        case 4u: case 8u: msg.as.key.code = CHARADE_KEY_END; break;
        case 5u: msg.as.key.code = CHARADE_KEY_PGUP; break;
        case 6u: msg.as.key.code = CHARADE_KEY_PGDN; break;
        case 11u: msg.as.key.code = CHARADE_KEY_F1; break;
        case 12u: msg.as.key.code = CHARADE_KEY_F2; break;
        case 13u: msg.as.key.code = CHARADE_KEY_F3; break;
        case 14u: msg.as.key.code = CHARADE_KEY_F4; break;
        case 15u: msg.as.key.code = CHARADE_KEY_F5; break;
        case 17u: msg.as.key.code = CHARADE_KEY_F6; break;
        case 18u: msg.as.key.code = CHARADE_KEY_F7; break;
        case 19u: msg.as.key.code = CHARADE_KEY_F8; break;
        case 20u: msg.as.key.code = CHARADE_KEY_F9; break;
        case 21u: msg.as.key.code = CHARADE_KEY_F10; break;
        case 23u: msg.as.key.code = CHARADE_KEY_F11; break;
        case 24u: msg.as.key.code = CHARADE_KEY_F12; break;
        default: msg.type = CHARADE_MSG_NONE; break;
        }
        break;
    default: msg.type = CHARADE_MSG_NONE; break;
    }
    return msg;
}

static charade_msg charade__ss3_key(unsigned char final)
{
    charade_msg msg = charade__key_message(CHARADE_KEY_ESCAPE,0x1bu,0u);
    switch (final) {
    case 'A': msg.as.key.code = CHARADE_KEY_UP; break;
    case 'B': msg.as.key.code = CHARADE_KEY_DOWN; break;
    case 'C': msg.as.key.code = CHARADE_KEY_RIGHT; break;
    case 'D': msg.as.key.code = CHARADE_KEY_LEFT; break;
    case 'H': msg.as.key.code = CHARADE_KEY_HOME; break;
    case 'F': msg.as.key.code = CHARADE_KEY_END; break;
    case 'P': msg.as.key.code = CHARADE_KEY_F1; break;
    case 'Q': msg.as.key.code = CHARADE_KEY_F2; break;
    case 'R': msg.as.key.code = CHARADE_KEY_F3; break;
    case 'S': msg.as.key.code = CHARADE_KEY_F4; break;
    default: msg.type = CHARADE_MSG_NONE; break;
    }
    return msg;
}

static uint8_t charade__utf8_expected(unsigned char c)
{
    if (c >= 0xc2u && c <= 0xdfu) return 2u;
    if (c >= 0xe0u && c <= 0xefu) return 3u;
    if (c >= 0xf0u && c <= 0xf4u) return 4u;
    return 0u;
}

static void charade__paste_store(charade_input_parser *p, unsigned char byte)
{
    if (p->paste_len < CHARADE_PASTE_CAP) {
        p->paste_bytes[p->paste_len++] = (char)byte;
    } else {
        p->paste_truncated = true;
    }
}

static charade_status charade__paste_end(charade_input_parser *p, charade_msg *messages,
                                     size_t cap, size_t *written)
{
    charade_msg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_PASTE;
    msg.as.paste.len = p->paste_len;
    msg.as.paste.truncated = p->paste_truncated;
    if (p->paste_len != 0u) memcpy(msg.as.paste.bytes,p->paste_bytes,p->paste_len);
    p->paste = false;
    p->seq_len = 0u;
    p->paste_len = 0u;
    p->paste_truncated = false;
    return charade__emit_message(messages,cap,written,&msg);
}

charade_status charade_input_feed_ex(charade_input_parser *p,
                              const char *data, size_t len, size_t *consumed,
                              charade_msg *messages, size_t cap, size_t *written)
{
    size_t i = 0u;
    static const char end_paste[6] = {'\033','[','2','0','1','~'};
    if (p == NULL || written == NULL || consumed == NULL || (data == NULL && len != 0u) ||
        (messages == NULL && cap != 0u)) return CHARADE_ERR_NULL;
    *written = 0u;
    *consumed = 0u;
    while (i < len) {
        unsigned char byte;
        *consumed = i;
        if (*written == cap) return CHARADE_AGAIN;
        byte = (unsigned char)data[i++];
        charade_status status = CHARADE_OK;
        if (p->discard_csi) {
            if (byte == 0x1bu) { p->discard_csi = false; p->seq[0] = byte; p->seq_len = 1u; }
            else if ((byte >= 0x40u && byte <= 0x7eu) || byte == 0x18u || byte == 0x1au)
                p->discard_csi = false;
            continue;
        }
        if (p->paste) {
            if (byte == (unsigned char)end_paste[p->seq_len]) {
                p->seq[p->seq_len++] = byte;
                if (p->seq_len == 6u) {
                    status = charade__paste_end(p,messages,cap,written);
                    if (status != CHARADE_OK) return status;
                }
                continue;
            }
            if (p->seq_len != 0u) {
                size_t n;
                for (n = 0u; n < p->seq_len; ++n) charade__paste_store(p,p->seq[n]);
                p->seq_len = 0u;
                if (byte == 0x1bu) {
                    p->seq[p->seq_len++] = byte;
                    continue;
                }
            }
            charade__paste_store(p,byte);
            continue;
        }
        if (p->seq_len == 0u) {
            if (byte == 0x1bu) {
                p->seq[p->seq_len++] = byte;
                continue;
            }
            {
                charade_msg msg;
                uint8_t expected = charade__utf8_expected(byte);
                if (expected != 0u) {
                    p->expected = expected;
                    p->seq[p->seq_len++] = byte;
                    continue;
                }
                switch (byte) {
                case '\r': case '\n': msg = charade__key_message(CHARADE_KEY_ENTER,'\n',0u); break;
                case '\t': msg = charade__key_message(CHARADE_KEY_TAB,'\t',0u); break;
                case 0x7fu: case 0x08u: msg = charade__key_message(CHARADE_KEY_BACKSPACE,0,0u); break;
                case 0x03u: memset(&msg,0,sizeof(msg)); msg.type = CHARADE_MSG_INTERRUPT; break;
                default:
                    if (byte < 0x20u) {
                        msg = charade__key_message(CHARADE_KEY_RUNE,(uint32_t)byte + 96u,
                                                 CHARADE_MOD_CTRL);
                    } else {
                        msg = charade__key_message(CHARADE_KEY_RUNE,byte,0u);
                        if (byte >= 0x80u) msg.as.key.rune = 0xfffdu;
                    }
                    break;
                }
                status = charade__emit_message(messages,cap,written,&msg);
                if (status != CHARADE_OK) return status;
            }
            continue;
        }
        if (p->expected != 0u) {
            if ((byte & 0xc0u) != 0x80u || p->seq_len >= p->expected) {
                charade_msg bad = charade__key_message(CHARADE_KEY_RUNE,0xfffdu,0u);
                p->seq_len = 0u; p->expected = 0u;
                status = charade__emit_message(messages,cap,written,&bad);
                if (status != CHARADE_OK) return status;
                --i;
                continue;
            }
            p->seq[p->seq_len++] = byte;
            if (p->seq_len == p->expected) {
                uint32_t cp;
                size_t used;
                charade_status ds = charade_utf8_decode((const char *)p->seq,p->seq_len,&cp,&used);
                charade_msg msg = charade__key_message(CHARADE_KEY_RUNE,
                                                   ds == CHARADE_OK ? cp : 0xfffdu,0u);
                p->seq_len = 0u; p->expected = 0u;
                status = charade__emit_message(messages,cap,written,&msg);
                if (status != CHARADE_OK) return status;
            }
            continue;
        }
        if (p->seq_len == 1u && p->seq[0] == 0x1bu) {
            if (byte != '[' && byte != 'O') {
                charade_msg msg;
                if (byte == 0x1bu) {
                    msg = charade__key_message(CHARADE_KEY_ESCAPE,0x1bu,0u);
                    status = charade__emit_message(messages,cap,written,&msg);
                    if (status != CHARADE_OK) return status;
                    continue;
                }
                msg = charade__key_message(CHARADE_KEY_RUNE,
                                         byte < 0x80u ? byte : 0xfffdu,CHARADE_MOD_ALT);
                p->seq_len = 0u;
                status = charade__emit_message(messages,cap,written,&msg);
                if (status != CHARADE_OK) return status;
                continue;
            }
        }
        if (p->seq_len >= sizeof(p->seq)) {
            p->seq_len = 0u;
            if (byte == 0x1bu) { p->seq[0] = byte; p->seq_len = 1u; }
            else if (!(byte >= 0x40u && byte <= 0x7eu) && byte != 0x18u && byte != 0x1au)
                p->discard_csi = true;
            continue;
        }
        p->seq[p->seq_len++] = byte;
        if (p->seq[1] == 'O') {
            if (p->seq_len == 3u) {
                charade_msg msg = charade__ss3_key(p->seq[2]);
                p->seq_len = 0u;
                if (msg.type != CHARADE_MSG_NONE) {
                    status = charade__emit_message(messages,cap,written,&msg);
                    if (status != CHARADE_OK) return status;
                }
            }
        } else if (byte >= 0x40u && byte <= 0x7eu && p->seq_len >= 3u) {
            if (byte == '~' && p->seq_len == 6u &&
                memcmp(p->seq,"\033[200~",6u) == 0) {
                p->paste = true;
                p->seq_len = 0u;
                p->paste_len = 0u;
                p->paste_truncated = false;
            } else {
                charade_msg msg = charade__csi_key(p->seq,p->seq_len);
                p->seq_len = 0u;
                if (msg.type != CHARADE_MSG_NONE) {
                    status = charade__emit_message(messages,cap,written,&msg);
                    if (status != CHARADE_OK) return status;
                }
            }
        }
    }
    *consumed = i;
    return CHARADE_OK;
}

charade_status charade_input_feed(charade_input_parser *p, const char *data, size_t len,
                              charade_msg *messages, size_t cap, size_t *written)
{
    size_t consumed;
    charade_status status = charade_input_feed_ex(p,data,len,&consumed,messages,cap,written);
    return status == CHARADE_AGAIN ? CHARADE_ERR_CAPACITY : status;
}

charade_status charade_input_flush(charade_input_parser *p, charade_msg *message)
{
    if (p == NULL || message == NULL) return CHARADE_ERR_NULL;
    if (!p->paste && p->expected == 0u && p->seq_len == 1u && p->seq[0] == 0x1bu) {
        *message = charade__key_message(CHARADE_KEY_ESCAPE,0x1bu,0u);
        p->seq_len = 0u;
        return CHARADE_OK;
    }
    return CHARADE_AGAIN;
}

/* IMPLEMENTATION: commands and message loop */
charade_status charade_cmd_push(charade_cmd_queue *queue, charade_cmd cmd)
{
    if (queue == NULL || (queue->items == NULL && queue->cap != 0u)) return CHARADE_ERR_NULL;
    if (queue->len >= queue->cap) return CHARADE_ERR_CAPACITY;
    queue->items[queue->len++] = cmd;
    return CHARADE_OK;
}

charade_cmd charade_cmd_quit(void)
{
    charade_cmd cmd;
    memset(&cmd,0,sizeof(cmd));
    cmd.kind = CHARADE_CMD_QUIT;
    return cmd;
}

charade_cmd charade_cmd_tick(uint64_t id, uint64_t delay_ms)
{
    charade_cmd cmd = charade_cmd_quit();
    cmd.kind = CHARADE_CMD_TICK;
    cmd.id = id;
    cmd.duration_ms = delay_ms;
    return cmd;
}

charade_cmd charade_cmd_every(uint64_t id, uint64_t interval_ms)
{
    charade_cmd cmd = charade_cmd_tick(id,interval_ms);
    cmd.kind = CHARADE_CMD_EVERY;
    return cmd;
}

charade_cmd charade_cmd_cancel(uint64_t id)
{
    charade_cmd cmd = charade_cmd_quit();
    cmd.kind = CHARADE_CMD_CANCEL_TIMER;
    cmd.id = id;
    return cmd;
}

charade_cmd charade_cmd_custom(charade_command_fn fn, void *ctx)
{
    charade_cmd cmd = charade_cmd_quit();
    cmd.kind = CHARADE_CMD_CUSTOM;
    cmd.fn = fn;
    cmd.ctx = ctx;
    return cmd;
}

charade_status charade_program_send(charade_program *p, charade_msg msg)
{
    size_t tail;
    if (p == NULL) return CHARADE_ERR_NULL;
    if (p->event_len >= p->event_cap) return CHARADE_ERR_CAPACITY;
    tail = (p->event_head + p->event_len) % p->event_cap;
    p->events[tail] = msg;
    ++p->event_len;
    p->dirty = true;
    return CHARADE_OK;
}

charade_status charade_program_cancel_timer(charade_program *p, uint64_t id)
{
    size_t i;
    if (p == NULL) return CHARADE_ERR_NULL;
    for (i = 0u; i < p->timer_cap; ++i) {
        if (p->timers[i].active && p->timers[i].id == id) {
            p->timers[i].active = false;
            return CHARADE_OK;
        }
    }
    return CHARADE_OK;
}

static charade_status charade__schedule(charade_program *p, charade_cmd cmd, uint64_t now)
{
    size_t i;
    size_t free_slot = p->timer_cap;
    uint64_t id = cmd.id;
    if (cmd.kind == CHARADE_CMD_EVERY && cmd.duration_ms == 0u) {
        return CHARADE_ERR_INVALID_ARGUMENT;
    }
    if (id == 0u) id = ++p->next_timer_id;
    if (id == 0u) id = ++p->next_timer_id;
    for (i = 0u; i < p->timer_cap; ++i) {
        if (p->timers[i].active && p->timers[i].id == id) {
            free_slot = i;
            break;
        }
        if (!p->timers[i].active && free_slot == p->timer_cap) free_slot = i;
    }
    if (free_slot == p->timer_cap) return CHARADE_ERR_CAPACITY;
    if (UINT64_MAX - now < cmd.duration_ms) return CHARADE_ERR_CAPACITY;
    p->timers[free_slot].id = id;
    p->timers[free_slot].interval_ms = cmd.duration_ms;
    p->timers[free_slot].deadline_ms = now + cmd.duration_ms;
    p->timers[free_slot].active = true;
    p->timers[free_slot].periodic = cmd.kind == CHARADE_CMD_EVERY;
    return CHARADE_OK;
}

static charade_status charade__program_init(charade_program *p,
    const charade_program_config *config, charade_program_render_fn render,
    charade_program_shutdown_fn shutdown, void *driver_ctx)
{
    charade_status status;
    if (p == NULL || config == NULL) return CHARADE_ERR_NULL;
    if (config->event_cap > SIZE_MAX / sizeof(charade_msg) ||
        config->command_cap > SIZE_MAX / sizeof(charade_cmd) ||
        config->timer_cap > SIZE_MAX / sizeof(charade_timer)) return CHARADE_ERR_CAPACITY;
    if (config->update == NULL || (!render && config->view == NULL) ||
        config->events == NULL || config->event_cap == 0u ||
        config->commands == NULL || config->command_cap == 0u ||
        (config->timers == NULL && config->timer_cap != 0u) ||
        (config->backend.read != NULL &&
         (config->read_buffer == NULL || config->read_cap == 0u))) {
        return CHARADE_ERR_INVALID_ARGUMENT;
    }
    memset(p,0,sizeof(*p));
    if (!render) {
    status = charade_screen_init(&p->screen,config->front_cells,config->back_cells,
        config->width,config->height,config->stride,config->output,config->output_cap,
        config->caps,config->backend.write,config->backend.ctx);
    if (status != CHARADE_OK) return status;
    }
    p->render_fn=render; p->shutdown_fn=shutdown; p->driver_ctx=driver_ctx;
    p->backend = config->backend;
    p->model = config->model;
    p->ctx = config->ctx;
    p->init_fn = config->init;
    p->update_fn = config->update;
    p->view_fn = config->view;
    p->events = config->events;
    p->event_cap = config->event_cap;
    p->commands = config->commands;
    p->command_cap = config->command_cap;
    p->timers = config->timers;
    p->timer_cap = config->timer_cap;
    p->read_buffer = config->read_buffer;
    p->read_cap = config->read_cap;
    p->dirty = true;
    if (p->timers != NULL) memset(p->timers,0,p->timer_cap * sizeof(*p->timers));
    charade_input_init(&p->input);
    return CHARADE_OK;
}

charade_status charade_program_init(charade_program *p,const charade_program_config *config)
{ return charade__program_init(p,config,NULL,NULL,NULL); }
charade_status charade_program_init_driven(charade_program *p,const charade_program_config *config,
    charade_program_render_fn render,charade_program_shutdown_fn shutdown,void *driver_ctx)
{
    if (!render || !shutdown) return CHARADE_ERR_NULL;
    return charade__program_init(p,config,render,shutdown,driver_ctx);
}

charade_status charade_program_resize(charade_program *p, charade_cell *front_cells,
                                   size_t front_cap, charade_cell *back_cells,
                                   size_t back_cap, uint32_t width, uint32_t height,
                                   uint32_t stride)
{
    charade_msg msg;
    charade_status status;
    if (p == NULL) return CHARADE_ERR_NULL;
    if (p->quitting || p->terminal_error != CHARADE_OK || p->render_fn) return CHARADE_ERR_STATE;
    if (p->event_len >= p->event_cap) return CHARADE_ERR_CAPACITY;
    status = charade_screen_resize(&p->screen,front_cells,front_cap,back_cells,back_cap,width,height,stride);
    if (status != CHARADE_OK) return status;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_RESIZE;
    msg.as.resize.width = width; msg.as.resize.height = height;
    return charade_program_send(p,msg);
}

static uint64_t charade__now(const charade_program *p)
{
    return p->backend.monotonic_ms == NULL ? 0u : p->backend.monotonic_ms(p->backend.ctx);
}

static charade_status charade__harvest(charade_program *p, charade_cmd_queue *queue)
{
    size_t i;
    for (i = 0u; i < queue->len; ++i) {
        charade_cmd cmd = queue->items[i];
        charade_status status = CHARADE_OK;
        switch (cmd.kind) {
        case CHARADE_CMD_NONE: break;
        case CHARADE_CMD_QUIT: p->quitting = true; break;
        case CHARADE_CMD_TICK:
        case CHARADE_CMD_EVERY: status = charade__schedule(p,cmd,charade__now(p)); break;
        case CHARADE_CMD_CANCEL_TIMER: status = charade_program_cancel_timer(p,cmd.id); break;
        case CHARADE_CMD_CUSTOM:
            if (cmd.fn == NULL) status = CHARADE_ERR_INVALID_ARGUMENT;
            else {
                charade_msg msg;
                memset(&msg,0,sizeof(msg));
                status = cmd.fn(cmd.ctx,&msg);
                if (status == CHARADE_OK && msg.type != CHARADE_MSG_NONE) {
                    status = charade_program_send(p,msg);
                } else if (status == CHARADE_AGAIN) status = CHARADE_OK;
                else if (status == CHARADE_QUIT) { p->quitting = true; status = CHARADE_OK; }
            }
            break;
        default: status = CHARADE_ERR_INVALID_ARGUMENT; break;
        }
        if (status != CHARADE_OK) return status;
    }
    queue->len = 0u;
    return CHARADE_OK;
}

static int charade__timeout(const charade_program *p, int requested, uint64_t now)
{
    bool found = p->escape_deadline_ms != 0u;
    uint64_t best = found ? p->escape_deadline_ms : UINT64_MAX;
    size_t i;
    uint64_t delay;
    for (i = 0u; i < p->timer_cap; ++i) {
        if (p->timers[i].active && (!found || p->timers[i].deadline_ms < best)) {
            best = p->timers[i].deadline_ms;
            found = true;
        }
    }
    if (!found) return requested;
    delay = best <= now ? 0u : best - now;
    if (delay > 2147483647u) delay = 2147483647u;
    if (requested < 0 || (uint64_t)requested > delay) return (int)delay;
    return requested;
}

static charade_status charade__dispatch_timers(charade_program *p, uint64_t now)
{
    size_t visited;
    for (visited = 0u; visited < p->timer_cap; ++visited) {
        size_t i = p->timer_cursor;
        if (p->event_len == p->event_cap) break;
        p->timer_cursor = i + 1u == p->timer_cap ? 0u : i + 1u;
        if (p->timers[i].active && p->timers[i].deadline_ms <= now) {
            charade_msg msg;
            memset(&msg,0,sizeof(msg));
            msg.type = CHARADE_MSG_TICK;
            msg.as.tick.id = p->timers[i].id;
            msg.as.tick.time_ms = now;
            if (p->timers[i].periodic) {
                if (UINT64_MAX - now < p->timers[i].interval_ms) return CHARADE_ERR_CAPACITY;
                p->timers[i].deadline_ms = now + p->timers[i].interval_ms;
            } else {
                p->timers[i].active = false;
            }
            {
                charade_status status = charade_program_send(p,msg);
                if (status != CHARADE_OK) return status;
            }
        }
    }
    return CHARADE_OK;
}

charade_status charade_program_step(charade_program *p, int timeout_ms)
{
    charade_cmd_queue queue;
    uint64_t now;
    if (p == NULL) return CHARADE_ERR_NULL;
    if (p->terminal_error != CHARADE_OK) return p->terminal_error;
    if (p->quitting) return CHARADE_QUIT;
    queue.items = p->commands;
    queue.cap = p->command_cap;
    queue.len = 0u;
    if (!p->started) {
        charade_status status = CHARADE_OK;
        p->started = true;
        if (p->init_fn != NULL) status = p->init_fn(p->model,&queue,p->ctx);
        if (status == CHARADE_OK) status = charade__harvest(p,&queue);
        if (status != CHARADE_OK) return status;
    }
    now = charade__now(p);
    timeout_ms = charade__timeout(p,timeout_ms,now);
    if (p->event_len != 0u || p->dirty) timeout_ms = 0;
    if (p->read_pending == 0u && p->event_len < p->event_cap && p->backend.poll != NULL) {
        charade_status status = p->backend.poll(p->backend.ctx,timeout_ms);
        if (status != CHARADE_OK && status != CHARADE_AGAIN) return status;
        if (status == CHARADE_OK && p->backend.read != NULL) {
            size_t bytes = 0u;
            status = p->backend.read(p->backend.ctx,p->read_buffer,p->read_cap,&bytes);
            if (status != CHARADE_OK && status != CHARADE_AGAIN) return status;
            if (bytes > p->read_cap) return CHARADE_ERR_CAPACITY;
            p->read_offset = 0u;
            p->read_pending = bytes;
        }
    }
    /* Alternate priority so a continuously full input queue cannot starve timers. */
    if ((p->ticks & UINT64_C(1)) != 0u) {
        charade_status status = charade__dispatch_timers(p,charade__now(p));
        if (status != CHARADE_OK) return status;
    }
    while (p->read_pending != 0u && p->event_len < p->event_cap) {
        size_t tail = (p->event_head + p->event_len) % p->event_cap;
        size_t cap = p->event_cap - p->event_len;
        size_t consumed = 0u, produced = 0u;
        charade_status status;
        if (cap > p->event_cap - tail) cap = p->event_cap - tail;
        status = charade_input_feed_ex(&p->input,p->read_buffer + p->read_offset,
            p->read_pending,&consumed,p->events + tail,cap,&produced);
        p->read_offset += consumed;
        p->read_pending -= consumed;
        p->event_len += produced;
        if (status != CHARADE_OK && status != CHARADE_AGAIN) return status;
    }
    now = charade__now(p);
    if (!p->input.paste && p->input.expected == 0u && p->input.seq_len == 1u &&
        p->input.seq[0] == 0x1bu) {
        if (p->escape_deadline_ms == 0u) p->escape_deadline_ms = now > UINT64_MAX - 10u ? UINT64_MAX : now + 10u;
    } else {
        p->escape_deadline_ms = 0u;
    }
    if (p->escape_deadline_ms != 0u && now >= p->escape_deadline_ms &&
        p->read_pending == 0u && p->event_len < p->event_cap) {
        charade_msg msg;
        charade_status status = charade_input_flush(&p->input,&msg);
        p->escape_deadline_ms = 0u;
        if (status == CHARADE_OK) status = charade_program_send(p,msg);
        if (status != CHARADE_OK && status != CHARADE_AGAIN) return status;
    }
    {
        charade_status status = charade__dispatch_timers(p,now);
        if (status != CHARADE_OK) return status;
    }
    while (p->event_len != 0u) {
        charade_msg msg = p->events[p->event_head];
        charade_status status;
        p->event_head = (p->event_head + 1u) % p->event_cap;
        --p->event_len;
        if (msg.type == CHARADE_MSG_QUIT || msg.type == CHARADE_MSG_INTERRUPT) p->quitting = true;
        queue.len = 0u;
        status = p->update_fn(p->model,&msg,&queue,p->ctx);
        if (status == CHARADE_QUIT) { p->quitting = true; status = CHARADE_OK; }
        if (status == CHARADE_OK) status = charade__harvest(p,&queue);
        if (status != CHARADE_OK) return status;
        p->dirty = true;
        if (p->quitting) break;
    }
    if (p->quitting) return CHARADE_QUIT;
    if (p->dirty) {
        charade_status status;
        if (p->render_fn) status=p->render_fn(p->model,p->ctx,p->driver_ctx);
        else {
            status = charade_screen_begin(&p->screen,charade_style_new());
            if (status == CHARADE_OK) status = p->view_fn(p->model,charade_screen_canvas(&p->screen),p->ctx);
            if (status == CHARADE_OK) status = charade_screen_present(&p->screen);
        }
        if (status != CHARADE_OK) return status;
        p->dirty = false;
    }
    ++p->ticks;
    return CHARADE_OK;
}

charade_status charade_program_run(charade_program *p)
{
    charade_status status = CHARADE_OK;
    if (p == NULL) return CHARADE_ERR_NULL;
    while (status == CHARADE_OK) status = charade_program_step(p,-1);
    if (status != CHARADE_QUIT) {
        p->terminal_error = status;
        if (p->shutdown_fn) (void)p->shutdown_fn(p->driver_ctx);
        else (void)charade_screen_shutdown(&p->screen);
        return status;
    }
    status = p->shutdown_fn?p->shutdown_fn(p->driver_ctx):charade_screen_shutdown(&p->screen);
    return status;
}

void charade_program_quit(charade_program *p)
{
    if (p != NULL) p->quitting = true;
}

const char *charade_status_string(charade_status status)
{
    switch (status) {
    case CHARADE_OK: return "ok";
    case CHARADE_ERR_NULL: return "null pointer";
    case CHARADE_ERR_BOUNDS: return "out of bounds";
    case CHARADE_ERR_CAPACITY: return "capacity exceeded";
    case CHARADE_ERR_INVALID_UTF8: return "invalid UTF-8";
    case CHARADE_ERR_INVALID_ARGUMENT: return "invalid argument";
    case CHARADE_ERR_STATE: return "invalid state";
    case CHARADE_ERR_UNSUPPORTED: return "unsupported operation";
    case CHARADE_ERR_IO: return "I/O failure";
    case CHARADE_AGAIN: return "try again";
    case CHARADE_QUIT: return "quit";
    default: return "unknown status";
    }
}

#endif /* CHARADE_IMPLEMENTATION_ONCE */
#endif /* CHARADE_IMPLEMENTATION */
