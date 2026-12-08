# Ultraviolet and Bubbles compatibility audit

Audited against the public [Ultraviolet](https://github.com/charmbracelet/ultraviolet) and [Bubbles](https://github.com/charmbracelet/bubbles) documentation on 2026-12-07. This document records design coverage and deliberate gaps; it does **not** claim Go source/API compatibility or feature-for-feature parity. Upstream projects evolve independently, so pin a revision before treating this as a version-specific comparison.

## Ultraviolet primitives

| Upstream area | charade development snapshot | Scope and intentional gaps |
|---|---|---|
| Program and terminal lifecycle | Covered by the C11 program model and POSIX adapter | Init/update/view, commands, timers, raw mode, polling, restoration, and manual stepping are available. No implicit goroutine/scheduler model. |
| Screen, buffers, and windows | Covered | Caller-owned front/back cell grids, shared-buffer `charade_canvas_window()`, clipping, transparent cells, fill, clone, and differential presentation. Names and ownership contracts are intentionally C-specific. |
| Cursor state | Covered for core terminal use | Virtual component cursors plus real cursor visibility, position, and DECSCUSR shapes through `charade_screen_set_cursor()`. |
| Mouse, focus, and paste input | Covered for the implemented protocols | Incremental SGR mouse, focus, and bounded bracketed-paste parsing; derived gestures are in `charade_mouse.h`. |
| Keyboard enhancement protocols | Not covered | No Kitty keyboard-protocol negotiation or progressive enhancement stack. The parser supports conventional UTF-8, Ctrl/Alt/Shift, SS3/CSI, navigation, and F1–F12 input. |
| Window title and terminal queries | Not covered as stock helpers | Applications may emit or parse protocol-specific sequences in a backend; the portable core does not claim terminal-query support. |
| Inline and alternate-screen modes | Partial | Alternate-screen, paste, and mouse mode lifecycle are implemented. A separate Ultraviolet-style inline renderer and its scrolling optimizations are not. |
| Differential rendering | Covered, simpler algorithm | Changed runs, style transitions, cursor motion, no-op detection, and transactional front/back swaps. Ultraviolet's more advanced diff and scroll optimizations are not claimed. |
| Cassowary constraint layout | Deliberately different | `charade_flex.h` is a nonrecursive, fixed-storage flex-style solver, not Cassowary and not a general CSS implementation. |
| Windows Console input | Not covered | The included interactive backend is POSIX.1. A custom backend can target Windows without changing the core. |
| Suspend/resume | Application-owned | No stock suspend/resume protocol or job-control coordinator. POSIX termios restoration primitives are available to the host. |

The shared-buffer window, transparent-cell, fill/clone, cursor, and diff primitives close the low-level gaps most relevant to charade. Terminal capability negotiation beyond the existing POSIX path remains backend work rather than a hidden global capability database.

## Bubbles stock components

All component storage is fixed or caller-owned. Text, frames, bindings, items, rows, columns, entries, and editor buffers are borrowed for the documented lifetime. Components do not allocate, start threads, read the filesystem, or create commands implicitly.

| Bubbles component | charade counterpart | Implemented behavior | Intentional gaps / differences |
|---|---|---|---|
| `cursor` | `charade_cursor` | Focus, blink interval, style, shape, virtual rendering, and real-screen cursor coordinates through editors | No Go command-based focus/blink API; the host supplies elapsed time |
| `filepicker` | `charade_filepicker` | Borrowed entries, hidden-entry visibility, selection, scrolling, and activation request | Host performs directory I/O and activation; no built-in directory stack, permission UI, or extension filtering |
| `help` / `key` | `charade_help`, `charade_key_binding` | Exact-modifier key matching, inline binding key sets, short and expanded generated help | No dynamic reflection-based key maps or complete upstream rendering customization |
| `list` | `charade_list` | Borrowed items, enabled state, selection, scrolling, status text, and fuzzy-subsequence filtering | Filtering is not Bubbles' ranked fuzzy-matching pipeline; delegates, pagination integration, and rich status-bar behavior are application code |
| `paginator` | `charade_paginator` | Item/page math, dot and Arabic-number styles, direct page selection, keyboard navigation | No upstream key-map/configuration surface beyond the exposed fields and functions |
| `progress` | `charade_progress` | Solid or RGB-gradient bar, custom glyphs/styles, optional percentage | Animation is external through `charade_anim.h`; no built-in spring/command driver |
| `spinner` | `charade_spinner` | Borrowed custom frames, default Braille frames, fixed interval, elapsed-time stepping | Host schedules ticks; no implicit command generation |
| `stopwatch` | `charade_stopwatch` | Start, stop, reset, elapsed-time stepping or matching tick messages, rendering | Host owns scheduling and message routing |
| `table` | `charade_table` | Fixed columns, borrowed rows/cells, selection, vertical scrolling, header/row styles | No automatic column sizing, general cell delegate system, or complete upstream style/key-map surface |
| `textarea` | `charade_textarea` | Grapheme-aware editing, logical lines, scrolling, paste, character limit, placeholder, and cursor query | **Logical-line layout only: no soft wrapping.** No suggestions, clipboard integration, or full upstream key-map parity |
| `textinput` | `charade_textinput` | Grapheme-aware insertion/deletion, word operations, horizontal scrolling, paste validation, character limit, password echo, placeholder, and cursor query | No suggestion engine, validation callback framework, or full upstream key-map parity |
| `timer` | `charade_timer_component` | Countdown, start/stop/reset, timeout state, direct elapsed-time or matching tick updates | Host creates and routes charade timers/commands |
| `viewport` | `charade_viewport` | Borrowed UTF-8 content, horizontal/vertical scrolling, goto top/bottom, percent, keyboard and optional wheel updates | No content mutation, syntax highlighting, soft-wrap cache, or upstream high-performance rendering extras |

`charade_tabs` is an additional stock component with keyboard and direct mouse selection; it is not presented as a Bubbles compatibility item.

## Runtime and ecosystem boundaries

- Bubble Tea and Bubbles commands become explicit charade commands, elapsed-time calls, or application-routed messages. No component silently starts asynchronous work.
- Go channels, contexts, goroutines, reflection, and interfaces are not emulated. Suspenders channels/fibers are optional application infrastructure.
- Lip Gloss and charade share styling concepts, not complete helper lists or layout semantics. The core block layout and separate flex solver have explicit cell-based contracts.
- Invalid UTF-8 is rejected by the strict decoder and replaced per byte by drawing decoders. The Unicode implementation is not advertised as a complete, version-pinned UAX #29 database.
- Filesystem, network, clipboard, terminal queries, and OS job control stay with the host. This keeps the portable core deterministic and testable without ambient process state.

See `docs/API.md` for exact contracts and `examples/components.c` for a runnable gallery of the implemented component subset.
