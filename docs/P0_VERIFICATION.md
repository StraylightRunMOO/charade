# Charade 0.2.1 candidate — local P0 verification

No tag or upstream commit was made. The original uploaded source and first-pass source remain unchanged. This record is separate from the historical v0.2.0 verification. All new APIs are same-thread and allocation-free; changed public struct layouts require recompilation. The legacy init APIs still rely on the caller supplying correctly sized arrays; the new resize APIs accept explicit capacities. Disjoint storage is a contract, not a general overlapping pointer range detector.

## Executed checks

Environment: Linux x86-64 virtualized AMD EPYC 9V74, GCC 14.2.0, Clang 17.0.0. C11 strict flags `-std=c11 -pedantic -Wall -Wextra -Werror`. GCC release additionally `-O3 -march=native`.

| Check | Result |
|---|---|
| GCC release CTest | 17/17, including all three example smoke tests |
| Clang Debug ASan+UBSan CTest | 17/17, halt on error and leak detection |
| Original audit regressions | 10/10 plus six first-pass assertions |
| Canvas mutation properties | 20,000 deterministic mutations; stride padding canaries and wide-cell/UTF-8 invariants |
| Parser properties | 500 trials of known mixed sequence, 1,500 random streams × four fragmented trials (6,500 total); capacity 1–3, semantic message equality |
| Flex properties | 5,000 random weighted layouts with exact total width and contiguous boundaries; nonfinite overflow case |
| ANSI round trips | 2,000 randomized frames compared to a separate minimal interpreter for CUP, ED2, ANSI16 foreground/background, ASCII and one wide CJK glyph |
| Failure injection | Every possible partial-write prefix of the test redraw; stream becomes uncertain, subsequent output refused, simulated external reset and full redraw |
| Resize/fairness | One-slot input queue with two repeating timers; capacity rollback, program resize event, cursor hiding |
| Painted ownership | Clipped and occluded wide glyph halves; capacity error |
| Configuration builds | cell/paste 8/32 and 255/512 strict GCC, full P0 property suite passed |
| libFuzzer smoke | 202,188 executions in 6 seconds, no detected crash, existing UTF-8/input fuzz target |

## Preliminary matched benchmark

Identical existing benchmark source with iteration counts reduced to 1% (best of seven, existing wall-clock timing, checksum). Same compiler and flags for both first-pass and candidate code. Not a full benchmark or tail-latency study; no claims from RDTSC values as actual core cycles. Checksum matched (9,856,955). The no-op case still reconstructs the back buffer.

| Workload | First P0 pass | P0 candidate | Latency change |
|---|---:|---:|---:|
| UTF-8 width | 1018.1 ns | 1012.2 ns | -0.6% |
| RGB quantization pair | 17.6 ns | 17.6 ns | ~0% |
| Canvas draw 80×24 | 61.79 µs | 63.55 µs | +2.8% |
| Unchanged frame 80×24 | 17.57 µs | 22.11 µs | +25.8% |
| Four input keys | 137.3 ns | 174.0 ns | +26.7% |

The presentation validation and additional parser checks plausibly contribute to the regression, but these measurements do not isolate causes. P1 should fuse validation and diffing, use trusted internal cell constructors, and preserve the checked direct-write boundary. Do not claim an optimization from this hardening pass.

## Remaining release gates

The bounded grapheme algorithm is not full UAX #29; terminal width tables and width negotiation are incomplete. Some component-specific tab/geometry paths remain to be audited. The new minimal ANSI interpreter is deliberately not a full emulator or physical PTY test; real partial-write parser recovery, terminal capabilities, physical resize notifications and cross-terminal behavior remain unverified. The host must establish a clean terminal stream before `charade_screen_recover`; it is not an automatic reset. Source and destination arrays must be disjoint, with the stated exception of an individual canvas put source. Optional adapters, ARM, macOS, Windows and TSan have not been retested. Custom-command queue exhaustion is an explicit error, not a resumable producer contract. Full arbitrary min/max constraint feasibility and component differential fuzzing remain future work. The damage hierarchy, compact cells, custom protocol, and Cassowary are still research/next phases, not included as production features. See CHARADE.md for tracked gates.

## Reproduce

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
CC=clang cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=address,undefined -DCHARADE_BUILD_FUZZERS=ON
cmake --build build-san --parallel
ctest --test-dir build-san --output-on-failure
./build-san/fuzz_utf8 -max_total_time=30 -print_final_stats=1
```
