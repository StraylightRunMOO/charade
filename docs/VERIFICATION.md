# Verification record — original v0.2.0

This is the archive-supplied historical record, not a new verification claim. See [P0_VERIFICATION.md](P0_VERIFICATION.md) for the 0.2.1 candidate run.

Delivery verification was performed on 2026-12-07 with GCC 12.2.0 on Linux x86-64. CMake 4.5.1 and Ninja 1.13.0 were used for the build-system matrix. Results below describe checks actually executed; unavailable tools and disabled external adapters are listed separately.

## Executed build and test matrix

Every in-repository C target compiled with `-std=c11 -pedantic -Wall -Wextra -Werror`; optimized targets also used `-O3 -march=native`. The POSIX examples used `_POSIX_C_SOURCE=200809L`.

| Build | Result | Executed entries |
|---|---|---:|
| Release | Passed | 15/15 CTest entries |
| ASan + UBSan, leak detection and halt-on-error | Passed | 15/15 CTest entries |
| Separate TSan, halt-on-error | Passed | 15/15 CTest entries |

The 15 entries comprise ten focused suites (`core`, `extended`, `input`, `program`, `primitives`, `anim`, `compose`, `flex`, `mouse`, `components`), two deterministic drivers (`fuzz_regression`, `fuzz_extras`), and three noninteractive example smoke tests (`components`, `dashboard`, `motion --capture`). The focused suites contain **72 test functions**: 31 core-era tests and 41 expanded tests.

`fuzz_regression` completed 20,000 deterministic arbitrary-byte cases across strict UTF-8, grapheme, canvas, input, and style paths. `fuzz_extras` completed 10,000 mixed iterations across expanded primitives, animation, composition, flex, mouse, and component paths. These are reproducible regression drivers, not substitutes for coverage-guided fuzzing.

The sanitizer runs exercise the library's single-threaded contracts. TSan cleanliness does not make `charade_program_send()` or caller-owned queues cross-thread safe; producers must synchronize externally or hand messages through an application channel.

## Additional executed checks

- GCC `-fanalyzer` completed cleanly for both the core and expanded implementation translation units.
- Component, dashboard, and motion examples executed and produced valid captured output.
- Motion capture validated as UTF-8: 25,349 bytes and 72 explicit OSC-delimited frames. The final terminal-restoration chunk was excluded from the GIF. Pillow coalesced duplicate output into 28 physical GIF frames.
- Real Memento/Suspenders and Telnetty integration targets compiled through CMake with strict warnings.
- `charade_suspenders` executed successfully with actual upstream sources and the Suspenders poll backend.
- A real POSIX loopback Telnet session completed negotiation, received the initial frame and an ANSI differential update, reconstructed the final screen containing `value: 1`, and quit cleanly; the condition-driven smoke client read 3,230 bytes in the final run. Raw Telnet IAC negotiation was handled as protocol data rather than decoded as UTF-8.
- CMake installation/export completed, including all public headers, `charadeConfig.cmake`, target files, `compile_commands.json` in the build, and pkg-config metadata.
- A separate installed-package consumer configured with `find_package(charade 0.2 CONFIG REQUIRED)`, built, and executed successfully. Installed `charade.pc` reports `Version: 0.2.0`.
- Both optimized benchmark executables ran with optimizer-barrier checksums; measurements and units are in `PERFORMANCE.md`.
- README PNG/GIF assets were regenerated from the real example binaries by `tools/render_readme_media.py`. Media capture exposed a malformed help-bullet length; the implementation and a direct cell-byte regression test were fixed and rerun.

## Coverage

An aggregate GCC `--coverage -O0` run over the public core and expanded headers, measured with gcovr, reports:

- **95.3% lines** — 2,863 of 3,005
- **98.2% functions** — 221 of 225
- **71.6% branches** — gcovr's branch metric

The denominator covers the instrumented public-header implementation paths included in the aggregate run, not disabled external-dependency adapters. Defensive error branches, platform-specific paths, and terminal disagreement cases account for some uncovered branches. Coverage is a defect-finding guide, not proof of correctness; these gcovr branch figures are not directly comparable to the earlier per-suite `gcov` branch-taken metric.

## Verified external integrations

| Dependency | Version/revision used | Verification | Boundary |
|---|---|---|---|
| Memento | 3.1.1 | Compiled and ran through the Suspenders example | Long-lived arena owns front/back grids; destroyed before runtime shutdown |
| Suspenders | 1.2.2 | Compiled and ran with `SUSPENDERS_FORCE_POLL=1` | Producer fiber/channel and UI fiber exercised; **io_uring/liburing was not exercised** |
| Telnetty | 1.2.1 | Compiled and passed a real loopback socket session | Core/options only; compression was not required or exercised |

Memento and Suspenders implementation macros occur once in the required order. Channel and arena cleanup occur before `suspenders_shutdown()`, which also tears down Memento in the verified integration. Telnetty owns Telnet framing; the host owns sockets, `poll`, clocks, pending output, partial nonblocking writes, and backpressure.

## Not executed or not claimed

- Clang was unavailable in the delivery container. The optional libFuzzer target is wired in CMake, but **no libFuzzer execution is claimed**.
- Notcurses, chroma, ChromaCrusher, and halyard were not installed in the delivery container. Their isolated adapters remain disabled by default and were not compile-verified in this run. The default build and tests do not require them.
- The Suspenders io_uring backend was not built or run. Verified results apply to the poll backend only.
- No Windows Console, Kitty keyboard, terminal-query, or OS suspend/resume implementation is claimed; see `COMPATIBILITY.md`.
- Benchmark numbers are reference-container results only. No cross-platform performance or upstream dependency result has been inferred.

## Reproduce the standard matrix

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
cmake --install build/release --prefix "$PWD/stage"

cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=address,undefined
cmake --build build/asan --parallel
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build/asan --output-on-failure

cmake -S . -B build/tsan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=thread
cmake --build build/tsan --parallel
TSAN_OPTIONS=halt_on_error=1 ctest --test-dir build/tsan --output-on-failure

./build/release/bench_charade
./build/release/bench_extras
```

For optional integrations, provide `CHARADE_MEMENTO_INCLUDE_DIR`, `CHARADE_SUSPENDERS_INCLUDE_DIR`, and `CHARADE_TELNETTY_INCLUDE_DIR`, or use `CHARADE_FETCH_DEPS=ON`. Use `CHARADE_SUSPENDERS_FORCE_POLL=ON` on a host without liburing. See `STRAYLIGHT.md` for the ownership and shutdown sequence.
