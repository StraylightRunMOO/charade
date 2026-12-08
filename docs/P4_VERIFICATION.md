# P4 verification — CHARADE-X experimental v1

Package version 0.1.0, protocol version 1. Baseline: charade-v0.1-p3-final.zip. No repository, external client changes, or release tag.

## Results

- Native GCC strict release: 26/26 CTest suites passed.
- Portable GCC strict release (CHARADE_NATIVE=OFF): 26/26 passed.
- Clang Debug ASan/UBSan: 26/26 passed. Final additions to P4-specific tests were rerun in all three configurations. Prior unaffected suite binaries retained.
- P4: 3,000 randomized fragmented frame iterations across binary, DCS+CSI, and DCS without CSI or RLE. Exact comparison of committed cell tokens, base styles, glyph bytes/widths, cursor, epoch and sequence against sender. Periodic reset, resizing, padded stride, wide glyphs, combining marks, ZWJ emoji and styles exercised.
- Initial-frame truncation at every byte boundary in binary and DCS; no premature commit. Truncated epoch replacement preserves prior committed grid/epoch. Simulated output capacity failure, partial sink write, rejected orphan wide continuation, explicit ABORT, control glyph, repeat expansion budget, CSI integer overflow, unsupported effect, negotiated offer intersection, driven program input and same-size resize tested.
- Independent Python decoder: 22 canonical records in demo, 2 frames, all 240 final cells, expected gradient/glow/animation resources and binary/DCS equivalence. Not a comprehensive second validator or raster oracle.
- Clang libFuzzer (ASan/UBSan): 876,995 executions in 7 seconds, no detected crashes; seeded with independently encoded binary and DCS frames. Short smoke run, not exhaustive. Linker emitted an `.eh_frame_hdr` warning while linking libFuzzer; executable ran successfully.
- Header compile with CHARADE_CELL_TEXT_CAP=8 and 255 under strict GCC warnings; full protocol randomized suite uses default 16 bytes, as 8 bytes cannot hold its ZWJ sample.

## Benchmark

AMD EPYC 9V74 virtualized x86-64, GCC 14.2.0, `-std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native`, monotonic clock, 240x80 grid, median of nine batches of 128 frames, 16 warm-up frames. Deterministic ASCII mutations, warmed single base style, RLE and CSI enabled; no compression/TLS/PTY/network/GPU. Sender modes use a counting sink; loopback modes additionally parse and commit on a C reference receiver. Snapshots checked byte-for-byte at batch end. Sequential timing, not interleaved, no tail-latency claim. The reference receiver copies and validates the full grid at each nonempty frame; sender timings do not include that work. `research/p4-results.csv` contains all 35 rows.

|Workload|ANSI sender ns|Binary sender ns|DCS sender ns|Binary loopback ns|ANSI B/frame|Binary B/frame|DCS B/frame|
|---|---:|---:|---:|---:|---:|---:|---:|
|Idle|7.04|13.22|13.23|13.23|0|0|0|
|1 point|314.92|182.30|271.49|25113.64|29.50|49.00|129.36|
|8 points|1718.31|928.16|1131.20|25705.13|95.68|174.86|457.99|
|64 points|12130.25|6484.18|7567.18|32279.60|617|1169.08|3054.01|
|512 points|76618.50|40376.25|48722.95|72999.48|4596.34|8732.03|22801.72|
|40x10 rectangle|4220.14|2226.41|2508.62|27532.52|500|211|552.36|
|Full uniform fill|126873.85|63669.73|64074.16|112149.68|19771|1471|3842.36|

The binary protocol is cheaper to encode for these nonempty workloads but NOT universally more bandwidth-efficient than ANSI; isolated characters have transaction and token overhead. Uniform fills benefit from repeated tokens. Dense heterogeneous text may be larger than ANSI. No comparison to compressed streams or actual end-to-end rendering. Idle no-op timing is per-call only. The 25 us sparse receiver overhead motivates a dirty-run receiver before high session counts. A small demo with 2 styles/1 paint/1 glyph sends a 495-byte initial binary keyframe and 83-byte six-character update; idle 0 B. Demo capture includes two committed frames.

## Reproduce

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/charade_extended
./build/charade_extended --binary > /tmp/demo.bin
./build/charade_extended --dcs > /tmp/demo.dcs
python3 research/check_x_vectors.py
cc -std=c11 -pedantic -Wall -Wextra -Werror -O3 -march=native -Iinclude research/bench_p4.c -lm -o /tmp/bench_p4
/tmp/bench_p4
CC=clang cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=address,undefined -DCHARADE_BUILD_FUZZERS=ON
cmake --build build-san -j
ctest --test-dir build-san --output-on-failure
cp -R research/protocol-vectors/fuzz-seeds /tmp/chx-fuzz-seeds
./build-san/fuzz_x /tmp/chx-fuzz-seeds -max_total_time=30 -print_final_stats=1
```

## Remaining work and choices

- No mixed ANSI stream parser or private SGR/style selector; negotiated dedicated DCS and binary modes only. Namespace provisional, no collision/intermediary compatibility test. Ordinary terminals remain ANSI.
- No actual paint/glow/transform/animation rasterization, GPU or spiritty changes. Effect descriptor render semantics need P5 spec and pixel oracle.
- Sender extension map uses existing base style IDs, cannot distinguish two rich styles with the same fallback; variant-aware interning/paint API needed. Wire and receiver do permit distinct style IDs with identical base fallback. Unsupported effects require explicit application lowering; no automatic capability downgrade.
- Negotiation helpers, not an authenticated transport handshake implementation. No input-event wire encoding, remote ACK, resumable reconnection, midstream recovery, fragmented transaction submission across separate writer calls, or resource retirement ACK. The receiver is fail-stop on any malformed record, preserving prior commit. Host must impose timeouts and quotas; sender uses bounded whole-frame output storage.
- Reference receiver stages/validates full grid and reserves two resource banks. Not yet dirty-region optimized. Keyframe must fit negotiated transaction and output limit. Width-policy negotiation and full Unicode conformance pending.
- No full P1/P2 matched performance regression rerun, TSan, ARM, macOS, Windows or actual terminal/client interoperability verification in this pass. Prior P3 release gates remain.
