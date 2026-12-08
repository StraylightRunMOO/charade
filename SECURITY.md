# Security policy

## Supported version

Only the latest main branch and newest tagged release receive fixes.

## Reporting

Report memory corruption, sanitizer findings on valid API use, terminal-sequence injection caused by library encoding, and denial-of-service conditions privately to the repository maintainer. Include a minimal C11 reproducer, compiler/version, platform, build flags, input bytes, and sanitizer trace. Do not include credentials or private terminal logs.

Expected response targets are acknowledgement within seven days and a triage decision as soon as a reproducer is available. These are goals, not a paid support SLA.

## Scope notes

Applications must treat terminal output and parsed input as untrusted. Paste truncation is a documented bounded-message behavior, not a lossless arbitrary-size paste API. Same-thread queue misuse, buffers smaller than their declared capacities, and continuing after a documented initialization error are outside the library's safety contract.
