# charade

*All the terminal's a stage.*

**0.1.0-rc1 — local release candidate (numeric API/package version 0.1.0).** Formerly Steep; public identifiers have been renamed without compatibility aliases.

**Styled, message-driven terminal programs in strict C11.** `charade` combines the useful core ideas of Bubble Tea and Lip Gloss with fixed-storage stock components, analytic animation, transparent layer composition, flex-style layout, and stateful mouse gestures. The stb-style headers provide value-type styles, terminal-cell canvases, UTF-8 input, differential ANSI rendering, and an update → command → message → view loop.

No allocator hides behind the API. No global terminal state. No OS thread is created. Cells, events, commands, timers, read storage, and output storage belong to the caller. The portable core requires only libc. Copy both `charade.h` and `charade_damage.h` when vendoring the core; no separately compiled library is required.

<p align="center">
  <a href="COMPONENTS.md"><img src="docs/media/dream/kitchen.gif" alt="Charade kitchen sink: animated stock components rendered by ESCapade" width="840"></a>
</p>

**[Explore the components →](COMPONENTS.md)** — individual animations, usage examples, and the rules of the road. All fourteen stock components, rendered from real Charade output through [ESCapade](https://github.com/StraylightRunMOO/spiritty/tree/feature/charade-x) in ObelMono Regular. No artists were harmed in the making of these screenshots.

[Static preview](docs/media/dream/kitchen.png) · [Lossless animation](docs/media/dream/kitchen.apng) · [Reproduce the captures](tools/dream/README.md).

### Extended graphical presentation (P5)

[![Actual CHARADE-X C software raster gallery](docs/media/effects.png)](docs/media/effects.png)

[Animated reference output](docs/media/effects.gif) · [Wire specification](docs/CHARADE-X.md) · [Effects and client integration contract](docs/CHARADE-X-effects.md) · [P5 verification](docs/P5_VERIFICATION.md).

The optional `charade_x_screen.h` and `charade_fx.h` headers provide variant-aware 8-byte cells, negotiated binary/DCS presentation, and a software reference renderer using caller-supplied glyph coverage. Gradients, transforms, glow and client-local animation preserve logical cell geometry. The core ANSI path remains independent; the optional raster path uses libm. The optional ESCapade bridge and retained GLSL presenter live on its `feature/charade-x` branch; the native production integration has been tested locally as a separate patch. Browser and physical-GPU verification remain outstanding.

The earlier ANSI images are reproducible from the real example binaries with `tools/render_readme_media.py`; they are not hand-drawn interface mockups.

```c
#define CHARADE_IMPLEMENTATION
#include "charade.h"
```

Enable the expanded surface in that same single implementation translation unit:

```c
#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_anim.h"
#include "charade_compose.h"
#include "charade_flex.h"
#include "charade_mouse.h"
#include "charade_components.h"
```

Other translation units include the required declarations without `CHARADE_IMPLEMENTATION`. Link `libm` when using animation or components on platforms that require it.

## Features

- **Bubble Tea-shaped runtime:** model/update/view callbacks, init hook, value-type commands, custom message commands, one-shot and repeating timers, cancellation, fixed-capacity event queues, manual stepping, and a blocking run helper.
- **Lip Gloss-shaped styling:** foreground/background/underline colors, bold, faint, italic, underline, blink, reverse, conceal, strike, overline, padding, margins, horizontal/vertical alignment, wrapping, borders, and canvas joins.
- **Color everywhere:** terminal default, ANSI-16, xterm-256, and 24-bit sRGB; `#rgb`, `#rrggbb`, and `ansiNNN` parsing; exact xterm palette conversion; deterministic RGB degradation.
- **Terminal text:** strict UTF-8 scalar decoding, combining sequences, variation selectors, emoji modifiers, ZWJ emoji, regional-indicator flags, East Asian wide characters, and wide-cell overwrite repair.
- **Input protocols:** UTF-8 keys, Ctrl/Alt/Shift modifiers, arrows, navigation, F1–F12, SS3/CSI, SGR mouse, focus events, bracketed paste with explicit truncation, and standalone Escape disambiguation.
- **Allocation-free frames:** data-oriented cell buffers, caller-owned output accumulation, front/back comparison, cursor-run emission, no-op frame detection, shared-buffer windows, transparent cells, fill/clone helpers, and real DECSCUSR cursor placement.
- **Retained rendering (opt-in):** hierarchical 8×8 damage masks, automatic mutation tracking, exact dirty runs, density-adaptive full comparison, stable canonical canvas and snapshot, constant-time idle check. See `docs/P2.md` for the explicit damage contract.
- **Native compact rendering (preferred for new applications):** 8-byte scalar/interned cells, direct ANSI rendering, clipped views, overlays, retained damage tracking and staged epoch migration. 16-byte inline-short and restricted 4-byte codecs remain experiments. See `charade_compact_screen.h` and `docs/P2.md`; `charade_paint.h`, all stock component `*_paint` functions, and `charade_compact_program.h` form the preferred application path. Legacy `*_view` and inline program APIs remain available as the reference backend.
- **Motion and composition:** eleven easing curves, finite tweens, closed-form damped springs, fixed-capacity animator slots, stable z-ordered transparent layers, and independent topmost-layer hit testing.
- **Layout 2.0:** `charade_layout.h` adds measure/arrange, explicit fixed/auto/fraction grid tracks and spans, nested clipping, cached measurements, generation-gated no-ops, percentage edge anchors, optional constraint islands, and dirty-row scene reconstruction. See [P3 documentation](docs/P3.md).
- **Marionette — independent constraint solver:** `marionette.h` supports required and lexicographic soft constraints with transactional dual-simplex RHS edits; sparse incremental topology changes remain research.
- **Legacy flex-style layout:** nonrecursive row/column solving with grow/shrink/basis, min/max redistribution, gaps, margins, padding, alignment, absolute children, and caller-owned scratch arrays.
- **Mouse gestures:** transactional hover, press/release, click/double-click, drag, wheel, enter, and leave tracking over application regions.
- **Stock components:** key/help, cursor, spinner, progress, paginator, timer, stopwatch, tabs, textinput, textarea, list, table, viewport, and filesystem-independent filepicker.
- **Opt-in backends and integrations:** POSIX.1 raw terminal and polling adapter; Notcurses renderer; chroma perceptual palette matching; ChromaCrusher SIMD quantization; halyard zero-copy document lines; runnable Memento/Suspenders and Telnetty examples.
- **Repository-grade verification:** strict warning builds, ASan/UBSan/TSan options, deterministic regression drivers, optional libFuzzer, native benchmarks, install/export package, CI, reproducible ANSI-derived media, and API documentation.

## Non-goals and compatibility scope

This is an idiomatic C11 design, not a source-compatible Go port and not a bundled replacement for every Charm ecosystem package. It supplies the core programming model and styling/rendering facilities rather than Go channels, implicit goroutines, reflection, or Lip Gloss's complete helper surface. The expanded headers likewise do not emulate Ultraviolet's Cassowary solver or every Bubbles configuration and command API.

`docs/COMPATIBILITY.md` records the upstream audit component by component. Notable intentional limits include logical-line rather than soft-wrapped textarea layout, no built-in filepicker extension filtering or directory I/O, no suggestion engine, no Kitty keyboard protocol, and no Windows Console backend in the repository.

The core Unicode implementation is designed for terminal UI text. It implements common extended-grapheme rules and generated-style width intervals, but it is not a claim of complete, versioned UAX #29 segmentation for every script. Invalid UTF-8 is rejected by the strict decoder; rendering APIs substitute U+FFFD per invalid byte so a corrupt model cannot stall a frame.

## RC1 interactive test drive (POSIX)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/charade_lab
```

Use an ANSI terminal at least 80×24 cells; Tab switches pages, `+`/`-` changes progress, the Editor page supports Unicode editing and single-line paste, Esc/Ctrl-Q exits. The sample uses a fixed logical viewport (resize/relaunch if necessary). It exercises compact storage, Layout 2.0, stock paint components and retained ANSI damage. No CHARADE-X negotiation or GPU is required.

```sh
./build/charade_extended --binary-p5 > /tmp/demo.chx
./build/charade_inspect_x --binary --ansi < /tmp/demo.chx
```

The inspector validates a complete bounded capture and prints the final frame using ANSI fallback styles (or plain text without `--ansi`). It does not replay untrusted raw control sequences or render rich effects. See [RC1 release notes](docs/RC1.md) for the sparse receiver API, measurements, and limitations.

## Quick start: compact-first layout

See [`examples/layout.c`](examples/layout.c) for an end-to-end 8-byte-cell application. New layout/paint applications use `charade_layout.h`, `charade_paint.h`, and `charade_compact_screen.h`; the existing inline canvas remains the reference backend. `charade_paint_init(&paint, &screen.back)` selects compact rendering. `charade_paint_init_inline` explicitly selects the reference canvas. Link `libm` where required for layout snapping and the constraint solver. For message-driven applications, [`examples/counter.c`](examples/counter.c) shows the compact program loop with a POSIX backend. Stock components use `charade_spinner_paint`, `charade_table_paint`, etc. on either facade backend; legacy `*_view` functions are inline wrappers. `charade_scene.h` supplies retained scene reconstruction with a separate invalidation map. See [P3 final integration](docs/P3_FINAL.md).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target charade_layout
./build/charade_layout
```

## Legacy quick start: styled output

```c
#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include <stdio.h>

static charade_status write_stdout(void *ctx, const char *data, size_t len)
{
    FILE *stream = (FILE *)ctx;
    return fwrite(data, 1u, len, stream) == len ? CHARADE_OK : CHARADE_ERR_IO;
}

int main(void)
{
    static charade_cell front[60 * 8], back[60 * 8];
    static char output[131072];
    charade_screen screen;
    charade_caps caps = {0};
    charade_box_style box = charade_box_style_new();
    charade_status status;

    caps.color = CHARADE_PROFILE_TRUECOLOR;
    caps.utf8 = true;
    status = charade_screen_init(&screen, front, back, 60u, 8u, 0u,
                               output, sizeof(output), caps,
                               write_stdout, stdout);
    if (status != CHARADE_OK) return 1;

    box.width = 44u;
    box.height = 2u;
    box.border_kind = CHARADE_BORDER_ROUNDED;
    box.align = CHARADE_ALIGN_CENTER;
    box.valign = CHARADE_ALIGN_CENTER;
    box.text = charade_style_fg(box.text, charade_color_rgb(120u, 220u, 255u));
    box.text = charade_style_attributes(box.text, CHARADE_ATTR_BOLD, true);

    static const char title[] = "Hello, 界面 — zero allocations in the hot path";
    (void)charade_screen_begin(&screen, charade_style_new());
    status = charade_canvas_draw_block(
        charade_screen_canvas(&screen), (charade_rect){2u, 1u, 56u, 6u},
        title, sizeof(title) - 1u, &box);
    if (status == CHARADE_OK) status = charade_screen_present(&screen);
    if (status == CHARADE_OK) status = charade_screen_shutdown(&screen);
    return status == CHARADE_OK ? 0 : 1;
}
```

For production text, prefer a static array plus `sizeof(text) - 1u` rather than a hand-counted byte length. See `examples/styles.c` for the complete form and `examples/counter.c` for an interactive program.

## Quick start: the program model

```c
static charade_status update(void *model_ptr, const charade_msg *msg,
                           charade_cmd_queue *commands, void *ctx)
{
    int *counter = (int *)model_ptr;
    (void)ctx;
    if (msg->type == CHARADE_MSG_KEY) {
        if (msg->as.key.rune == 'q') {
            return charade_cmd_push(commands, charade_cmd_quit());
        }
        if (msg->as.key.code == CHARADE_KEY_UP) ++*counter;
        if (msg->as.key.code == CHARADE_KEY_DOWN) --*counter;
    }
    return CHARADE_OK;
}

static charade_status view(void *model_ptr, charade_canvas *canvas, void *ctx)
{
    int *counter = (int *)model_ptr;
    char text[64];
    int len;
    (void)ctx;
    len = snprintf(text, sizeof(text), "counter: %d — q quits", *counter);
    if (len < 0 || (size_t)len >= sizeof(text)) return CHARADE_ERR_CAPACITY;
    return charade_canvas_draw_text(canvas, 0u, 0u, text, (size_t)len,
                                  charade_style_new(), NULL);
}
```

Initialize `charade_program_config` with zeroed storage and fill every buffer group shown in `examples/counter.c`. `charade_program_step()` never waits unless its backend does; pass `0` for nonblocking integration. `charade_program_run()` drives steps until quit and restores terminal modes on both success and error.

## Build

Requirements: a C11 compiler and CMake 3.16 or newer. The default build has no external dependency.

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
./build/release/bench_charade
./build/release/bench_extras
```

Every build exports `compile_commands.json`. Optimized in-repository targets use `-O3 -march=native` by default. Disable that with `-DCHARADE_NATIVE=OFF` for portable binaries.

Consume directly:

```sh
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native \
  -Icharade/include app.c
```

Or with CMake:

```cmake
add_subdirectory(third_party/charade)
target_link_libraries(my_program PRIVATE charade::charade)
```

Installed packages provide `find_package(charade CONFIG REQUIRED)`, the same `charade::charade` target, and `pkg-config charade`.

### Build options

| Option | Default | Purpose |
|---|---:|---|
| `CHARADE_BUILD_TESTS` | `ON` | Ten focused suites, two deterministic regression drivers, and example smoke tests |
| `CHARADE_BUILD_EXAMPLES` | `ON` | Styled output, components, dashboard, and POSIX counter/editor/motion examples |
| `CHARADE_BUILD_BENCHMARKS` | `ON` | Core and expanded best-of-seven native benchmarks |
| `CHARADE_BUILD_FUZZERS` | `OFF` | Clang libFuzzer target; requires Clang |
| `CHARADE_NATIVE` | `ON` | `-O3 -march=native` for optimized repo targets |
| `CHARADE_COVERAGE` | `OFF` | GCC/Clang coverage instrumentation |
| `SANITIZE` | empty | `address,undefined` or a separate `thread` build |
| `CHARADE_WITH_NOTCURSES` | `OFF` | Notcurses adapter and example |
| `CHARADE_WITH_CHROMA` | `OFF` | Perceptual CIE Lab palette matching |
| `CHARADE_WITH_CHROMACRUSHER` | `OFF` | ChromaCrusher quantization adapter |
| `CHARADE_WITH_HALYARD` | `OFF` | Zero-copy halyard document drawing |
| `CHARADE_WITH_SUSPENDERS` | `OFF` | Real Memento/Suspenders arena, fiber, and channel example |
| `CHARADE_SUSPENDERS_FORCE_POLL` | `OFF` | Use Suspenders' poll backend instead of io_uring/liburing |
| `CHARADE_WITH_TELNETTY` | `OFF` | POSIX loopback-capable Telnetty terminal-session example |
| `CHARADE_FETCH_DEPS` | `OFF` | Fetch optional dependencies instead of finding installed headers |

Explicit dependency roots are available as `CHARADE_MEMENTO_INCLUDE_DIR`, `CHARADE_SUSPENDERS_INCLUDE_DIR`, and `CHARADE_TELNETTY_INCLUDE_DIR`; each points at the directory containing the relevant public header. The default Linux Suspenders path requires liburing. The verified delivery build used `-DCHARADE_SUSPENDERS_FORCE_POLL=ON`; io_uring was not exercised.

### Examples and reproducible media

| Example | Demonstrates |
|---|---|
| `charade_styles` | Color degradation, borders, wrapping, and styled output |
| `charade_counter` | Interactive model/update/view, commands, and timers |
| `charade_components` | The complete stock-component gallery in one 100×36 frame |
| `charade_dashboard` | Flex layout, tween/spring animation, transparent layers, and mouse gestures |
| `charade_editor` | Focus switching, grapheme editing, cursor blink, and real terminal cursor placement |
| `charade_motion --capture` | Seventy-two deterministic ANSI frames with explicit capture markers |
| `charade_suspenders` | Real Memento arenas and Suspenders fibers/channels, when enabled |
| `charade_telnetty [port]` | Real Telnet negotiation and a socket-hosted charade session, when enabled |

Regenerate the checked-in PNG/GIF assets from actual example output:

```sh
python3 tools/render_readme_media.py \
  --components build/release/charade_components \
  --dashboard build/release/charade_dashboard \
  --motion build/release/charade_motion
```

The renderer requires Python, Pillow, and `wcwidth`; regex and DejaVu/Noto fonts improve terminal emulation and glyph fallback. It validates captured UTF-8, interprets ANSI screen operations, and uses the motion example's explicit OSC frame markers rather than arbitrary time slicing.

## StraylightRunMOO integration

The core does not need an allocator, coroutine runtime, or GC, so forcing memento/suspenders/reaper into every terminal application would add machinery without buying safety or throughput. Use them at the application boundary:

- Keep frame storage in static memory or a long-lived arena. Do not reset an arena while a canvas still references it.
- Allocate application models and long-lived documents through the application's normal memento/reaper lifetime policy.
- Drive `charade_program_step()` from a suspenders fiber. Custom commands must stay nonblocking; suspend blocking work in that fiber rather than inside `update()`.
- Keep event and command queues fixed-capacity. A full queue returns `CHARADE_ERR_CAPACITY`; nothing is silently dropped.
- Use `charade_chroma.h` when perceptual nearest-color quality matters. Cache the 256-entry Lab palette during initialization.
- Use `charade_chromacrusher.h` when its measured SIMD lookup beats the small scalar quantizer on your workload.
- Use `charade_halyard.h` for large editable documents. Frame rendering never splits, clones, or extracts the rope.
- Build `examples/suspenders.c` for the verified Memento 3.1.1 / Suspenders 1.2.2 pattern: a long-lived arena owns both grids, a producer fiber sends through a channel, and cleanup precedes `suspenders_shutdown()`.
- Build `examples/telnetty.c` for Telnetty 1.2.1. Telnetty owns protocol framing; the host owns sockets, polling, clocks, pending output, partial writes, and backpressure.

See `docs/STRAYLIGHT.md` for implementation-macro order, exact build flags, lifetime rules, and verified integration status.

## Concept map

| Bubble Tea / Lip Gloss | charade |
|---|---|
| `Model` | Application-owned model pointer plus `charade_init_fn`, `charade_update_fn`, `charade_view_fn` |
| `Msg` | Owned-by-value `charade_msg` with key, mouse, resize, paste, focus, tick, and user payloads |
| `Cmd` | `charade_cmd` pushed into a fixed-capacity `charade_cmd_queue` |
| Multiple commands / batch | Push multiple commands during one update |
| `Tick` / `Every` | `charade_cmd_tick()` / `charade_cmd_every()` and caller timer slots |
| Custom command | `charade_cmd_custom()` returning one message or `CHARADE_AGAIN` |
| `WindowSizeMsg` | `CHARADE_MSG_RESIZE`; query `charade_posix_window_size()` and send on change |
| `Style.Foreground` | `charade_style_fg()` value transformation |
| `Border`, padding, margin | `charade_box_style` and built-in/custom `charade_border` |
| `Width`, `Height`, alignment | `charade_box_style` dimensions and `charade_align` |
| `JoinHorizontal` / `JoinVertical` | `charade_join_horizontal()` / `charade_join_vertical()` over canvases |
| ANSI renderer | `charade_screen` with two caller-owned cell grids |

`charade_program_send()` is same-thread only. Cross-fiber or cross-thread producers must use their own channel and have the UI fiber send/dequeue from that channel. This keeps the library TSan-clean without pretending a plain ring is a concurrent queue.

## Memory contract

For a program with `W × H` cells, reserve at least:

```text
2 × W × H × sizeof(charade_cell)        front + back
E × sizeof(charade_msg)                 event ring
C × sizeof(charade_cmd)                 per-update command queue
T × sizeof(charade_timer)               timer slots
O bytes                               encoded ANSI output
R bytes                               backend read storage
```

`stride` may exceed `width` for cache-friendly or externally imposed row layouts. `charade_canvas`, `charade_screen`, and `charade_program` have 64-byte alignment through a standard C11 aligned member. Hot structures contain no ownership-bearing pointers to library-allocated objects because there are none.

`CHARADE_CELL_TEXT_CAP` defaults to 16 UTF-8 bytes per cluster and may be increased before inclusion for unusually long ZWJ sequences. `CHARADE_PASTE_CAP` defaults to 256 bytes per paste message; large paste streams should be consumed through a custom backend or reassembled by the model.

## Renderer behavior

`charade_screen_present()` compares the completed back buffer with the last successfully emitted front buffer. It emits only changed runs, absolute cursor movements, and style transitions. Front/back swap only after formatting and the writer both succeed; a short output buffer therefore cannot corrupt the renderer's idea of the terminal.

The first frame enables requested alternate-screen, bracketed-paste, and mouse modes. `charade_screen_shutdown()` restores all of them, resets SGR, and shows the cursor. The Notcurses adapter is deliberately a simple full-plane correctness path; use the ANSI diff renderer when output bandwidth matters.

## Tests, fuzzing, sanitizers

```sh
# ASan + UBSan
cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DSANITIZE=address,undefined
cmake --build build/asan --parallel
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build/asan --output-on-failure

# TSan must be separate
cmake -S . -B build/tsan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=thread
cmake --build build/tsan --parallel
TSAN_OPTIONS=halt_on_error=1 ctest --test-dir build/tsan --output-on-failure

# Deterministic regressions without a fuzzing engine
./build/asan/fuzz_regression
./build/asan/fuzz_extras

# Clang libFuzzer
cmake -S . -B build/fuzz -G Ninja -DCMAKE_C_COMPILER=clang \
  -DCHARADE_BUILD_FUZZERS=ON -DCHARADE_BUILD_EXAMPLES=OFF -DCHARADE_BUILD_BENCHMARKS=OFF
cmake --build build/fuzz
./build/fuzz/fuzz_utf8 -max_total_time=60
```

The checked-in suite contains **72 focused test functions** across ten suites. It covers strict decoding and malformed UTF-8, grapheme boundaries and width, all color profiles, canvas/window/fill/clone behavior, differential rendering and capacity failures, split input, commands and timers, spring/easing regimes, composition and hit testing, flex constraint redistribution, transactional mouse tracking, every stock component, and cursor coordinates. The default CTest matrix has **15 entries**: ten suites, two deterministic regression drivers, and three noninteractive example smoke tests.

The delivery run passed all 15 entries in release, ASan/UBSan, and separate TSan builds. Aggregate public-header GCC coverage measured **95.3% lines** (2,863/3,005), **98.2% functions** (221/225), and **71.6% branches** under gcovr's branch metric. `fuzz_regression` drives 20,000 deterministic arbitrary-byte cases through core paths; `fuzz_extras` drives 10,000 mixed iterations through expanded paths. Clang/libFuzzer was unavailable in the delivery container and was not executed. See `docs/VERIFICATION.md` for exact scope and external-backend status.

## Benchmarks

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCHARADE_NATIVE=ON
cmake --build build/release --target bench_charade bench_extras
./build/release/bench_charade
./build/release/bench_extras
```

The harness reports best-of-seven wall time, nanoseconds per operation, non-serialized RDTSC cycles on x86, and workload units per second. Treat RDTSC cycles as a regression signal, not a serialized architectural cycle count. Current container measurements and checksums are recorded in `docs/PERFORMANCE.md`; rerun on your target before optimizing.

## Repository map

```text
include/charade.h                  Portable core, canvas primitives, input, and program loop
include/charade_anim.h             Easing, tweens, analytic springs, and animator slots
include/charade_compose.h          Stable transparent layers and topmost hit testing
include/charade_flex.h             Nonrecursive fixed-storage flex layout
include/charade_mouse.h            Transactional mouse gesture and region tracking
include/charade_components.h       Fixed-storage stock components
include/charade_posix.h            Optional POSIX.1 raw terminal backend
include/charade_notcurses.h        Optional Notcurses plane renderer
include/charade_chroma.h           Optional CIE Lab xterm palette matching
include/charade_chromacrusher.h    Optional ChromaCrusher lookup adapter
include/charade_halyard.h          Optional zero-copy halyard line renderer
examples/                       Core, component, motion, editor, fiber, and Telnet demos
tests/                          72 focused tests plus deterministic/libFuzzer drivers
bench/                          Core and expanded native benchmarks
tools/render_readme_media.py     Reproducible ANSI-to-PNG/GIF capture renderer
docs/                           API, compatibility, architecture, verification, and media
cmake/                          CMake package and pkg-config templates
.github/                        CI, issue templates, contribution checks
```

## Documentation

- `docs/API.md` — public contracts, ownership, errors, and examples
- `docs/COMPATIBILITY.md` — Ultraviolet/Bubbles audit and intentional gaps
- `docs/ARCHITECTURE.md` — data flow, expanded subsystems, renderer invariants, and Unicode policy
- `docs/STRAYLIGHT.md` — chroma, ChromaCrusher, halyard, Memento/Suspenders, and Telnetty integration
- `docs/PERFORMANCE.md` — historical measurement methodology and 0.2.0 results
- `docs/P1_VERIFICATION.md` — current 0.1.0 development snapshot and matched P0/P1 results
- `docs/VERIFICATION.md` — executed test matrices, coverage, and unverified boundaries
- `docs/PORTING.md` — custom backends and platform checklist
- `CHANGELOG.md` — release history

## License

MIT. See `LICENSE`. Optional dependencies retain their own licenses. Bubble Tea and Lip Gloss are design references; no Go source is embedded.

### Experimental CHARADE-X (P4)

The compact-first runtime now has an optional negotiated presentation driver (`charade_x_screen.h`) and streaming reference receiver (`charade_x.h`). Binary and printable DCS records transport immutable paint/style/glyph resources and transactional compact-cell deltas, including declarative effect descriptors for future graphical clients. The existing ANSI renderer remains the default for ordinary terminals. See [the experimental wire specification](docs/CHARADE-X.md), [P4 verification](docs/P4_VERIFICATION.md) and `examples/extended.c`. Actual rich effects rendering and spiritty integration are future work.
