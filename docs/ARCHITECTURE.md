# Architecture

## Design rule: ownership is visible

`charade` is a library for programs that need predictable frame cost. It does not hide a heap behind convenience functions. A `charade_program_config` is effectively a memory map: two cell grids, output/read buffers, and fixed-capacity event, command, and timer storage. Initialization validates the map; the hot path only traverses it.

Expanded subsystems follow the same rule independently: animators borrow motion slots, compositors borrow layer/order arrays, flex borrows node/item/stack arrays, mouse events go to caller storage, and components borrow documents and model arrays. Applications can adopt one header without paying for or initializing the others.

This makes capacity failure explicit and testable. A full queue returns an error instead of growing unpredictably. A small output buffer leaves the last terminal image intact. No frame can trigger GC, heap coalescing, or an allocator lock.

## Frame pipeline

```text
backend bytes → incremental parser → event ring
                                      │
clock → timer slots ──────────────────┤
                                      ▼
                              update(model, msg)
                                      │
                             fixed command queue
                                      │
                 custom command / timer / quit / cancel
                                      ▼
                             view(model, back cells)
                                      │
                              compare front ↔ back
                                      │
                             ANSI runs → output sink
                                      │
                                  swap on success
```

A custom command executes synchronously and must not block. This is deliberate: the library can run inside any fiber, thread, embedded loop, or test harness without prescribing a scheduler. Blocking work completes through the application's channel and becomes a same-thread user message.

## Cell representation

Each owner cell stores a bounded UTF-8 cluster, byte length, width, continuation flag, and semantic style. A wide glyph occupies two columns; the continuation stores no glyph. This is slightly less dense than a codepoint-only canvas but avoids a side table and makes each output run directly writable to a terminal.

Wide-glyph repair handles both overwrite directions:

- overwriting an owner clears its continuation;
- overwriting a continuation clears its owner;
- writing a wide owner over two previous cells repairs both;
- a wide glyph at the last column is clipped rather than half-written.

The screen compares cluster bytes and semantic style fields, not padding bytes.

## Layout as streaming passes

Block layout uses two streaming passes: one counts wrapped lines, the other draws visible lines. No line-pointer vector is allocated. Word wrap remembers the last fitting ASCII space while scanning graphemes. All arithmetic is cell-based after UTF-8 clustering.

This is intentionally not a general CSS layout engine. It is a predictable terminal-block primitive with margins, border, padding, alignment, and clipping. Larger layouts can use canvas blits and joins or the separate flex solver.

## Flex solver

`charade_flex.h` adds nonrecursive tree traversal over caller-owned indices. A scratch stack bounds traversal, while a per-child work array holds base/main/cross measurements and freezing state. Main-axis grow/shrink distribution freezes children at min/max constraints and redistributes remaining space instead of silently overflowing or accepting a one-pass approximation. Cross-axis alignment and absolute positioning operate in terminal cells after measured extents are known.

There is no hidden recursion, percentage engine, multi-line flex wrapping, or constraint library. Scratch capacities are part of the API. A small coordinate snap tolerance prevents values mathematically on an exact cell boundary from truncating one cell low after floating-point distribution; it is not intended to conceal large solver errors.

## Animation as model input

Animation headers do not own a render loop. Tweens and springs consume application time and produce scalars; the model decides which positions, widths, colors, or progress values those scalars affect. Springs evaluate the exact damped-harmonic solution for their current regime, so changing frame intervals does not require a new integration step.

Animator slots have fixed capacity and explicit active/inactive states. Finished motion cannot be read accidentally as an active value: queries return `CHARADE_AGAIN`, and the model retains any final state it needs.

## Composition and hit testing

A compositor sorts indices rather than moving canvases. Stable z-order makes equal-depth behavior deterministic. Composition then copies nontransparent owner cells with signed-coordinate clipping and wide-grapheme boundary checks into a destination canvas. Shared-buffer windows allow an application to construct layers without duplicating storage.

Hit testing is an independent reverse-priority query over the layer descriptions. It does not depend on a previous composition or a stale destination canvas, ignores transparent cells, and returns local layer coordinates. Applications can instead expose simpler rectangular regions to the mouse tracker.

## Stateful mouse gestures

Raw SGR mouse messages enter a transactional tracker. It derives hover transitions, clicks, double-clicks, and drag phases using application timestamps and configured thresholds. Tracking runs on a copy and commits only after all events fit; capacity exhaustion therefore cannot leave half a drag or a changed hover ID in persistent state. Partial event output is rejected as a batch and must be ignored.

## Color pipeline

Colors remain symbolic until SGR emission. Indexed colors stay indexed on capable terminals. RGB colors lower to xterm-256 or ANSI-16 only at the output boundary. Monochrome still receives attributes but no color sequences.

The default quantizers use integer squared RGB distance. The optional chroma adapter converts the palette and target to CIE Lab D65 and applies CIE76. ChromaCrusher supplies its own runtime SIMD nearest-color strategy. Keeping these policies outside the cell model avoids storing profile-dependent colors in a frame.

## Renderer invariants

1. The back canvas is always application-drawable between `begin` and `present`.
2. The front canvas represents only the last completely successful frame.
3. A present that runs out of output capacity or fails in the writer does not swap.
4. Continuation cells never emit standalone bytes.
5. Every present terminates with default SGR. A requested real cursor receives its DECSCUSR shape, position, and visibility; an unrequested cursor is shown.
6. Shutdown disables every mode enabled by first present and resets a requested cursor shape.

The current style transition resets before applying the next style. This costs more bytes than field-by-field SGR differencing but avoids sticky-attribute bugs across arbitrary style combinations. Profile before replacing it with a more intricate transition table. The renderer uses changed-run output rather than Ultraviolet's complete advanced diff/scroll optimization surface.

## Component boundary

Stock components are state machines plus canvas renderers, not autonomous widgets. They receive messages or elapsed time from the host and return status codes. Editors transact replacements and paste before committing to caller-owned buffers. Lists filter into caller-owned index arrays. Viewports and tables borrow their content. Filepicker activation is a request flag: the host owns directory traversal, refreshed entries, and actual file actions.

This boundary avoids hidden filesystem activity and makes every component usable in deterministic tests. It also means charade intentionally omits Bubbles facilities that require an implicit command scheduler, ranked matching service, soft-wrap cache, or filesystem policy; `COMPATIBILITY.md` identifies those gaps.

## Unicode policy

The strict decoder enforces scalar validity. The drawing decoder is deliberately lossy and forward-progressing: each malformed byte becomes U+FFFD. The grapheme scanner covers the sequences most likely to corrupt terminal layout if treated independently: combining marks, variation selectors, modifiers, ZWJ emoji, and regional pairs.

The width tables follow common `wcwidth`/East Asian Width practice and include emoji presentation ranges. Terminal disagreement remains possible for ambiguous-width characters and newly assigned Unicode scalars. Applications needing a pinned Unicode database or complete script-specific UAX #29 behavior can replace the grapheme boundary layer before canvas emission; the cell and renderer layers do not depend on how clusters were formed.

## Concurrency model

There is no internal concurrency. `charade_program_send()` is same-thread only. A plain fixed ring is not made falsely “thread-safe” with an unbudgeted lock. Use suspenders channels, an application queue with defined synchronization, or backend polling to move work between execution contexts.

Because the core has no mutable globals, independent programs can run in independent fibers or threads with disjoint storage. Shared terminal output still requires application-level serialization.

## Failure policy

Public production paths use explicit errors and runtime checks, never `assert`. Tests may terminate on failed checks. The API distinguishes malformed UTF-8, insufficient capacity, invalid state, unsupported operations, and I/O failure so a caller can decide whether to drop input, enlarge storage at a safe point, or terminate.

Transactional boundaries are deliberate: screen formatting/writer failures do not swap front/back; mouse failures do not commit tracker state; editor replacement/paste failures do not commit content. These properties are tested alongside ordinary success paths.
