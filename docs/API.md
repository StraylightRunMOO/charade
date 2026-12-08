# charade C11 API

Include `charade.h` in every consumer. Define `CHARADE_IMPLEMENTATION` before the include in exactly one translation unit. To enable the expanded surface, include `charade_anim.h`, `charade_compose.h`, `charade_flex.h`, `charade_mouse.h`, and/or `charade_components.h` after `charade.h` in that same implementation unit. Other translation units include declarations only. Link `libm` where required by animation, flex, components, or the platform math library.

The declarations remain valid C++ for optional glue, but the implementation is strict C11. There are no hidden allocations, mutable global terminal modes, implicit threads, or library-owned component documents.

## Errors and ownership

Every fallible public operation returns `charade_status`. `CHARADE_OK` means success; `CHARADE_AGAIN` means incomplete input or no readiness; `CHARADE_QUIT` is an intentional loop termination. Capacity, bounds, state, UTF-8, argument, I/O, and null failures are distinct. `charade_status_string()` returns static text for diagnostics.

The library never frees caller storage and never retains a temporary input pointer after the documented call, except for explicitly borrowed data such as border glyphs, backend/context pointers, component text/items/rows/entries, flex callback contexts, and layer canvas pointers. Each borrowed object must remain valid and unchanged where the relevant contract requires it. A canvas's cells must remain valid and unmodified outside the API until the canvas is no longer used. Restrict-qualified source, destination, node, and scratch buffers must not alias.

## Output accumulators

- `charade_out_init(out, data, cap)` initializes a bounded byte sink. `data == NULL` is valid only for a sizing pass with `cap == 0`.
- `charade_out_write(out, data, len)` appends bytes and preserves the required length in `out->len`. On overflow it copies only the fitting prefix and records `CHARADE_ERR_CAPACITY`.
- `charade_out_byte()` and `charade_out_format()` are byte and fixed-buffer formatting helpers. Formatting demand above 127 bytes returns capacity failure rather than allocating.
- `charade_out_finish()` NUL-terminates when spare capacity exists and returns the first error. Successful exact-fit output is an unterminated byte span (`len == cap`); on error the buffer may be truncated for a diagnostic NUL terminator. The terminator is not counted in `len`.

## UTF-8 and terminal text

### `charade_utf8_decode`

Decodes exactly one scalar and reports bytes consumed. It rejects stray continuation bytes, overlong encodings, UTF-16 surrogates, values above U+10FFFF, and invalid continuation patterns. Truncated prefixes return `CHARADE_AGAIN`.

### `charade_codepoint_width`

Returns 0 for combining/format scalars, 1 for narrow printable scalars, 2 for wide/emoji ranges, and -1 for controls or invalid scalar values. Width is terminal-cell width, not character count.

### `charade_grapheme_next`

Returns one common extended grapheme starting at `offset`. The implementation joins combining/format scalars, emoji modifiers, variation selectors, ZWJ plus the following scalar, and pairs of regional indicators. Invalid bytes become a one-byte U+FFFD cluster so drawing always progresses. End of input returns `CHARADE_AGAIN`.

### `charade_text_measure` / `charade_text_width`

Measure display columns and physical lines. Newline advances height; carriage return is ignored. `charade_text_width()` returns the widest physical line, not the sum of all lines.

## Color

`charade_color_default()`, `charade_color_ansi()`, `charade_color_indexed()`, and `charade_color_rgb()` construct value-type colors. `charade_color_parse()` accepts `#rgb`, `#rrggbb`, and `ansi0` through `ansi255`.

`charade_xterm256_rgb()` maps any palette index to its standard sRGB triplet. `charade_xterm256_from_rgb()` chooses between the 6×6×6 cube and grayscale ramp using squared RGB error. `charade_ansi16_from_rgb()` searches the standard 16-color table. These are deterministic scalar operations and require no tables beyond static constants.

`charade_color_profile_detect(term, colorterm)` recognizes truecolor/24-bit `COLORTERM`, `256color`, dumb/mono `TERM`, and otherwise selects ANSI-16. Applications with terminal databases or Notcurses detection should override this heuristic.

For perceptual matching, `charade_chroma.h` provides a caller-cached CIE Lab palette and CIE76 lookup. For SIMD quantization, `charade_chromacrusher.h` builds a standard xterm palette for ChromaCrusher.

## Character styles

`charade_style_new()` returns all-default values. The following functions return modified copies and never mutate shared global state:

```c
charade_style_fg(style, color);
charade_style_bg(style, color);
charade_style_underline_color(style, color);
charade_style_attributes(style, CHARADE_ATTR_BOLD | CHARADE_ATTR_ITALIC, true);
```

`charade_style_equal()` compares semantic fields. `charade_sgr()` emits a full reset, requested attributes, foreground, background, and underline color. `charade_sgr_transition()` emits nothing when styles are equal and otherwise emits the new complete style. A full reset on change favors correctness over minimal SGR byte count.

## Canvas

### Initialization, windows, clearing, fill, and clone

`charade_canvas_init()` binds cells, width, height, and stride. A zero stride means width. Overflow in `stride × height × sizeof(charade_cell)` is rejected. Caller must actually supply the backing array, initialized before individual drawing operations; init alone does not initialize cells. `charade_canvas_clear()` writes styled ASCII spaces to all visible cells; `charade_canvas_clear_transparent()` writes zero-length transparent cells while retaining the default style. Transparency matters during composition, not direct ANSI presentation.

`charade_canvas_window()` creates a shared-buffer view into an existing canvas. Its rectangle must lie completely within the parent; it does not copy or own cells. The parent must outlive the window and must not be resized or re-bound while the view is used. Empty windows, including an empty bottom-right rectangle, are valid and have `cells == NULL`. Wide-cell repair may clear a partner immediately outside a view; reserve the entire underlying backing row and account for these changes when tracking damage.

`charade_canvas_fill()` fills a clipped rectangle with one styled grapheme. Wide graphemes advance by their display width so they cannot overwrite their own continuation cells; a wide glyph that cannot fit at the clipped right edge is skipped. `charade_canvas_clone()` copies an equal-sized grid, preserving text, style, and continuation cells. Restrict-qualified source and destination canvases must not share cells; use a window and normal canvas writes only when the operation explicitly permits shared storage.

### Graphemes and text

`charade_canvas_put()` places exactly one grapheme. A wide grapheme uses an owner cell plus a continuation cell. Writes through either half repair the orphaned other half. Edge-clipped wide glyphs leave the canvas unchanged. Oversized or multi-grapheme input is rejected. One malformed byte becomes U+FFFD; a standalone zero-width cluster or C0/C1/bidi formatting control is skipped. The cluster scanner uses a bounded approximation of extended grapheme segmentation; it is not a complete UAX #29 implementation. Width uses the built-in tables and may disagree with external terminals. Single-cell placement permits source text within the cell being overwritten; longer drawing/fill/clone/blit inputs must not alias modified storage unless explicitly stated.

`charade_canvas_draw_text()` draws UTF-8 with LF, CR and CRLF line breaks, and four-column tab stops relative to the text origin. The optional `next_x` receives the final pen column. Drawing is clipped; crossing an edge is not an error.

`charade_canvas_blit()` copies visible owner cells with clipping and wide-cell repair. Source and destination are `restrict` and must not alias.

### Blocks

`charade_box_style_new()` returns an auto-sized, unbordered block. Margins consume the supplied rectangle first. Border and padding then consume the remaining frame. `width` and `height` are content dimensions; zero selects available width or natural wrapped height. `max_width` and `max_height` cap content dimensions.

Borders: none, plain, rounded, double, thick, and ASCII. Assigning a custom `border` with non-NULL top glyph overrides built-in lookup. All eight glyphs must be valid, printable, single-column clusters. Glyph strings are borrowed and must remain alive during drawing. Text is clipped to the content box, not the outer canvas.

Wrapping: none, character, or word. Word wrap uses the last ASCII space that fits. Horizontal alignment applies per wrapped line. Vertical alignment applies when natural content is shorter than the selected content height. Clipped content retains the first lines.

### Joins

`charade_join_horizontal()` and `charade_join_vertical()` blit an array of source canvases into a destination. Alignment uses the maximum opposite dimension. The destination is not implicitly cleared.

## Differential ANSI screen

`charade_screen_init()` binds two distinct cell arrays, output storage, capabilities, and an optional writer. `charade_screen_canvas()` exposes the back canvas. Call `charade_screen_begin()`, draw, then `charade_screen_present()`.

A successful present swaps front/back. Both screen arrays must be disjoint, correctly sized and opaque; use transparent cells only on source layers. Direct cell writes must be valid UTF-8, a single printable cluster and canonical width/continuation pairs; presentation checks the grid before emitting. Caller must not mutate the presented front or change the grid descriptors behind the renderer. Formatting or validation failure leaves front and terminal untouched. The first present enables terminal modes; `charade_screen_invalidate()` forces a redraw without re-entering alternate screen or re-enabling modes. `frame`, `changed_cells`, and `emitted_bytes` update on successful presentation.

A write callback must consume all bytes or return an error. Any non-OK sink result is treated as an uncertain stream: no swap, invalid front, and subsequent present/shutdown returns `CHARADE_ERR_STATE` without calling the sink. The caller must first reset/reconnect the underlying terminal to a known normal mode and parser state, then call `charade_screen_recover()`; the next present reinitializes modes and redraws. `recover` does not itself reset the physical stream. For manual and program-run failures the host owns transport recovery and terminal/termios restoration. This deliberately avoids guessing whether a partial escape sequence was accepted.

`charade_screen_resize(screen, front, front_cap, back, back_cap, width, height, stride)` binds caller-owned disjoint arrays with capacities in cells, not bytes. Zero stride means width. Successful resize clears both grids, invalidates the front and old views, and hides an out-of-bounds requested cursor; modes remain unchanged. Failure leaves the old state intact. Both arrays must remain alive until the next successful rebind or shutdown. Call between frames on the same thread. `charade_program_resize` also queues a `CHARADE_MSG_RESIZE` and sets dirty, atomically refusing if the event queue is full. Applications detect resize and provide storage; no allocator or signal handler is installed.

`charade_screen_set_cursor()` requests a real terminal cursor at a zero-based back-buffer coordinate, with visibility and a DECSCUSR shape. A visible cursor outside the grid returns `CHARADE_ERR_BOUNDS`. Presentation emits the shape, one-based terminal position, and visibility after drawing; without a request, the cursor is shown at its existing position. `examples/editor.c` combines component cursor queries with tick-driven blink.

`charade_screen_shutdown()` resets SGR and requested cursor shape and disables mouse, paste, and alternate-screen modes when the stream is known. It is required for applications using manual steps; `charade_program_run()` calls it automatically. On an uncertain stream, reset the transport/terminal externally as described above.

## Input parser

`charade_input_init()` resets all incremental state. `charade_input_feed()` consumes arbitrary byte chunks into a caller message array. A split UTF-8 scalar or terminal sequence is retained between calls. `written` always reports messages produced by that call. If the array fills, the legacy function returns `CHARADE_ERR_CAPACITY` without reporting consumed bytes; do not retry the entire chunk. Use `charade_input_feed_ex()` for resumable decoding: `consumed` and `written` identify accepted bytes and messages, and `CHARADE_AGAIN` means retry only the unconsumed suffix with available output capacity.

Recognized input includes ASCII and Unicode runes, Ctrl keys, Alt-rune, Enter, Tab, Backspace, arrows, Home/End, Insert/Delete, Page Up/Down, F1–F12, focus in/out, SGR mouse press/release/motion/wheel, and bracketed paste. `charade_input_flush()` resolves standalone Escape after the application's escape timeout. The program runtime applies a 10 ms timeout automatically.

Paste is copied into a bounded message. Excess bytes are consumed and marked `truncated`; they are never allowed to overrun storage. Overlong CSI is discarded through the final byte or cancellation; ESC starts a new sequence. Unknown private CSI is ignored. Single-line inputs reject multiline, C0/C1 and bidi controls transactionally (`CHARADE_ERR_INVALID_ARGUMENT`); malformed UTF-8 is `CHARADE_ERR_INVALID_UTF8`. Oversized/truncated paste is a capacity error.

## Commands and timers

`charade_cmd_push()` appends by value and reports overflow. Constructors:

- `charade_cmd_quit()` — terminate after the current update.
- `charade_cmd_tick(id, delay)` — one-shot message. ID zero requests a generated ID.
- `charade_cmd_every(id, interval)` — repeating message; zero interval is invalid.
- `charade_cmd_cancel(id)` — deactivate a known timer; unknown IDs are harmless.
- `charade_cmd_custom(fn, ctx)` — synchronously invoke a nonblocking callback returning zero/one message, `CHARADE_AGAIN`, or `CHARADE_QUIT`.

Push several commands to model Bubble Tea's batch behavior. Work that can block belongs in a suspenders fiber or external job system; completion should cross into the UI through an explicit channel and same-thread `charade_program_send()`.

## Program

`charade_program_init()` validates and binds a complete `charade_program_config`. Required fields are update, view, events, commands, two cell arrays, and output. Read storage is required when the backend supplies `read`. Timer storage is optional.

`charade_program_step(program, timeout_ms)` performs initialization once, polls/reads, resolves Escape, schedules due ticks, drains events, harvests commands, and redraws a dirty model. A timeout of zero is nonblocking; -1 uses the next timer or backend blocking behavior. `charade_program_send()` enqueues same-thread messages. `charade_program_quit()` and `charade_program_cancel_timer()` provide direct control.

`charade_program_run()` loops until quit or error and restores the screen. For manual loops:

```c
for (;;) {
    charade_status status = charade_program_step(&program, 0);
    if (status == CHARADE_QUIT) { status = charade_screen_shutdown(&program.screen); break; }
    if (status != CHARADE_OK) { (void)charade_screen_shutdown(&program.screen); break; }
    /* Other nonblocking application work. */
}
```

Canvas dimensions are fixed by the caller storage. A resize message informs the model; it does not magically enlarge the arrays. Reinitialize with larger storage or use a maximum-size static buffer and a clipped logical viewport.

## POSIX and Notcurses

Compile POSIX consumers with `_POSIX_C_SOURCE=200809L`, define `CHARADE_POSIX_IMPLEMENTATION` in one translation unit, and include `charade_posix.h`. `charade_posix_init()` optionally enters raw mode; `charade_posix_restore()` restores exact termios state. `charade_posix_backend()` supplies poll/read/write/monotonic callbacks. `charade_posix_window_size()` wraps `TIOCGWINSZ`.

Include `charade_notcurses.h` and link Notcurses to use `charade_notcurses_init()`, `charade_notcurses_present()`, `charade_notcurses_size()`, and `charade_notcurses_shutdown()`. This adapter renders a canvas through the standard plane and currently leaves input to the application or POSIX parser.

## Animation and easing

Include `charade_anim.h` after `charade.h`. All times are milliseconds and all scalar calculations use `double`; link `libm` where required.

- `charade_lerp(a,b,t)` deliberately does not clamp `t`.
- `charade_ease_apply(kind,t)` clamps normalized progress to `[0,1]`; NaN maps to zero and an invalid kind falls back to linear. The enum supplies linear, quadratic, cubic, sine, exponential, circular, back, elastic, and bounce curves.
- `charade_tween_init()` rejects nonfinite endpoints/durations, negative durations, and invalid easing values. `charade_tween_step()` advances relative time; `charade_tween_seek()` uses absolute time; `charade_tween_value()` does not advance. Negative or NaN steps make no progress, and an infinite step completes the tween. Zero duration yields `to`.
- `charade_spring_init()` requires a finite initial value, positive finite frequency, and nonnegative finite damping ratio. The initial target equals the initial value, so call `charade_spring_set_target()` to create motion.
- `charade_spring_step()` evaluates the closed-form underdamped, critically damped, or overdamped solution. It therefore does not accumulate a fixed numerical integrator's error and may be called with varying frame intervals. Nonpositive/NaN steps leave value and velocity unchanged; an infinite step snaps to rest at the target.
- `charade_spring_settled()` tests both position and velocity against caller-supplied nonnegative tolerances.

`charade_animator` binds a caller-owned `charade_motion` array. IDs must be nonzero. Starting an existing active ID replaces that slot; otherwise the first inactive slot is used, and exhaustion returns `CHARADE_ERR_CAPACITY`. `charade_animator_step()` advances every active slot and returns the number still active. Completed tweens and settled springs become inactive. Consequently `charade_animator_value()` returns `CHARADE_AGAIN` for both absent and inactive IDs; retain a model's final value separately if it is needed after completion. Cancellation is idempotent for unknown IDs.

## Layered composition

Include `charade_compose.h`. A `charade_layer` borrows a canvas and adds signed `x`, `y`, and `z` coordinates, an application ID, and visibility. Zero-length source cells are transparent; continuation cells are never emitted independently.

`charade_compositor_init()` binds layer and `uint32_t` order arrays. `order_cap >= count` is mandatory, and the layer count must fit `uint32_t`. `charade_compositor_compose()` performs stable insertion ordering by `z`: equal-z layers retain array order, with later layers painted later. Signed coordinates are clipped with wide-cell boundary checks. The destination is not implicitly cleared. `composed_cells` reports successful owner-cell copies for the latest composition.

`charade_compositor_hit()` is independent of prior composition. It scans visible layers directly, ignores transparent cells, and selects the topmost `z`; later array entries win equal-z hits. Success returns the layer ID and local unsigned coordinates. No hit returns `CHARADE_AGAIN`. Invisible layers and null layer canvases do not receive hits; composition still rejects a null canvas on a visible layer.

## Flex-style layout

Include `charade_flex.h`. This is a terminal-cell flex solver, not CSS or Cassowary. Node indices and `CHARADE_FLEX_NIL` links form an application-owned tree. `charade_flex_node_init()` creates an automatic row node with shrink 1. `charade_flex_add_child()` appends links and rejects invalid indices, cycles, and multiple parents.

Nodes support:

- row/column direction;
- explicit width/height, automatic dimensions, and automatic or explicit `basis`;
- nonnegative grow/shrink factors;
- min/max constraints, with zero max meaning unlimited;
- top/right/bottom/left margins and padding, plus child gap;
- start/end/center, space-between/around/evenly justification;
- automatic/start/center/end/stretch cross-axis alignment and per-child override;
- signed `left`/`top` absolute children;
- intrinsic leaf measurement through `charade_flex_measure_fn` and an opaque context.

`charade_flex_measure_text()` adapts a borrowed `charade_str *` context to the core terminal text measurement. Custom callbacks return a `charade_extent` in cells and must not mutate the node tree during layout.

`charade_flex_layout()` writes computed rectangles into the root and descendants. `work->items` must have capacity for the largest direct-child count, while `work->stack` must have capacity for all nodes that can be traversed. The simplest safe choice is `count` for both. Nodes, items, and stack storage must be disjoint where `restrict` requires it. The solver is nonrecursive and performs grow/shrink distribution with min/max freezing and redistribution. Capacity, malformed links, arithmetic overflow, and callback failures are returned explicitly; no temporary tree or line vector is allocated.

The algorithm implements the documented terminal subset, not CSS intrinsic sizing, wrapping flex lines, baseline alignment, percentages, or a general constraint language. `examples/dashboard.c` shows the complete scratch setup.

## Mouse gesture tracking

Include `charade_mouse.h`. The core parser produces raw `CHARADE_MSG_MOUSE` messages; `charade_mouse_tracker` converts them into owned-by-value move, press, release, click, double-click, drag-start, drag, drag-end, wheel, enter, and leave events.

`charade_mouse_tracker_init()` selects a 300 ms double-click window and two-cell Manhattan drag threshold. Both are public configuration fields. `charade_mouse_tracker_reset()` clears tracking history while preserving those thresholds.

`charade_mouse_hit_regions()` searches enabled rectangles in reverse order, so the last equal target wins. No region returns `CHARADE_AGAIN`. A region ID of zero is valid at the hit-test layer, but derived events also use zero to mean untargeted; prefer nonzero application IDs.

`charade_mouse_tracker_track()` consumes exactly one mouse message and an application timestamp. It is transactional with respect to tracker state: it works on a copy and commits only after every derived event fits. On any error, tracker state is unchanged and `written` is zero. The event output array may contain a partial prefix after capacity failure and must be ignored. Supply enough capacity for the worst-case enter/leave plus gesture sequence or retry with larger storage. Non-mouse messages and invalid button/kind values are rejected.

The double-click test requires the same button and coordinates within the configured interval. Drag distance is measured from the press position. The tracker does not hit-test compositor layers automatically; use `charade_compositor_hit()` or a region list maintained by the model.

## Stock components

Include `charade_components.h` after `charade.h`. All components are plain C values with explicit `init`, `update`/`step`, and `view` operations as applicable. No component allocates, owns a document, creates a thread, reads the filesystem, or schedules a command implicitly. A view clips to the destination canvas; malformed internal state and insufficient caller storage return errors rather than asserting.

### Shared storage contract

- `charade_str` text, spinner frames, help bindings, tab names, list items, table columns/rows/cells, viewport content, and filepicker entries are borrowed.
- `charade_textinput` and `charade_textarea` borrow a writable byte buffer and capacity. Their `len`, cursor, view, and limit fields refer to that storage. Keep the buffer alive and do not mutate it behind the component.
- `charade_list` additionally borrows a `size_t` visible-index array. Its capacity bounds filtering results.
- Caller-owned arrays may be replaced at safe model boundaries by reinitializing the component. Do not reset an arena while any component still references its contents.
- Components expose style and behavior fields for direct value-type configuration. Initialize first, then override fields; do not hand-zero an already active component without preserving required pointers and capacities.

### Keys, help, cursor, and tabs

`charade_key_binding` stores up to four key codes and eight Unicode runes inline with exact modifier matching and borrowed help strings. Disabled bindings never match. `charade_key_is()` is the one-code/rune convenience predicate.

`charade_help` renders enabled bindings horizontally or as expanded multi-line help, with a configurable width and separator styles. `charade_tabs` borrows names and supports keyboard and direct mouse selection.

`charade_cursor` implements focus and blink state. `charade_cursor_step()` consumes elapsed milliseconds; focus changes reset blink and make the cursor visible. `charade_cursor_view()` draws a styled grapheme only when focused and visible. Editors also expose logical cursor coordinates for `charade_screen_set_cursor()`.

### Spinner, progress, paginator, timer, and stopwatch

`charade_spinner_init()` borrows a nonempty frame array and requires a nonzero interval. `charade_spinner_default()` uses static Braille frames. Step with elapsed time; large steps advance by the whole interval count.

`charade_progress` renders solid or RGB-gradient bars with custom full/empty graphemes and optional percentage. `charade_progress_set()` rejects NaN and clamps finite or infinite values to `[0,1]`; animation remains external and can feed a spring or tween value into the model before calling it.

`charade_paginator` derives page count from total items and items per page. It supports direct bounded page selection, keyboard updates, dots, and numeric rendering.

`charade_timer_component` and `charade_stopwatch` can either consume matching tick IDs or be stepped directly with elapsed milliseconds. The timer tracks duration, remaining time, running state, and timeout; the stopwatch tracks elapsed time. Starting/stopping/resetting does not create a charade command—use `charade_cmd_every()` or the host clock explicitly and route only matching IDs.

### Textinput and textarea

Both editors operate on UTF-8 grapheme boundaries rather than bytes for cursor movement and deletion. They support insertion, replacement/paste validation, character limits, home/end, word operations, placeholders, focus/blink state, and scrolling. Replacement and paste operations commit only on success, leaving the previous content intact on failure.

`charade_textinput` is single-line, horizontally scrolled, and supports password echo through its `echo` byte. Echo rendering follows visible grapheme width rather than assuming one byte per column. `charade_textinput_set()` and `_clear()` replace content explicitly.

`charade_textarea` provides multi-line logical-line editing with vertical and horizontal scrolling and a preferred vertical-navigation column. **It does not soft-wrap logical lines.** Long lines scroll horizontally. `charade_textarea_set()` replaces content transactionally.

`charade_textinput_cursor_position()` and `charade_textarea_cursor_position()` return visible component-relative coordinates. Add the component's screen origin before calling `charade_screen_set_cursor()`; see `examples/editor.c`.

### List, table, viewport, and filepicker

`charade_list` borrows `charade_list_item` entries containing title, description, application ID, and enabled state. It supports selection, scrolling, and fuzzy-subsequence filtering into the caller's visible-index array. Filtering is not a ranked Bubbles-compatible fuzzy engine. `charade_list_selected()` returns the selected borrowed item or an explicit no-selection result.

`charade_table` borrows fixed-width columns and rows of `charade_str` cells. It provides keyboard selection and vertical scrolling with independent header, row, and selected styles. Rows may carry application IDs; cell arrays remain host-owned.

`charade_viewport` borrows immutable UTF-8 content and supports horizontal/vertical offsets, explicit scroll deltas, goto top/bottom, percent calculation, keyboard input, and optional wheel input. Replacing content requires `charade_viewport_set_content()` so offsets can be validated.

`charade_filepicker` borrows host-populated file entries and implements hidden-entry visibility, navigation, selection, and scrolling. Enter marks `activation_requested`; the host interprets the selected entry, performs directory changes or file activation, clears the request, and supplies refreshed entries. The library performs no filesystem I/O and supplies no extension filter, permission dialog, or directory stack.

For the upstream feature boundary, see `COMPATIBILITY.md`. For complete initialization patterns, see `examples/components.c`.

### Painted layer ownership

`charade_compositor_compose_indexed()` optionally records a packed `width × height` array of `uint32_t` layer indices; `UINT32_MAX` means no painted owner. It uses the same draw order as ordinary composition and clears ownership for wide partners erased by a later layer. `charade_compositor_hit_painted()` returns the layer ID and local position from the map; clipped and erased halves do not hit. Pass the same dimensions, map and unchanged layer geometry from the last successful indexed composition. The caller owns and maintains the arrays; initialize the destination and keep storage disjoint. Discard partial results on error. Existing `charade_compositor_hit()` is a logical hit independent of destination, not an exact paint oracle.

## P1 rendering contracts

- Public cell storage remains checked at ANSI presentation. Byte-identical rows can share validation; a raw byte comparison is only a sufficient equality test, not a canonical representation guarantee. The front snapshot is library-maintained: do not change it externally.
- `charade_canvas_fill()` snapshots the input grapheme before modifying the target; repeated cells and wide pairs are expanded by nonoverlapping copies.
- `charade_canvas_blit()` and compositor composition require initialized, disjoint backing storage and canonical source cells. Malformed visible glyphs or wide pairs can return `CHARADE_ERR_INVALID_ARGUMENT` after partial output. Transparent cells and clipped wide halves are skipped.
- Successful unchanged presentation with unchanged cursor state sends no bytes, does not call the writer, and still advances the frame counter and swaps buffers. Cursor state is committed only on successful presentation. The renderer assumes exclusive ownership of the terminal stream and stable capabilities; invalidate or recover as appropriate after an external change.
- The existing bounded Unicode policy remains; ASCII acceleration must not split combining or joiner sequences at non-ASCII boundaries.

## P2 retained rendering and compact cells

See [P2.md](P2.md) for the new damage-map, retained-screen and opt-in native compact renderer APIs, storage contracts and usage.

### P3 final: compact-first runtime

See [P3 final integration](P3_FINAL.md) for `charade_compact_program_init`, `charade_program_init_driven`, stock component `*_paint` functions, `charade_scene_repaint`, percentage edge anchors, and Marionette diagnostics. Existing `*_view` functions and inline program initialization are explicit legacy/reference paths. Recompile clients because public descriptors changed.
