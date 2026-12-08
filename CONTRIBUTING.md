# Contributing

## Required checks

All C changes must compile with:

```sh
-std=c11 -pedantic -Wall -Wextra -Werror
```

Run the default suite, ASan/UBSan, TSan when synchronization changes, `fuzz_regression`, and `fuzz_extras`. Optimized changes must include before/after results from the affected `bench_charade` or `bench_extras` workload and, where possible, `perf stat` counters. Do not paste performance numbers from another host without labeling them.

## Style and invariants

- Public APIs use `charade_`, documented contracts, explicit errors, and visible ownership.
- Non-aliasing public pointer pairs use `restrict`.
- Hot structures preserve 64-byte alignment through standard C11 mechanisms.
- No C++, exceptions, VLAs, production `assert`, raw hot-path allocation, hidden globals, or implicit threads.
- Invalid byte streams must make progress and remain within caller storage.
- Public header changes require API documentation, tests, and a changelog entry.
- Optional dependencies must remain optional and isolated to their adapter headers/targets.

## Tests

Prefer a focused regression with exact expected bytes/cells over a smoke test. Add malformed and split-input cases for protocols. Test both capacity success and failure. If a sanitizer finds a defect, reduce it to a checked-in test before or with the fix.

## Performance patches

State the workload, compiler, architecture, flags, iteration count, and baseline. Keep behavior and checksum identical. A statistically noisy microbenchmark is not sufficient justification for a larger cell or a branchier decoder.

## Security reports

Do not open a public issue for an exploitable memory-safety flaw. Follow `SECURITY.md`.
