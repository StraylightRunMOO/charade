# P1 verification — 0.1.0 development snapshot

Baseline: exact uploaded steep-v0.2.1-p0.zip. Candidate: this source tree; no upstream commit or tag. Active version reset at user request. The name was provisional at P1; Charade was selected in P2.

## Executed verification

- GCC 14.2.0, native release: 18/18 CTest targets passed.
- GCC portable release (`CHARADE_NATIVE=OFF`): 18/18 passed.
- Clang 17.0.0, ASan + UBSan debug: 18/18 passed.
- P1 differential suite under Clang ASan/UBSan with cell text capacities 8 and 255: both passed.
- libFuzzer UTF-8 target: 186,103 executions in 5 seconds, no detected crash. Short smoke run only.
- P1 suite: 5,000 randomized fill and indexed composition comparisons against per-cell reference, 10,000 ASCII/Unicode boundary measurements against scalar measurement using the same grapheme implementation, exact-capacity and cursor-aware no-op regressions. P0 independent ANSI model still passes 2,000 frames, now clearing captured sink length before every frame.

## Matched benchmark

AMD EPYC 9V74 x86-64 virtual machine, GCC 14.2.0, strict C11, `-O3 -march=native`, CPU affinity 0, POSIX CLOCK_MONOTONIC, warm-up followed by nine batch samples. Median ns/op and nearest-rank p95 of batch averages (maximum of nine, **not** per-frame tail latency). P0 measured first, candidate measured separately after bulk fill tuning. Not interleaved; frequency/noise uncontrolled. The common benchmark checks status on every operation and hashes final cell text, width, continuation and foreground kind/index (other style fields are default). All 16 checksums match. Full semantic tests independently check style equivalence. No real terminal, GPU, transport, cache counters or ARM measurements.

| Size | Workload | P0 µs | P1 µs | Speedup | Sink bytes/op |
|---|---|---:|---:|---:|---:|
| 80x24 | ascii-width-4096 | 105.488 | 1.277 | 82.58× | 0.00 → 0.00 |
| 80x24 | mixed-width | 1.099 | 0.204 | 5.39× | 0.00 → 0.00 |
| 80x24 | fill-ascii | 63.696 | 2.982 | 21.36× | 0.00 → 0.00 |
| 80x24 | fill-wide | 46.599 | 3.072 | 15.17× | 0.00 → 0.00 |
| 80x24 | draw-mixed | 70.747 | 16.085 | 4.40× | 0.00 → 0.00 |
| 80x24 | blit | 75.794 | 11.575 | 6.55× | 0.00 → 0.00 |
| 80x24 | compose | 83.536 | 12.457 | 6.71× | 0.00 → 0.00 |
| 80x24 | unchanged-frame | 26.440 | 8.569 | 3.09× | 20.00 → 0.00 |
| 80x24 | one-cell-change | 36.038 | 11.279 | 3.20× | 29.00 → 29.00 |
| 240x80 | fill-ascii | 658.510 | 12.784 | 51.51× | 0.00 → 0.00 |
| 240x80 | fill-wide | 478.875 | 14.595 | 32.81× | 0.00 → 0.00 |
| 240x80 | draw-mixed | 269.797 | 62.196 | 4.34× | 0.00 → 0.00 |
| 240x80 | blit | 747.842 | 83.348 | 8.97× | 0.00 → 0.00 |
| 240x80 | compose | 833.203 | 89.376 | 9.32× | 0.00 → 0.00 |
| 240x80 | unchanged-frame | 253.306 | 74.125 | 3.42× | 20.00 → 0.00 |
| 240x80 | one-cell-change | 255.285 | 91.490 | 2.79× | 30.00 → 30.00 |

Unchanged and one-cell frames include clearing/reconstructing the back canvas, checking public cells and serialization into a counting sink. No-op still scans cells and swaps buffers; true retained rendering belongs to P2. Full-frame output and high-entropy style sequences remain future benchmarks. ASCII width workload is a synthetic 4 KiB printable span. Mixed workload uses one line with ASCII, CJK, combining and emoji. No SIMD-specific implementation is required for these improvements. Timings are not guarantees.

## Reproduce

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
CC=clang cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=address,undefined -DCHARADE_BUILD_FUZZERS=ON
cmake --build build-san -j
ctest --test-dir build-san --output-on-failure
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude research/bench_p1.c -o bench_p1
./bench_p1
```

To compare P0, compile the same `research/bench_p1.c` against the extracted P0 archive include directory, using identical flags. See raw CSVs in research/. No-op byte counts intentionally differ. Remaining P1 work: SGR and cursor/run cost optimization, more diverse workload distributions and real-terminal testing. P0 external release gates remain. No final name selected; historical archive IDs intentionally preserved.
