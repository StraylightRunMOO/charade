# P3 local verification

Baseline: `charade-v0.1-p2-final.zip`; source extracted into a fresh tree; original unchanged. Active version 0.1.0. GCC 14.2 and Clang 17.0, x86-64 KVM AMD EPYC 9V74; `-std=c11 -pedantic -Wall -Wextra -Werror`. Native GCC release uses `-O3 -march=native`, portable GCC `CHARADE_NATIVE=OFF`, sanitizer Clang debug `SANITIZE=address,undefined`. All three CTest runs passed 22/22. Existing 20 suites are retained plus `p3` and `example_layout`. Clang initially diagnosed suspicious adjacent string literals in a test; parenthesized intentionally concatenated literal, then rebuilt successfully.

P3 suite: 5,000 randomized nested row/column trees, 2,000 randomized explicit grids with spans, 3,000 exact compact/reference logical paint comparisons, 2,000 constraint-island width/preference edits against analytic clamp, 1,024-deep tree, max/zero geometry, cache/revision and generation gate, failed layout rollback, explicit infeasible and atomic paired edits, shared-boundary rounding, style/glyph clipping. Independent LP oracle (SciPy 1.17.0/HiGHS) compared 960 cases: 827 feasible, 133 infeasible; required residuals <=1e-6 and objectives match within 1e-5 absolute / 1e-7 relative tolerance. Oracle uses small integer-scale bounded constraints, not an adversarial numerical suite.

## Benchmark

`research/p3-results.csv` is the final measured run. `research/bench_p3.c`: strict C11, GCC native release; monotonic clock; nine batch samples, median ns/call; interleave old/new for layout and solver; exact matched simple legacy/new box geometry before timing; solver values checked every iteration. Cached measurement callback is trivial; no-op generation gate called indirectly through volatile function pointer to prevent compiler eliminating the call. It is NOT a full application/layout/frame timing. Counts include root for layout, constraints for solver. Solver timings include transactional buffer copy and query, cold rebuild includes full reconstruction. Synthetic chain uses required equality constraints; not representative of arbitrary sparse/dense topology. No tail-latency or throughput claim outside these cases.

| Workload | Baseline | New |
|---|---:|---:|
| 11-node flat layout | 229.58 ns | 747.58 ns |
| 101-node flat layout | 2.398 us | 7.453 us |
| 1,001-node flat layout | 23.553 us | 94.083 us |
| 101-node chain | 9.657 us | 10.047 us |
| 1,001-node chain | 1.155 ms | 102.775 us |
| 1,001-node unchanged generation gate | N/A | 4.71 ns |
| 5-constraint split pane cold vs RHS edit | 793.72 ns | 55.40 ns |
| 10-constraint chain cold vs edit | 9.589 us | 156.75 ns |
| 50-constraint chain cold vs edit | 602.966 us | 3.458 us |
| 100-constraint chain cold vs edit | 4.943 ms | 14.242 us |

Split pane mean pivots: cold 5.000, edit 0.020. Two tableau+index buffers: 5-row split pane 3,016 B; 10-chain 11,760 B; 50-chain 218,800 B; 100-chain 837,600 B. Full layout 3–4x slower for simple flat cases; new engine tracks more geometry/caches and offers grid/spans, clips, and invalidation. Deep tree improvement follows eliminating repeated ancestor walks. No-op gate requires complete caller-supplied generation contract. No claim of performance nonregression for legacy P1/P2 benchmarks, which were not rerun in this pass. No fresh ARM, physical terminal, optional adapter, TSan or full Unicode conformance runs.
