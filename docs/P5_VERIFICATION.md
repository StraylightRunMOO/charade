# P5 verification and remaining release gates

## Scope

P5 reference candidate, version 0.1.0; based on `charade-v0.1-p4.zip`. Adds `charade_fx.h`, a managed rich-style catalog to `charade_x_screen.h`, explicit style-ID compact encoding, optional ASCII RUN and FILL_RECT encodings, a host-side retained raster adapter, actual C gallery, tests, fuzz seeds, and benchmark sources. See `CHARADE-X-effects.md` for the exact pixel and lifetime contracts.

The core scalar renderer supports all P4 paint/style descriptors, including gradients, linear-light compositing, opacity, five blend modes, rotation/scale/mirror/baseline, decorations, finite-support glow, and three periodic animation types. It deliberately leaves font shaping/rasterization, cursor/selection, transport and actual GPU integration to the host. All hot-path backing storage is caller-owned; the eight-byte cell ABI is unchanged. Public compact pool and sender descriptors have changed; recompile.

## Verification

- Strict C11 GCC native Release (`-O3 -march=native`), GCC portable Release (`CHARADE_NATIVE=OFF`), Clang Debug ASan/UBSan: 27/27 registered suites each. See source CMake configuration for flags. No TSan/concurrent-use claim; these APIs are single-threaded.
- P4 protocol regression extended from 3,000 to 5,000 randomized fragmented frame iterations, covering legacy binary/DCS and P5 binary/DCS, resource definitions, epochs, resize, cursor and exact token comparison. New encodings are opt-in.
- P5: 250 randomized partial/full raster frame comparisons (all float pixel bytes equal on this host); mixed transformations, blends, wide glyphs, pooled graphemes, opacity, gradients, glow, animation and reduced motion. 6,912 pixels per frame, 1,728,000 pixel positions compared. Both surfaces replay the same scalar math; this is not an independent GPU oracle.
- Analytical sRGB/alpha/gradient/blend/phase/transform checks; integral box sums independently compared against naive coverage enumeration at 3,136 locations/radii (28x28x4). Invalid mask pitch/capacity, insufficient scratch, insufficient surface storage, two rich IDs with identical fallback, deduplication, later plain IDs, migration rejection, and retained raster retry tested.
- Host client adapter: static idle empty damage, animation-only phase repaint without changing receiver sequence, zero sender payload, reduced-motion freeze, failed glyph callback and full retry.
- Wire: malformed ASCII control byte rejected; unnegotiated FILL_RECT rejected; expanded write budgets enforced; P4 limits/abort/truncation tests preserved. Independent Python decoder agrees on original and P5 binary/DCS demo captures and separate 64-cell ASCII/rect seed semantics. Captures included. Fuzzer uses both old and new seeds.
- Seeded libFuzzer (`fuzz_x`, Clang ASan/UBSan), 355,516 executions in nine seconds, 1,178 new corpus units, no detected crash. This tests the receiver, not the entire GPU/transport stack. Short fuzz run, not exhaustive security validation.
- P5 focused tests also compiled/run at `CHARADE_CELL_TEXT_CAP=8` and `255` with strict GCC; installed headers checked. The native and sanitized gallery phase-zero PNG was byte-identical to the archived gallery PNG (SHA256 `4615fb8e2104e6c15cda4b078ee96ec4d83239dd3832fc84d3baf1a6aabb5c`).

## Reproduction

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
CC=clang cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=address,undefined -DCHARADE_BUILD_FUZZERS=ON
cmake --build build-san -j
ctest --test-dir build-san --output-on-failure
mkdir -p /tmp/chx-fuzz
cp research/protocol-vectors/{fuzz-seeds,p5-seeds}/* /tmp/chx-fuzz/
./build-san/fuzz_x -max_total_time=30 -print_final_stats=1 /tmp/chx-fuzz
python3 research/check_x_vectors.py
python3 research/check_x_vectors.py research/protocol-vectors/p5
python3 tools/effects_gallery.py build/charade_effects /path/to/local-monospace.ttf /tmp/effects --frames 16
```

Gallery: 64x21 logical cells at 13x22 pixels = 832x462 pixels, 20 style IDs, final 3,030-byte binary keyframe (earlier prototype 3,005 bytes), subsequent idle 0 bytes, local font DejaVu Sans Mono (20 px, supplied by the test host), 770 uint64_t scratch words required for the largest demo glyph. 16 sampled phases over 4.8 seconds. No font file or raw glyph atlas included. The GIF script samples separate invocations; the retained adapter regression demonstrates animation in one committed session without further wire updates.

## Benchmarks

Hardware: virtualized Intel Xeon Platinum 8573C, x86-64, 5 exposed CPUs. GCC 14.2.0, strict C11, `-O3 -march=native`, monotonic clock. This is a different host from the previous P4 report: compare only matched runs here. Sequential batches, no CPU pinning or hardware-counter measurements; small timing changes may be noise. Counting sink, no transport, compression, encryption, font cache generation, display uploads, or GPU. CSVs in `research/p5-wire.csv` and `research/p5-raster.csv`.

```
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude research/bench_p5_wire.c -lm -o /tmp/bench-p5-wire
/tmp/bench-p5-wire
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude research/bench_p5_raster.c -lm -o /tmp/bench-p5-raster
/tmp/bench-p5-raster
```

Wire benchmark: 240x80 compact framebuffer, 9 batches of 128 frames, 16 warmups each. Same sender implementation, P4 mask vs P5 mask, exact snapshot and loopback receiver grid checks after each batch. Workloads include repeated uniform fill, full shared-style cycling ASCII, scattered point updates, and 40x10 rectangle. P5 only automatically detects uniform full-screen fills, so rectangle workload still uses repeated horizontal runs. Literal ASCII run heuristics are not globally optimal and high style entropy may change outcomes. Receiver is still the full-grid reference, not sparse.

Raster benchmark: 80x24 logical cells, 8x16 pixel masks, 640x384 pixels, nine batches of 12 frames (four for all-animated dense workload). Scalar reference repaint, with and without logical snapshot damage detection; timed damage path includes snapshot copying. No real font rasterization, network or export in timing. Test uses deterministic synthetic 4x4 coverage, plain glyphs across much of the screen, localized 16 animated transformed/glowing glyphs, or all 1,920 animated transformed/glowing glyphs. Final complete surfaces compared exactly after each batch; RGB export checksums match within each workload. Dense glow is intentionally a stress case and demonstrates that the scalar renderer is not a high-refresh production solution.

### Measured results (final run)

| Wire workload | P4-mask bytes | P5-mask bytes | P4 sender | P5 sender |
|---|---:|---:|---:|---:|
| Point | 49 | 44 | 200 ns | 204 ns |
| 8 points | 174.859 | 134.906 | 1.321 us | 1.292 us |
| 64 points | 1,169.078 | 853.125 | 13.790 us | 11.494 us |
| 512 points | 8,732.031 | 6,327.297 | 56.479 us | 62.792 us |
| 40x10 rectangle | 211 | 211 | 2.838 us | 2.696 us |
| Uniform full | 1,471 | 50 | 90.473 us | 23.486 us |
| Shared-style ASCII full | 154,431 | 20,191 | 111.930 us | 140.332 us |

Uniform frame payload is 29.42x smaller, sender 3.85x faster. Dense ASCII payload is 7.65x smaller, but sender is ~25% slower in this final run; loopback is modestly faster (219.47 vs 200.02 us). Sparse bandwidth gains are more modest. No general speedup claim.

| Raster workload | Full | Damage-aware | Ratio |
|---|---:|---:|---:|
| Plain one-cell edit | 2.770 ms | 35.54 us | 77.94x |
| 16 animated glyphs | 3.813 ms | 1.175 ms | 3.25x |
| All 1,920 animated glyphs | 110.800 ms | 108.625 ms | 1.02x |

All checksum pairs matched. Dense rich raster is limited to roughly 9 FPS before display and I/O on this host. The GPU implementation is the appropriate next performance target.

## Explicit limitations

- P5 is a software reference milestone, not completion of the original GPU/Spiritty integration gate. No spiritty repository modifications, real remote link, shader compilation, GPU measurements, WASM runtime or physical-terminal compatibility tests in this pass. The integration contract is documented, not silently claimed implemented.
- Software glow uses three discrete box-filter radii, not a Gaussian; normalized glyph masks sampled nearest at pixel centers; no font engine, subpixel rasterization, custom font wire resource, shadow/stroke or conic gradient. Only viewport clip; no named layers or run-local geometry beyond explicit regions. Base blink and cursor are host concerns. Style and animation attributes do not affect logical hit testing.
- The raster damage tracker uses one bounding rectangle and scans the logical grid; no per-style animation index or disjoint tiled invalidation. All intersecting effects are replayed in row-major order. The host must not present a failed partially written surface. Larger glow/scale/cell sizes need explicit scratch provisioning.
- Rich variant lookup is linear and append-only; cache IDs. No rich epoch migration/retirement or automatic downgrade. The base-only migration API rejects rich pools. P4 peers reject unknown feature bits; host must choose an appropriate offer. Existing resource descriptors immutable; no changing them in place.
- Remaining protocol work: sparse transactional receiver, arbitrary subrect auto-detection, scroll/copy/style-only runs, acknowledgement/resume and mixed ANSI/private SGR commands, comprehensive Unicode policy negotiation. Dense ASCII improvements are workload-specific; sparse points still have transaction overhead. No P1/P2 full performance regression rerun, ARM/macOS/Windows, optional external adapters or TSan verification. No public repo/tag created.
