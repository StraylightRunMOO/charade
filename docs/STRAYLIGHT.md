# StraylightRunMOO integration

## Dependency roles

| Library | Role in a charade application | Frame-loop use |
|---|---|---|
| memento | Long-lived model/frame arenas or application pools | No arena reset while canvases are live |
| suspenders.h | UI fiber, channels, nonblocking job completion | Drive charade work in fibers; never block `update` |
| reaper | Root-retained application object graphs | No tracing work inside canvas/SGR primitives |
| telnetty.h | Telnet protocol framing, options, and NAWS | Feed data events to charade; copy framed output before flush |
| chroma | Cached CIE Lab xterm palette matching | Lookup only after initialization; benchmark quality/cost |
| ChromaCrusher | Runtime-SIMD nearest-palette lookup | Optional alternative to scalar RGB distance |
| halyard | Large editable document storage | Iterate zero-copy hard lines into a viewport |

The charade core deliberately has no mandatory dependency. Optional adapters include only the dependency header selected by the application. Memento/Suspenders and Telnetty have real runnable examples; the other adapters were not compile-verified in the delivery container.

## Implementation order

When the application uses the full runtime trio, preserve the required implementation order in exactly one translation unit:

```c
#define MEMENTO_IMPLEMENTATION
#include "memento.h"
#define SUSPENDERS_IMPLEMENTATION
#include "suspenders.h"
#define REAPER_IMPLEMENTATION
#include "reaper.h"

#define CHARADE_IMPLEMENTATION
#include "charade.h"
#define CHARADE_POSIX_IMPLEMENTATION
#include "charade_posix.h"
```

Other translation units include declarations only. Add expanded charade headers after `charade.h` in that same implementation unit when used. Linux Suspenders builds normally require `_GNU_SOURCE` and liburing according to the pinned Suspenders version; `SUSPENDERS_FORCE_POLL=1` selects the verified poll backend instead. The POSIX charade adapter itself uses `_POSIX_C_SOURCE=200809L` and does not require liburing.

## Verified Memento/Suspenders example

`examples/suspenders.c` was compiled and executed against **Memento 3.1.1** and **Suspenders 1.2.2**. It uses actual upstream APIs rather than stubs:

```c
memento_init();
suspenders_init(0u,256u);
arena = memento_arena_create(bytes,memento_thread_heap_get());
front = memento_arena_alloc(arena,cells_bytes,64u);
back  = memento_arena_alloc(arena,cells_bytes,64u);
channel = suspenders_chan_create(sizeof(unsigned),1u);
suspenders_go(producer,&app);
suspenders_go(ui_fiber,&app);
suspenders_run();
```

The long-lived arena owns both 64-byte-aligned cell grids. A producer fiber sends eight values through a one-element channel. The UI fiber receives, clears, draws, presents, and yields. No allocation occurs in clear/draw/present.

Build with explicit headers and the poll backend:

```sh
cmake -S . -B build/integrations -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCHARADE_WITH_SUSPENDERS=ON \
  -DCHARADE_SUSPENDERS_FORCE_POLL=ON \
  -DCHARADE_MEMENTO_INCLUDE_DIR=/path/to/memento/include \
  -DCHARADE_SUSPENDERS_INCLUDE_DIR=/path/to/suspenders/include
cmake --build build/integrations --target charade_suspenders
./build/integrations/charade_suspenders
```

Omit `CHARADE_SUSPENDERS_FORCE_POLL=ON` to use the normal Linux io_uring path; CMake then requires `liburing.h` and the `uring` library. **Only the poll backend was executed in the delivery container. No io_uring result is claimed.**

### Shutdown and failure order

The example destroys the channel and arena before `suspenders_shutdown()`. In the verified runtime, Suspenders shutdown also tears down Memento, so successful cleanup does not add a second Memento shutdown. If `suspenders_init()` fails, the example calls `memento_shutdown()` directly because the Suspenders runtime did not assume ownership.

Follow the pinned upstream versions' contracts rather than generalizing this sequence to arbitrary revisions. Channel/fiber creation errors propagate to `app.status`; the program verifies that all eight frames arrived.

## Fiber-driven application loop

For an interactive application, keep terminal stepping on one UI fiber:

```c
static void ui_fiber(void *argument)
{
    struct ui_state *ui = argument;
    for (;;) {
        /* Drain your Suspenders channel into user messages on this fiber. */
        charade_status status = charade_program_step(&ui->program,0);
        if (status == CHARADE_QUIT) break;
        if (status != CHARADE_OK) { ui->error = status; break; }
        /* Drive reaper_step with an application-defined bounded budget here. */
        suspenders_yield();
    }
    (void)charade_screen_shutdown(&ui->program.screen);
}
```

Do not call `charade_program_send()` concurrently from producer fibers. Have the UI fiber drain a channel and perform sends itself. Custom charade commands execute synchronously and must stay nonblocking; schedule blocking work in the application runtime and return completion through a channel.

Reaper is optional and not used by the stock example. If present, keep long-lived model/context pointers rooted and drive `reaper_step()` from an application-defined bounded, low-priority fiber budget. Charade does not trace application objects.

## Arena lifetime

Static storage is simplest. If Memento arenas own the cells:

- allocate front and back grids together with the program's long-lived UI state;
- do not use a per-frame reset arena for cells, events, commands, timers, output, animator slots, flex nodes/scratch, or component documents that survive the call;
- per-frame temporary model data may use a reset arena after `charade_screen_present()` returns;
- never store a pointer to reset temporary text in a persistent border, component, layer, or model;
- do not destroy the long-lived arena until after the final screen present/shutdown and channel handoff are complete.

## Verified Telnetty example

`examples/telnetty.c` was compiled against **Telnetty 1.2.1**, and a real POSIX loopback client completed negotiation, initial rendering, an ANSI diff update, and quit. It is a single-client loopback demonstration, not an authenticated multi-user server.

Exactly one translation unit contains:

```c
#define CHARADE_IMPLEMENTATION
#include "charade.h"
#define TELNETTY_IMPLEMENTATION
#define TELNETTY_OPTIONS_IMPLEMENTATION
#include "telnetty_core.h"
#include "telnetty_options.h"
```

Build and run:

```sh
cmake -S . -B build/integrations -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCHARADE_WITH_TELNETTY=ON \
  -DCHARADE_TELNETTY_INCLUDE_DIR=/path/to/telnetty/include
cmake --build build/integrations --target charade_telnetty
./build/integrations/charade_telnetty 4000
```

Connect a Telnet client to `127.0.0.1:4000`. `+`/Up increments, `-`/Down decrements, and `q` ends the session. NAWS dimensions are displayed when supplied.

Ownership is explicit:

- Telnetty processes input with `telnetty_process()` and delivers application data events.
- The host casts event bytes to the charade input parser and routes key messages to the model.
- The charade writer calls `telnetty_send()`; Telnetty owns Telnet escaping and option framing.
- Before `telnetty_flush()` reuses the protocol output buffer, the host copies bytes from `telnetty_get_output_buffer()` into fixed pending storage.
- The host owns the listener/client sockets, nonblocking mode, `poll`, monotonic clock, `telnetty_tick()`, partial writes, `EINTR`/`EAGAIN`, pending-capacity errors, and backpressure.
- The example uses Telnetty core/options only. Compression is not required or exercised.

The loopback example has no authentication, encryption, or production session isolation. Do not expose it as a public service without adding the appropriate transport and application security controls.

## chroma adapter

During initialization:

```c
static lab_t xterm_lab[256];
charade_chroma_xterm_lab(xterm_lab);
```

At a color-mapping boundary:

```c
uint8_t index = charade_chroma_xterm_from_rgb(xterm_lab,r,g,b);
```

The palette computation is not part of `charade_sgr`; it is explicit so a frame never pays 256 color conversions accidentally. The adapter calls `chroma_srgb_to_xyz`, `chroma_xyz_to_lab`, and `chroma_delta_e76`. Link libm when required by chroma.

## ChromaCrusher adapter

Keep both quantizer and palette alive:

```c
static ColorRGB palette[256];
static ChromaCrusherQuantizer quantizer;
if (!charade_cc_init_xterm(&quantizer,palette)) { /* startup error */ }
uint8_t index = charade_cc_from_rgb(&quantizer,r,g,b);
```

The installed ChromaCrusher version controls palette lifetime and dispatch. Compare measured output with the scalar implementation; the built-in cube/grayscale shortcut may already win for this 240-entry special palette.

## halyard adapter

```c
charade_status status = charade_halyard_draw_lines(document,canvas,first_line,style);
```

The adapter uses `halyard_each_line` and stops at the canvas bottom. No rope extraction is performed. The document must not be mutated during the draw call. Large documents and editor state are excellent halyard use cases; short labels are not.

## Verification boundary

See `VERIFICATION.md` for the exact executed matrix. Notcurses, chroma, ChromaCrusher, and halyard were unavailable and were not compile-verified; Memento/Suspenders poll and Telnetty core/options were verified with real upstream sources. Never fabricate dependency verification or benchmark results.
