# P3 final — compact-first application path and retained scene

Version remains 0.1.0. Charade's core P3 integration is complete; P4 protocol work is unblocked. This does not mean the full original Cassowary roadmap or advanced CSS-like layout is finished. No public tag/repository is created.

## Compact application path

All fourteen stock component view renderers have `*_paint` methods taking `charade_paint *`, including cursor, spinner, progress, paginator, timer, stopwatch, tabs, help, textinput, textarea, list, table, viewport and filepicker. Each old `*_view` method is a thin explicit inline-facade wrapper. Component state is borrowed, may update its own view offset while painting, and may partially paint before a capacity failure. No expanded framebuffer is used by compact painting. For partially obscured components, logical canvas dimensions are stable and clip rectangles restrict writes. Inline root text drawing retains its batched fast path.

`charade_compact_program_init(&program, &config, &screen, view, retained)` binds an already initialized native compact screen and the paint view callback. The program reuses the existing event/input/timer scheduler; `config`'s inline front/back/view/output fields are ignored. `program.loop` is passed to send, step, quit and run APIs. Program and screen must remain at stable addresses. `retained=false` clears on each view call; `retained=true` leaves repaint responsibility to the view. Compact resize prechecks queue capacity and sends the normal resize event. An explicit generic `charade_program_init_driven` permits future custom presentation drivers, including CHARADE-X, without modifying event ingestion. Legacy inline program init remains available. `charade_program` descriptor layout has changed; recompile consumers. Some older examples/adapters and core block/compose primitives still use inline-specific APIs. See `examples/counter.c` for native compact event-driven use, and `examples/layout.c` for grid/paint use.

## Scene invalidation and repaint

Use two initialized, disjoint `charade_damage` maps:

- Scene invalidation: layout/content/stacking changes and removed widgets. Passed to `charade_layout_run` or explicitly marked by the application.
- Presentation damage: automatically marked by painting the canonical screen canvas. Consumed only by successful screen presentation.

`charade_scene_repaint(root, scene, nodes, count, background)` clears maximal consecutive dirty full-width row bands and paints intersecting nodes in supplied back-to-front order. Each node borrows a valid `charade_layout_result`, callback and context. Callbacks must be deterministic/idempotent, obey the supplied clip, and may be invoked multiple times per frame. Wide pairs cannot cross a row boundary, so whole-row reconstruction safely restores old overlapping content. Do not present a partially reconstructed scene after callback failure: the scene map remains pending and allows retry. Success consumes only the scene map. No heap, same-thread, no reentry, no separate full-size inline framebuffer. Use a full root canvas. On removing/reordering nodes explicitly invalidate the old painted area; on resize reset/rebind maps and invalidate the scene. This is conservative scene reconstruction, not an occlusion engine or a fine-grained incremental widget layout system.

## Anchors

`CHARADE_LAYOUT_ANCHOR` places children independently in slots defined by two edges per axis. `charade_layout_anchor` stores basis points (0 through 10000 inclusive) and a signed cell offset. The edge is floor(available * basis_points / 10000) + offset, clamped to the content extent. Reversed clipped edges or out-of-range basis points fail transactionally. Default anchors are 0% and 100%. Margins and alignment apply inside each slot. Anchor container intrinsic preference is the maximum child outer preference; it does not invert percentage anchors to solve minimum container size. This is a convenient deterministic anchor/percentage placement policy, not full CSS percentage sizing or general joint 2D constraints.

## Marionette

`marionette.h` supersedes `cassowary_dense.h`; all `cw_` / `CW_` symbols now use `marionette_` / `MARIONETTE_`. Independent package includes license, standalone tests and HiGHS oracle. Dense solver supports fixed-topology transactional RHS edits, lexicographic soft objectives and original-row residual diagnostics. Sparse insertion/removal, conditioning improvements, and joint-axis solver adapters are independent follow-on work. No dependency on Charade. See `MARIONETTE.md`.

## Remaining later work

Fine-grained subtree relayout/topology caching, flex wrapping, automatic grid placement, general coupled two-axis constraints, and sparse incremental add/remove remain deferred. Full visual screenshot goldens across physical terminal implementations and Ambrosia integration are not implemented; current tests compare geometry, cell states, scene reconstruction and existing ANSI models. P6 should supply widget identity, focus, automatic scene invalidation and richer event routing. P4 can proceed using the compact paint/driver and immutable resource foundations; no custom escape assignments have yet been implemented or registered.
