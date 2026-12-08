# Changelog

Development snapshots are not public releases. Version is held at 0.1.0 until the first public release; earlier archive numbers below are historical only.

## [0.1.0-rc1] — local release candidate

- Optional sparse CHARADE-X receiver with synchronized staging, dirty-run validation, horizontal wide-glyph halo, transactional rollback, and dense/full fallback. Wire v1 and compact cell ABI unchanged.
- Retained software client detects a different receiver or sequence rollback; explicit force remains required for sessions reinitialized at the same address.
- Add `charade_lab` retained compact POSIX example, `charade_inspect_x` bounded offline capture inspection, and differential, fuzz and PTY checks.
- See `docs/RC1.md` for verification, integration and release blockers. Numeric CMake/API version remains 0.1.0; RC1 is an archive label, not a published tag.

## Historical — 0.1.0 P5 reference presentation

- Add managed immutable rich style variants without changing the compact cell ABI; ordinary ANSI hash identities remain independent.
- Add linear-light software rasterization, gradients, blend modes, transforms, integral-image glow, decorations, local animations and reduced motion; host glyph callback and explicit scratch.
- Add retained client raster adapter, conservative old/new painted bounds, partial/full exact differential tests and actual C gallery.
- Add negotiated ASCII runs and narrow rectangle fills while preserving original P4 mask; extend independent decoder and fuzz seeds.
- P4 introduced transactional CHARADE-X binary/DCS framing, private CSI commit/abort, limits, resource epochs and reference receiver.

## Historical — 0.1.0 P3 final integration

- Add Layout 2.0, grid tracks, cached measurement, constraint islands and percentage edge anchors.
- Add compact-first `*_paint` APIs for all stock components and a backend-driven compact message loop. Existing inline APIs remain available; recompile after descriptor changes.
- Add retained dirty-row scene reconstruction with separate invalidation and presentation maps, preserving overlap order and wide-glyph invariants.
- Rename the independent constraint engine Marionette; expose original-row residual and objective diagnostics. Sparse incremental topology work is tracked independently.
- Add compact component tests, randomized retained-scene comparisons, anchor/driver tests and scene benchmarks. Convert the POSIX counter example to compact storage.

## Historical — 0.1.0 P2 development snapshot

- Rename Steep to Charade throughout the active API, package and documentation; no compatibility aliases.
- Add hierarchical damage tracking, row summary, Moore LUT, and opt-in retained renderer with stable buffers and failure-safe snapshots.
- Add experimental compact cells (8, 16 and restricted 4 bytes), bounded immutable interning and native 8-byte root canvas.
- Add exact damage, retained-frame and compact-cell differential tests, benchmark CSVs and API notes. Version remains 0.1.0.

## Historical P1 development snapshot

- Accelerated ASCII text measurement, canonical cell construction, bulk fill/clear, checked cell-run blit and composition, and row comparison.
- True unchanged-frame presentation emits zero bytes; cursor-only updates remain observable.
- Fixed successful exact-capacity output truncation, clarified byte-span and disjoint-storage contracts.
- Added randomized differential tests and monotonic matched P0/P1 benchmark.
- Reset active version metadata to 0.1.0; public API and ABI remain provisional.

## Historical archive — 0.2.1 P0 candidate

- Added resumable input decoder and buffered program backpressure.
- Repaired wide-cell view boundaries, text validation, flex rounding, composition ordering, viewport clipping and initial SGR.
- Added audit regressions and research damage-mask benchmark.
- Added fail-closed renderer write recovery, separate mode initialization, capacity-checked screen/program resize, and validation at ANSI serialization.
- Fixed clipped block content, custom border validation, empty canvas views, canvas byte-size overflow, CR/LF/CRLF handling, malformed single-line paste and overlong CSI parsing.
- Added optional exact painted layer ownership map, round-robin timer dispatch and one-slot queue fairness.
- Added semantic property tests, bounded ANSI reference interpreter and configurable-capacity CI jobs. See CHARADE.md and docs/P0_VERIFICATION.md for release gates and measured validation overhead.

## Historical archive — 0.2.0 - 2026-12-07

### Added

- Shared-buffer canvas windows, transparent clearing, fill/clone operations, and real DECSCUSR cursor placement.
- Eleven easing curves, finite tweens, analytic damped springs, and fixed-capacity animation slots.
- Stable z-ordered transparent layer composition with independent topmost hit testing.
- Nonrecursive flex-style row/column layout with grow, shrink, basis, min/max constraints, gaps, margins, padding, alignment, and absolute children.
- Transactional mouse tracking with hover, click/double-click, drag, and wheel gestures.
- Fixed-storage key/help, cursor, spinner, progress, paginator, timer, stopwatch, tabs, textinput, textarea, list, table, viewport, and filepicker components.
- Component gallery, layered dashboard, real-cursor editor, deterministic motion capture, Memento/Suspenders fiber, and Telnetty socket examples.
- Reproducible README PNG/GIF media generated from actual ANSI example output.
- Forty-one new focused test functions, a 10,000-iteration mixed extras stress driver, and companion native benchmarks.

### Fixed

- Wide-grapheme fills no longer overwrite their own continuation cells.
- Empty windows at the bottom-right boundary no longer form an out-of-range pointer.
- Flex child-link validation, fractional growth, space-around rounding, absolute measurement, and extreme-coordinate handling.
- Mouse tracking now rolls back state on event-capacity failure and clears stale hover ids.
- Editors commit replacement/paste only on success; password echo uses visible grapheme widths.
- Help emits the complete UTF-8 bullet separator, with a regression assertion.
- List/filepicker hidden selection, malformed state, and narrow-canvas behavior.

## Historical archive — initial 0.1.0 - 2026-12-07

### Added

- Strict C11 single-header core with no allocator or mutable global state.
- Bubble Tea-style init/update/view loop, fixed queues, custom commands, timers, and cancellation.
- Lip Gloss-style value styles, RGB/indexed/ANSI color, wrapping, alignment, margins, padding, borders, and joins.
- Strict UTF-8, common extended graphemes, terminal widths, wide-cell repair, and bounded paste.
- Differential ANSI screen, POSIX backend, Notcurses renderer, and chroma/ChromaCrusher/halyard adapters.
- 31 focused tests, deterministic arbitrary-byte regression fuzzing, optional libFuzzer, benchmarks, installable CMake package, and CI.
