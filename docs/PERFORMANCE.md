# Performance

## Method

Build `bench/bench_charade.c` and `bench/bench_extras.c` with `-O3 -march=native`. Each harness warms its workloads, takes the best wall-clock result of seven repetitions, and reports non-serialized RDTSC cycles where available. Optimizer-barrier checksums prevent dead-code elimination and make unintended workload changes visible.

Best-of-seven is useful for regression comparisons but is not a statistical distribution. RDTSC is not serialized and its frequency need not equal the core clock. Treat cycle figures as approximate. Run on an otherwise idle target, pin frequency/CPU where appropriate, and use `perf stat` before making optimization claims.

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCHARADE_NATIVE=ON
cmake --build build/release --target bench_charade bench_extras
./build/release/bench_charade
./build/release/bench_extras
```

## Verified 0.2.0 reference run

Measured in the delivery container on 2026-12-07:

- Linux x86-64, AMD EPYC, two virtual CPUs
- GCC 12.2.0
- `-O3 -march=native -std=c11 -pedantic -Wall -Wextra -Werror`
- 80×24 core cell canvas; 16-byte default cluster capacity

These are delivery-container measurements, not cross-machine performance guarantees.

### Core

| Workload | Latency | Approx. cycles/op | Throughput |
|---|---:|---:|---:|
| UTF-8 widest-line measurement | 815.9 ns | 1,835.8 | 1.23 M text units/s |
| RGB → xterm-256 + ANSI-16 | 12.4 ns | 27.8 | 161.67 M conversions/s |
| Clear + draw full 80×24 canvas | 41,624.5 ns | 93,654.9 | 46.13 M cells/s |
| No-op differential 80×24 frame | 17,611.2 ns | 39,625.2 | 109.02 M cells/s |
| Parse four-key input sequence | 95.5 ns | 214.9 | 41.88 M keys/s |

Optimizer-barrier checksum: `985640494`.

The canvas workload clears all 1,920 cells and draws the same mixed UTF-8 line on every row. The no-op diff still scans both front and back grids and emits the final reset/cursor sequence; it is not a claim of zero output.

### Animation, layout, composition, mouse, and editing

| Workload | Latency | Approx. cycles/op | Throughput |
|---|---:|---:|---:|
| One analytic spring step | 18.4 ns | 41.4 | 54.36 M steps/s |
| Two easing-curve evaluations | 2.3 ns | 5.1 | 882.86 M evaluations/s |
| Compose two layers into 80×24 | 47,299.5 ns | 106,423.8 | 81.18 M destination cells/s |
| Four-child flex layout | 68.1 ns | 153.2 | 73.44 M child layouts/s |
| Mouse press/release click cycle | 33.0 ns | 74.3 | 60.60 M input messages/s |
| Textinput view + edit cycle | 2,433.3 ns | 5,474.9 | 0.41 M cycles/s |

Optimizer-barrier checksum: `849148275`.

The composition number is normalized by the 1,920-cell destination, not by source pixels actually copied. The flex throughput is likewise normalized by four children. The textinput workload includes canvas rendering and an edit; it is not an isolated keystroke parser measurement.

## Hot-path notes

- UTF-8 table lookup is binary search over static intervals; no locale call occurs.
- xterm RGB conversion compares the nearest cube entry and gray entry rather than scanning all 256 colors. ANSI-16 performs a 16-entry linear search.
- `charade_canvas_clear()` is a straightforward cell-store loop. The cell's inline UTF-8 array trades density for simple direct emission; benchmark before reducing or splitting it.
- Window creation binds a pointer/stride view without copying. Clone and composition still stream cells; transparent layers skip zero-length and continuation cells.
- Spring stepping calls libm and uses the closed-form solution appropriate to the damping regime. Do not replace it with a fixed-step integrator without checking frame-rate independence and large-step behavior.
- Flex layout is nonrecursive but performs measurement and redistribution passes over caller scratch. Its cost depends on tree shape, callbacks, and constraint freezing, not just total node count.
- Mouse tracking copies the inline tracker to provide rollback. This is intentionally small and bounded; event-array overflow does not commit partial state.
- A style change emits a full reset. This is intentionally correct and simple. If output bytes dominate, add field-by-field SGR transitions and benchmark terminal bandwidth, not just formatting time.
- `charade_out_format()` uses a 128-byte stack buffer and integer formatting in renderer paths. No frame-path operation calls `malloc`.
- The input parser is incremental and fixed storage. Bracketed paste copies up to the configured cap and consumes the remainder as truncated input.

## Optimization protocol

1. Save both benchmark outputs and checksums.
2. Capture `perf stat -e cycles,instructions,cache-misses,branch-misses` for the target workload.
3. Change one mechanism.
4. Run strict release, ASan/UBSan, TSan, and both deterministic regression drivers.
5. Compare wall time, instructions, cache misses, output bytes, and checksums.
6. Keep the optimization only if the target workload improves materially and correctness remains clean.

Do not add SIMD to grapheme decoding or cell comparison merely because SIMD is available. Profile the actual terminal model before vectorizing. Never fabricate dependency verification or benchmark results; record unavailable tools and unexercised backends as such.
