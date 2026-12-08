# Components

Fourteen little building blocks for programs that have better things to do than allocate a framebuffer on every keypress. Each component has explicit state, styling and a paint function. Your application owns the model, routes messages, schedules time and decides what to do when somebody presses Enter.

The specimens below are actual Charade ANSI output rendered by ESCapade in an offscreen EGL context. Dream uses `#262334` with pink, lavender and ice-blue accents, and ObelMono Regular (weight 400). The captures use scripted state for repeatability; the snippets show the public compact-first API, not a pixel-for-pixel reconstruction of the gallery. [Capture tools and provenance](tools/dream/README.md).

[Spinner](#spinner) · [Progress](#progress) · [Timer](#timer) · [Stopwatch](#stopwatch) · [Cursor](#cursor) · [Text input](#text-input) · [Text area](#text-area) · [Tabs](#tabs) · [Paginator](#paginator) · [List](#list) · [Table](#table) · [Viewport](#viewport) · [File picker](#file-picker) · [Help and key bindings](#help-and-key-bindings)

## Before we paint

All examples use the same `charade_paint` facade. `*_paint` targets compact or inline storage; `*_view` is the older inline-only wrapper. The following is a complete, one-frame compact ANSI program. Replace the marked call with any of the component snippets below, then compile it with the command that follows. The sample includes the implementation exactly once.


```c
#define CHARADE_IMPLEMENTATION
#include "charade_components.h"
#include "charade_compact_screen.h"
#include <stdio.h>

#define W 64u
#define H 16u
#define S(literal) {literal, sizeof(literal) - 1u}
#define TRY(call) do { \
    charade_status st = (call); \
    if (st != CHARADE_OK) { \
        fprintf(stderr, "charade: %d at line %d\n", st, __LINE__); \
        return 1; \
    } \
} while (0)

static charade_cell8 front[W * H], back[W * H];
static charade_style styles[128];
static charade_glyph_entry glyphs[128];
static uint32_t style_slots[256], glyph_slots[256];
static char output[65536];

static charade_status sink(void *ctx, const char *data, size_t len)
{
    return fwrite(data, 1, len, (FILE *)ctx) == len
        ? CHARADE_OK : CHARADE_ERR_IO;
}

int main(void)
{
    charade_compact pool;
    charade_compact_screen screen;
    charade_paint paint;
    charade_caps caps = {0};
    caps.utf8 = true;
    caps.color = CHARADE_PROFILE_TRUECOLOR;

    TRY(charade_compact_init(&pool, styles, 128, style_slots, 256,
                             glyphs, 128, glyph_slots, 256));
    TRY(charade_compact_screen_init(&screen, &pool,
        front, W * H, back, W * H, W, H, 0, NULL,
        output, sizeof output, caps, sink, stdout));
    TRY(charade_paint_init(&paint, &screen.back));

    /* Replace this line with a component snippet. */
    TRY(charade_paint_text(&paint, 1, 1, "Hello", 5,
                           charade_style_new(), NULL));

    TRY(charade_compact_screen_present(&screen));
    TRY(charade_compact_screen_shutdown(&screen));
    return 0;
}
```

```sh
cc -std=c11 -pedantic -Wall -Wextra -Werror -O2 \
    -Iinclude component.c -lm -o component
./component
```

These are one-frame examples. In a real app, initialize state once, keep borrowed data and caller-owned storage valid, update on input or elapsed time, and repaint changed regions before presenting. See [`examples/counter.c`](examples/counter.c) and [`examples/lab.c`](examples/lab.c) for a runtime loop and an interactive application. No widget owns a thread or allocates behind your back. A paint can partially modify the back canvas before returning an error; handle the error before presenting. The common scaffold intentionally omits damage tracking to keep the first example short; [compact rendering](docs/P2.md) shows the retained path.


## Spinner

![Spinner — actual Dream component capture](docs/media/dream/spinner.gif)

A clock-driven sequence of borrowed frames. The default spinner uses Braille; supply your own `charade_str` array for other sequences. Step with elapsed milliseconds, not absolute timestamps.

```c
charade_spinner spinner;
TRY(charade_spinner_default(&spinner));
spinner.style = charade_style_fg(charade_style_new(),
                                 charade_color_rgb(255, 106, 213));
TRY(charade_spinner_step(&spinner, 120));
TRY(charade_spinner_paint(&spinner, &paint, 1, 1));
```

Keep custom frames alive for the spinner lifetime. The host schedules the next redraw; no timer is created by the spinner.


## Progress

![Progress — actual Dream component capture](docs/media/dream/progress.gif)

A solid or two-endpoint RGB progress bar. Width includes the optional percentage readout; progress is a fraction from 0 to 1 (clamped, with NaN rejected).

```c
charade_progress progress;
TRY(charade_progress_init(&progress, 43));
progress.gradient = true;
progress.gradient_from = charade_color_rgb(255, 106, 213);
progress.gradient_to = charade_color_rgb(148, 208, 255);
TRY(charade_progress_set(&progress, 0.68));
TRY(charade_progress_paint(&progress, &paint, 1, 1));
```

The gallery adds an application-owned five-color ramp. The stock component interpolates two endpoint colors per filled cell; animate the fraction with `charade_anim.h` or a host clock. Custom full/empty glyph strings are borrowed.


## Timer

![Timer — actual Dream component capture](docs/media/dream/timer.gif)

A countdown with explicit start, stop, reset and timeout state. The timer counts down only while running.

```c
charade_timer_component timer;
TRY(charade_timer_component_init(&timer, 1, 5000, 100));
TRY(charade_timer_component_start(&timer));
TRY(charade_timer_component_step(&timer, 1250));
TRY(charade_timer_component_paint(&timer, &paint, 1, 1));
```

Use `timer.timed_out` to decide what happens next. Alternatively route `CHARADE_MSG_TICK` messages with the matching ID to `charade_timer_component_update`; the first matching tick establishes its time baseline. Do not also step the same time interval manually.


## Stopwatch

![Stopwatch — actual Dream component capture](docs/media/dream/stopwatch.gif)

The count-up counterpart to the timer. It stores elapsed milliseconds, not wall-clock time.

```c
charade_stopwatch watch;
TRY(charade_stopwatch_init(&watch, 2));
TRY(charade_stopwatch_start(&watch));
TRY(charade_stopwatch_step(&watch, 3420));
TRY(charade_stopwatch_paint(&watch, &paint, 1, 1));
```

Stop pauses the watch; reset clears elapsed time without changing its running flag. Matching tick messages can drive `charade_stopwatch_update` instead of direct steps. The application provides monotonic time.


## Cursor

![Cursor — actual Dream component capture](docs/media/dream/cursor.gif)

A virtual blinkable cursor, shared by the editors. It paints a grapheme with the cursor style only while focused and visible.

```c
charade_cursor cursor;
TRY(charade_cursor_init(&cursor));
TRY(charade_cursor_focus(&cursor, true));
TRY(charade_paint_text(&paint, 1, 1, "hello ", 6,
                       charade_style_new(), NULL));
TRY(charade_cursor_step(&cursor, 100));
TRY(charade_cursor_paint(&cursor, &paint, 6, 1, " ", 1));
```

Repaint the underlying cell when it becomes invisible. For a real terminal cursor, use the screen cursor API; editor cursor-position queries return coordinates relative to the component.


## Text input

![Text input — actual Dream component capture](docs/media/dream/textinput.gif)

A single-line, grapheme-aware editor with insertion/deletion, paste, horizontal scrolling, word operations, placeholder and an optional echo mask.

```c
charade_textinput input;
char buffer[128];
TRY(charade_textinput_init(&input, buffer, sizeof buffer));
input.width = 28;
input.prompt = (charade_str)S("> ");
input.placeholder = (charade_str)S("Search");
TRY(charade_textinput_set(&input, "straylight", 10));
TRY(charade_cursor_focus(&input.cursor, true));
TRY(charade_textinput_paint(&input, &paint, 1, 1));
```

Keep the writable buffer alive; capacity includes the terminating NUL. Route keys and paste to `charade_textinput_update` only when this input owns focus. The host owns submission, validation and suggestions.


## Text area

![Text area — actual Dream component capture](docs/media/dream/textarea.gif)

A multiline editor with grapheme-aware movement, paste, logical-line scrolling and a caller-owned buffer.

```c
charade_textarea area;
char buffer[256];
static const char initial[] = "Dream in color.\nOne frame at a time.";
TRY(charade_textarea_init(&area, buffer, sizeof buffer));
area.width = 32;
area.height = 4;
TRY(charade_textarea_set(&area, initial, sizeof initial - 1));
TRY(charade_cursor_focus(&area.cursor, true));
TRY(charade_textarea_paint(&area, &paint, 1, 1));
```

Send focused messages to `charade_textarea_update`. Layout is by logical line, not soft wraps. Undo, rich selection, clipboard and suggestion systems are application work.


## Tabs

![Tabs — actual Dream component capture](docs/media/dream/tabs.gif)

Horizontal navigation with keyboard and direct mouse selection. The active index is part of the model, so changing panels does not require parsing the view.

```c
static const charade_str names[] = {
    S("Overview"), S("Activity"), S("Logs")
};
charade_tabs tabs;
TRY(charade_tabs_init(&tabs, names, 3));
tabs.active = 1;
tabs.active_style = charade_style_bg(charade_style_new(),
                                     charade_color_rgb(173, 140, 255));
TRY(charade_tabs_paint(&tabs, &paint, 1, 1));
```

Keep the name array and strings alive. Route navigation messages to `charade_tabs_update`; translate mouse coordinates into the component coordinate system when necessary. The application chooses which content is visible.


## Paginator

![Paginator — actual Dream component capture](docs/media/dream/paginator.gif)

Page arithmetic and a compact dot or numeric indicator. Pages are zero-indexed.

```c
charade_paginator paginator;
TRY(charade_paginator_init(&paginator, 47, 10));
TRY(charade_paginator_set_page(&paginator, 2));
TRY(charade_paginator_paint(&paginator, &paint, 1, 1));
```

Use `charade_paginator_pages` for the page count and `CHARADE_PAGINATOR_NUMERIC` for the numeric renderer. Route navigation via `charade_paginator_update`. The application slices its own data; this is not a data source.


## List

![List — actual Dream component capture](docs/media/dream/list.gif)

A navigable list with title, description, selection, status and fuzzy-subsequence filtering. Visible indices are caller-provided scratch; they refer to the original item array.

```c
static const charade_list_item items[] = {
    {S("Dream"), S("Pink / lavender / ice"), 1, true},
    {S("Sunset"), S("Teal / coral / gold"), 2, true}
};
size_t visible[2];
charade_list list;
TRY(charade_list_init(&list, items, 2, visible, 2));
list.width = 38;
list.height = 4;
TRY(charade_list_set_filter(&list, "dr", 2));
TRY(charade_list_paint(&list, &paint, 1, 1));
```

Keep items, text, filter query and visible storage alive. Scratch must hold at least the item count. `charade_list_selected` returns a borrowed item or `CHARADE_AGAIN` if none is selected; check the item’s enabled flag before activation. Filtering is not ranked fuzzy search.


## Table

![Table — actual Dream component capture](docs/media/dream/table.gif)

A selectable, vertically scrolling table with explicit column widths in cells. Rows, cells and column titles are borrowed; IDs belong to your application.

```c
static const charade_table_column columns[] = {
    {S("City"), 14}, {S("Country"), 12}
};
static const charade_str a[] = {S("Tokyo"), S("Japan")};
static const charade_str b[] = {S("Delhi"), S("India")};
static const charade_table_row rows[] = {
    {a, 2, 1}, {b, 2, 2}
};
charade_table table;
TRY(charade_table_init(&table, columns, 2, rows, 2));
table.height = 3;
table.selected = 1;
TRY(charade_table_paint(&table, &paint, 1, 1));
```

Use `charade_table_update` for navigation. Height includes the header row. The gallery’s gradient selection and rounded outer border are composed by the application. Automatic sizing and virtualization are not stock features yet. The gallery population numbers are illustrative fixed fixtures.


## Viewport

![Viewport — actual Dream component capture](docs/media/dream/viewport.gif)

A scrollable window onto borrowed UTF-8 text. Useful for logs, documents and other content that has no business fitting in one screen.

```c
static const char document[] =
    "Session opened\nConnected to host\nAtlas ready\nFrame committed";
charade_viewport viewport;
TRY(charade_viewport_init(&viewport, 30, 3));
TRY(charade_viewport_set_content(&viewport, document,
                                 sizeof document - 1));
TRY(charade_viewport_scroll(&viewport, 0, 1));
TRY(charade_viewport_paint(&viewport, &paint, 1, 1));
```

Keep document bytes alive. Use `charade_viewport_update` for keyboard navigation and enable `mouse_wheel` if desired; `charade_viewport_goto` jumps to the top or bottom. Content mutation, rich documents and soft wrapping are host responsibilities.


## File picker

![File picker — actual Dream component capture](docs/media/dream/filepicker.gif)

File navigation without filesystem I/O. The picker borrows a directory listing supplied by the host; it manages selection, hidden-entry visibility and activation requests.

```c
static const charade_file_entry entries[] = {
    {S("include"), 1, true, false},
    {S("README.md"), 2, false, false},
    {S(".git"), 3, true, true}
};
charade_filepicker picker;
TRY(charade_filepicker_init(&picker, entries, 3));
picker.height = 5;
TRY(charade_filepicker_paint(&picker, &paint, 1, 1));
```

Route keys to `charade_filepicker_update`. On `activation_requested`, query `charade_filepicker_selected`, handle the selected entry in the host, then clear the request. Keep entries alive; directory traversal, permissions, sorting and extension filters are not implemented by the picker.


## Help and key bindings

![Help and key bindings — actual Dream component capture](docs/media/dream/help.png)

Render help from the same bindings that drive your input handling. Disabled bindings are omitted; modifiers must match exactly.

```c
static const charade_key_binding bindings[] = {
    {.codes = {CHARADE_KEY_UP}, .code_count = 1, .enabled = true,
     .help_key = S("up"), .help_description = S("move")},
    {.codes = {CHARADE_KEY_ENTER}, .code_count = 1, .enabled = true,
     .help_key = S("enter"), .help_description = S("select")}
};
charade_help help;
TRY(charade_help_init(&help, bindings, 2));
help.width = 40;
TRY(charade_help_paint(&help, &paint, 1, 1));
```

Use `charade_key_binding_matches(&bindings[i], msg)` in the update handler. Set `show_all` for expanded help. Keep bindings and help strings alive; input routing remains explicit. This specimen is static, because the help text has nothing to prove by blinking.


## Put them together

![All fourteen components](docs/media/dream/kitchen.gif)

[Back to Charade](README.md) · [Interactive lab](examples/lab.c) · [API reference](docs/API.md) · [Compatibility and deliberate gaps](docs/COMPATIBILITY.md).
