# Charade 0.1.0 — P2 integration verification

Core P2 integration complete locally; no repository/tag created. Source baseline: uploaded charade-v0.1-p2.zip. Existing inline component path remains default. Native compact rendering is an opt-in second backend, not a conversion shim.

## Executed checks

- GCC 14.2 strict C11 release, native: 20/20 CTest targets on final source.
- GCC 14.2 strict C11 release, CHARADE_NATIVE=OFF: 20/20 on final source.
- Clang 17 Debug ASan/UBSan: 20/20 on final source.
- P2.1 suite: 1,000 randomized exact damage maps/run enumerations and count checks, 200 ordered tile enumerations, 3,000 three-way frames with exact emitted bytes and logical snapshot comparison, 500 signed clipped overlays, tracked multiline text, capacity/write failure and recovery, resize, staged migration. Existing P0/P1/P2 property tests retained.
- P2.1 suite compiled and ran with CHARADE_CELL_TEXT_CAP=8 and 255 before the final text-line batching edit; final default-capacity suite verifies that edit. Earlier 8/255 results do not imply all tests were rerun for each configuration.
- Short Clang libFuzzer run, before the text-line batching edit: 202,245 executions, no detected crashes (5 seconds).
- Legacy P1 benchmark: all 16 workload checksums and output-byte counts match. Initial mixed-text drawing regression (~24–26%) was addressed by batching damage at line boundaries. Final comparison with the earlier same-host baseline observed +4.2% at 80x24 and +0.5% at 240x80 for mixed draw, other workloads varied +0.5% to +19.9%. These sequential runs are noisy; do not claim strict performance nonregression. The CSVs preserve the measurements.

## Matched presentation benchmark

AMD EPYC 9V74 virtualized x86-64, GCC 14.2, -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native. POSIX CLOCK_MONOTONIC, 9 batch samples, median and maximum batch-average latency, mode ordering rotated per repetition within each binary. Baseline and candidate are separate binaries run sequentially. Same deterministic RNG/input, counting sink, byte count and inexpensive checksum compared across all modes; independent property tests compare exact bytes. Includes drawing, marks, presentation and commit. Compact uses preinterned tokens. Setup excluded. No-op is just a presentation attempt. Values in microseconds unless explicitly ns.

| Workload | P2 damage | P2 final full inline | P2 final exact inline | P2 final native compact |
|---|---:|---:|---:|---:|
| No-op | 7.06 ns | 56.65 | 8.86 ns | 7.78 ns |
| One point | 3.448 | 95.684 | 0.370 | 0.324 |
| Eight points | 25.993 | 110.085 | 2.172 | 1.984 |
| 64 points | 135.473 | 171.622 | 14.733 | 11.986 |
| 512 points | 307.136 | 300.546 | 95.706 | 78.931 |
| 2048 points | 402.398 | 377.882 | 392.342 | 204.550 |
| 40x10 box | 35.815 | 113.831 | 10.178 | 4.551 |
| Full screen | 418.021 | 417.041 | 411.199 | 136.672 |

See research/p21-baseline.csv, p21-results.csv and p21-tile-threshold.csv. Initial 75% dirty-tile fallback switched too early for scatter; 25% unique marked-cell fallback improved the 512-point case. This is an initial heuristic, not an optimized universal threshold. Marking halo means dirty count is conservative. Full-screen and high-density workloads include serialization costs. No physical terminal, GPU, real network, DRAM bandwidth or multicore scaling measurements. Tiny timings are batch averages, not individual latency observations.

## High style entropy experiment

240x80, 1,024 RGB styles and mixed ASCII/CJK/combining/ZWJ graphemes, randomly placed 64 or 512 updates/frame, 20 warmup frames before timed batches. Preconstructed inline cell templates; inline path parses text per write, compact cached path uses preinterned tokens, compact intern path encodes template on every write (pool generally warmed, not continuous fresh-ID churn). 9 rotated batch samples. Identical byte totals and checksums. Measured before final text-line batching edit (no text-line draw in workload, but put bookkeeping subsequently moved).

| Marks | Inline tracked | Compact cached | Compact checked interning |
|---|---:|---:|---:|
| 64 | 36.16 us | 25.23 us | 30.31 us |
| 512 | 289.97 us | 186.18 us | 226.90 us |

Raw CSV: research/p21-styles.csv. This is not an adversarial hash collision or indefinite style-churn test. Pool capacity and migration tests cover bounded error and staged reclamation, not automatic GC.

## Build/reproduce

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
CC=clang cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=address,undefined
cmake --build build-san --parallel
ctest --test-dir build-san --output-on-failure
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude research/bench_p21.c -o bench_p21
./bench_p21
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude research/bench_p21_styles.c -o bench_p21_styles
./bench_p21_styles
# P2 baseline: same bench_p21.c with -DBASELINE and -I pointing at prior P2 include directory
```

## Decisions and remaining gates

- Existing inline API and components retained as default/reference. Native compact screen accepts compact canvases directly, but the existing widget and program APIs are not yet backend-generic. Retained widget invalidation, generic layered ownership and scheduling are future phases.
- Manual damage changed from row-level to complete cell footprints including repaired wide partners. Binding automatically marks core drawing operations; direct raw writes still need explicit marks. Automatic marks do not infer which removed/moved layer needs reconstruction.
- Compact pool migration is staged, not in-place, and caller controls publication and retirement of every live token. No transparent/extended style resource protocol yet. 4/16-byte codecs remain experiments.
- Morton/recursive Moore optional traversal uses scratch sorting, not a global continuous curve or GPU optimization claim. No dirty-list-on-mark backend, GPU traces, cache counter or ARM benchmark performed. Keep these research questions open.
- No new external platform/PTY/physical terminal/optional adapter/Tsan checks. Full UAX #29, protocol resource lifetimes and P1 SGR/cursor cost optimization remain open.
