# Porting and custom backends

The core requires C11, integer types, bool, and libc memory/formatting routines. It has no POSIX or Notcurses dependency. Animation, flex, and component users may also need the platform math library (`libm`). Terminal input and output are separate policies.

## Backend interface

```c
typedef struct charade_backend {
    void *ctx;
    charade_status (*poll)(void *ctx, int timeout_ms);
    charade_status (*read)(void *ctx, char *data, size_t cap, size_t *len);
    charade_write_fn write;
    uint64_t (*monotonic_ms)(void *ctx);
} charade_backend;
```

- `poll`: return `CHARADE_OK` when read can progress, `CHARADE_AGAIN` on timeout, or an error. Respect zero and finite timeouts; -1 requests blocking until an event.
- `read`: fill up to `cap` bytes and set `len`. Never return a length above cap. Split terminal sequences are valid.
- `write`: consume all bytes or return an error. It may retry partial platform writes.
- `monotonic_ms`: return a monotonically nondecreasing millisecond clock. Timers and Escape disambiguation need it.

All callbacks execute on the program thread/fiber. They must not call `charade_program_send()` from another execution context.

## Windows

Use a Win32 console backend or Notcurses. A native backend should:

1. save and restore console input/output modes;
2. enable virtual terminal input/output when available;
3. translate `KEY_EVENT`, `MOUSE_EVENT`, and `WINDOW_BUFFER_SIZE_EVENT` into `charade_msg` values, or emit VT input for the common parser;
4. use `WriteConsoleOutput` for a cell-native renderer or a byte writer for ANSI;
5. use `QueryPerformanceCounter` for the monotonic clock;
6. handle UTF-8 codepage setup without changing global application state unexpectedly.

The default CMake build omits the POSIX counter, editor, and motion examples on Windows. Core and expanded tests, noninteractive component/dashboard/style examples, and benchmarks remain portable; benchmark timing uses C11 `timespec_get`. A Windows Console input backend and Kitty keyboard-protocol support are not included; see `COMPATIBILITY.md`.

## Embedded or custom display

Supply a writer that consumes ANSI or skip `charade_screen` and traverse the final canvas directly. For cell-native hardware, each owner cell contains UTF-8 and semantic colors; continuation cells mark the second column. `charade_notcurses_present()` is a small reference for this traversal.

## Resize

Storage is fixed. Query the platform size, then either:

- keep a maximum-size canvas and send a logical `CHARADE_MSG_RESIZE` to the model;
- reinitialize the program at a safe boundary with new caller storage; or
- implement a custom renderer over a subrectangle.

Do not change the canvas width/height without ensuring the underlying stride and cell capacity still cover every row.
