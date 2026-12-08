# P3 final verification

## Executed checks

GCC 14.2 native Release (`-O3 -march=native`), GCC 14.2 portable Release (`CHARADE_NATIVE=OFF`), Clang 17 Debug ASan/UBSan (`SANITIZE=address,undefined`), strict `-std=c11 -pedantic -Wall -Wextra -Werror`. All three registered CTest suites: **24/24**. Native 2.89 s, portable 2.89 s, sanitized 25.82 s in the final logged run (before counter-example-only update; rebuilt counter separately in all three configurations).

- Compact component suite: all 12 original component test groups with all 14 native paint methods; existing expected-cell assertions run against compact grid expanded only for test inspection.
- Scene suite: 2,000 randomized overlay moves/resizes including wide glyphs and overlapping clips; compare actual logical cells against a full inline scene repaint, present each compact frame; callback failure preserves scene map; reject scene/presentation map alias.
- Compact message loop: initial frame, idle skip, queued key update, resize event, quit, no allocated inline grids.
- Edge anchors: 298 widths, integer exact expected coordinates, out-of-range edge rejection preserves geometry.
- Marionette residual diagnostics: required residuals, strong/weak costs, stale RHS rejection and successful RHS update.
- Independent SciPy/HiGHS oracle: 827 feasible and 133 infeasible, 960 total cold/edit comparisons matched after rename. The independent standalone CMake test also passes (1/1); numerical tests are not exhaustive.
- Native and sanitized POSIX counter smoke tests (`research/check_counter_pty.py`): initial frame, key/quit, clean exit, exact saved termios restored. PTY smoke, not physical terminal compatibility or full terminal emulation.

## Scene benchmark

`research/bench_scene.c`, `research/p3final-scene.csv`: virtualized AMD EPYC 9V74 x86-64, GCC 14.2, strict C11, `-O3 -march=native`, monotonic clock, 128 updates per batch, median of nine alternating-order batch samples. 240x80 compact screen, 24 background panels plus moving overlay; both paths apply the same geometry changes, mark old/new clips, reconstruct scene, and present to a sink that hashes every emitted byte. Full baseline forces full scene reconstruction; incremental path reconstructs only dirty row bands. No inline-grid conversion. Byte totals and hashes agree within each matched pair. Independent scene tests compare actual cells. Hash equality is not a mathematical proof of byte equality. No physical terminal I/O in benchmark.

| Overlay height | Full repaint (us) | Dirty rows (us) | Speedup |
|---:|---:|---:|---:|
| 1 | 102.797 | 7.472 | 13.76x |
| 4 | 97.251 | 12.828 | 7.58x |
| 16 | 107.767 | 42.218 | 2.55x |
| 64 | 154.263 | 148.628 | 1.04x |

The benchmark was rerun with the final source, including root-canvas descriptor checks. Dense changes benefit little from incremental scene reconstruction. No fresh matched P1/P2 or P3 layout timings are claimed here; historical results remain in previous reports. ARM, macOS, Windows, TSan, optional adapters, long-running fuzzer sessions, full Unicode conformance, external terminals and extended protocol remain unverified. Sparse Marionette and fine-grained subtree relayout are not implemented. New compact runtime is preferred; legacy inline API and older adapters remain reference/compatibility paths. No upstream repository/tag created.

## Reproduce

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
CC=clang cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=address,undefined
cmake --build build-san --parallel
ctest --test-dir build-san --output-on-failure
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude research/bench_scene.c -lm -o bench_scene
./bench_scene
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -Iinclude research/marionette_oracle_driver.c -lm -o marionette_oracle_driver
python research/check_marionette_scipy.py ./marionette_oracle_driver
python research/check_counter_pty.py ./build/charade_counter
```
