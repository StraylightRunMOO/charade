# Charade 0.1.0-rc1 — local test-drive candidate

This archive is a release candidate for local evaluation, not a GitHub release or public stable API promise. Numeric CMake and header version remain 0.1.0. Based on the P5 archive. Recompile clients: receiver and retained raster client descriptors grew. The 8-byte cell ABI, resource descriptors on the wire, protocol version and feature mask are unchanged.

## Test drive

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/charade_lab
```

POSIX ANSI terminal, at least 80x24 at launch. Tab cycles Overview/Editor/Protocol; +/- or Up/Down changes the progress bar; type and paste a single line on Editor; Esc, Ctrl-Q, or Ctrl-C exits. Fixed demo dimensions, not a resize-aware application. A retained view repaints the full UI on page changes and editor input, otherwise only its active dynamic component. Invalid/full text input reports a status rather than terminating the demo. The lab uses the compact canvas and layout engine, not an expanded inline framebuffer. Its timer animates ANSI output, not CHX GPU effects.

```
./build/charade_extended --binary-p5 > /tmp/demo.chx
./build/charade_inspect_x --binary --ansi < /tmp/demo.chx
./build/charade_extended --dcs-p5 > /tmp/demo.dcs
./build/charade_inspect_x --dcs < /tmp/demo.dcs
```

Inspector uses local fixed limits (512x256, 131072 cells, 4096 styles/glyphs, 1024 paints, 8 MiB decoded transaction), checks EOF, emits only final committed text or explicitly requested SGR fallback, and prints frame metadata to stderr. It is an offline diagnostic, not a negotiated transport, full Unicode shaping engine, live player, or rich rasterizer. The richer software effects demo remains available through `tools/effects_gallery.py` and a user-supplied trusted local monospace font. No new font files are distributed.

## Sparse receiver

After ordinary `charade_x_receiver_init` and before first BEGIN, supply aligned disjoint lifetime-owned scratch:

```c
size_t needed;
if (!charade_damage_words(width, height, &needed)) {
    /* handle overflow */
}
/* caller provides at least needed uint64_t words for this viewport */
charade_status st = charade_x_receiver_enable_sparse(&receiver, words, word_cap);
```

With insufficient viewport scratch the receiver uses its original full path. The optional receiver feature is local (`CHARADE_X_SPARSE_RECEIVER` compile-time marker), not a new negotiated bit. No allocations; one thread; no reentry. Same-epoch sparse transaction begins without copying the full grid, marks writes before mutating, includes a one-column wide-pair halo, validates marked cells and their dependencies at commit, swaps front/stage and synchronizes touched runs. Dense (25% marked), reset or capacity fallback validates the full grid. Abort/failure restores staging from the committed grid; protocol errors poison the stream exactly as before. Resource counts and epoch/cursor commit semantics unchanged. Borrowed pointers expire on commit/session reset. Direct writes to either receiver buffer are not supported. The FX retained adapter now forces full repaint on a different receiver address or sequence regression. Reinitialize the client before destroying a referenced receiver; use force for new sessions at the same address and config/font/palette changes.

## Verification (actual runs)

- GCC 14.2 strict C11, Release -O3 -march=native: 29/29 CTest.
- Clang 17 Debug ASan/UBSan, leak checks: 29/29 CTest. Final test-only expansion of truncated-stream cases rerun in both builds.
- Installed headers, new differential suite compiled and run under portable GCC -O2, no -march=native.
- 10,000 randomized fragmented frames: 5,000 original full path plus 5,000 sparse path. Sender and receiver grids match, with sparse front/stage synchronized after commits.
- 5,000 differential transactions against the original receiver: random single-cell edits and full rectangles, abort/retry, epoch replacement, smaller scratch fallback, wide-pair corruption (including crossing tile boundaries), partially applied malformed RUN, and framing error rollback. Same status, committed metadata and cells after each operation.
- Seeded libFuzzer+ASan/UBSan: 449,122 executions in 6 seconds, 1,313 new units, no detected crash. Linker emitted a libFuzzer .eh_frame_hdr warning; executable ran successfully. Short smoke fuzz, not a security audit.
- Independent P4/P5 binary/DCS vector decoder still agrees on all 240 cells/resources after both committed frames.
- POSIX PTY lab test in both native and sanitized binaries: initial frame, progress edit, tab navigation, text input, protocol page, Ctrl-Q, exact termios restoration. `python3 tools/test_lab_pty.py build/charade_lab` (Linux test harness). Existing tests preserve all historical component/layout/raster checks.
- ESCapade cumulative E0-E3/Lite+KB feature work + separate sparse bridge patch, tested with RC1 headers and vectors, offline native root build: 13/13 CTest including 180/180 terminal behavior tests. GL renderer disabled; not a production graphics test. Optional bridge scratch allocation failure falls back to full reference. No remote repository changes. Dependency versions supplied by user differ from some upstream pins.

## Matched loopback benchmark

240x80, GCC 14.2, strict C11, -O3 -march=native, Intel Xeon Platinum 8573C virtualized x86-64 host (5 exposed CPUs, quota 4). Nine batches of 128 frames per case, 16 warmups, alternating order per batch, monotonic clock, no pinning. Both use same P5 sender, parser, mode and workload. Snapshot/receiver grids checked after every batch, sparse staging equality checked, total wire bytes match. Times include application marks, sender, serialization, in-memory sink, decode and commit. Excludes actual network, GPU, rasterization, shaping, and display. Small timing changes are noise; this is not a renderer FPS benchmark.

| Workload | Full loopback | Sparse loopback | Bytes/frame |
|---|---:|---:|---:|
| Idle | 14.22 ns | 14.21 ns | 0 |
| Single point | 41.309 us | 0.438 us | 44 |
| 8 points | 46.491 us | 2.792 us | 134.906 |
| 64 points | 51.556 us | 18.056 us | 853.125 |
| 512 points | 120.810 us | 118.167 us | 6327.297 |
| 40x10 rectangle | 45.089 us | 6.239 us | 211 |
| Uniform full | 88.214 us | 86.879 us | 50 |
| Full ASCII | 217.038 us | 215.592 us | 20191 |

At 240x80 scratch is 308 uint64_t words (2464 bytes). See `research/rc1-wire.csv`. Reproduce with:

```
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude research/bench_rc1_wire.c -lm -o bench-rc1
./bench-rc1
```

A prior noninterleaved run had a dense ASCII regression and greater variance. Dense performance is roughly even in the interleaved measurement; do not assume a universal speedup. Sparse bookkeeping and wide halos can cost more than full validation on other workloads. Full-grid oracle remains default, opt in as appropriate.

## Remaining release gates

RC1 is for local test drive, not production deployment. No live negotiated network session, production ESCapade OpenGL/WebGL path, real browser/Emscripten or physical GPU/Jetson run, ARM/macOS/Windows matrix, TSan, extended soak, full versioned Unicode conformance/fingerprint negotiation, or registered protocol namespace. Full FreeType/HarfBuzz backend not rerun. No protocol ACK/reconnect recovery, arbitrary rectangle discovery, scroll/copy record, disjoint raster tile damage, new widget runtime, virtualized nD grids or scientific plotting subsystem. Do not claim P6-P9 complete. See existing P5 specs and roadmap.
