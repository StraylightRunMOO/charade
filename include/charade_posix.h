/* charade_posix.h -- optional POSIX.1 terminal backend for charade.h (MIT) */
#ifndef CHARADE_POSIX_H_INCLUDED
#define CHARADE_POSIX_H_INCLUDED

#include "charade.h"

#if !defined(_WIN32)
#include <termios.h>

/** POSIX terminal state. Initialization/restoration may use libc; I/O may not allocate. */
typedef struct charade_posix_terminal {
    int input_fd;
    int output_fd;
    struct termios saved;
    charade_caps caps;
    bool raw_enabled;
} charade_posix_terminal;

/** Initialize a POSIX terminal; raw_mode disables echo, canonical input and signals. */
charade_status charade_posix_init(charade_posix_terminal *terminal, int input_fd,
                              int output_fd, bool raw_mode);
/** Restore the exact saved termios state. Safe to call twice. */
charade_status charade_posix_restore(charade_posix_terminal *terminal);
/** Query the terminal window size through TIOCGWINSZ. */
charade_status charade_posix_window_size(charade_posix_terminal *terminal,
                                     uint32_t *width, uint32_t *height);
/** Return a charade_backend view referencing terminal; terminal must outlive it. */
charade_backend charade_posix_backend(charade_posix_terminal *terminal);

#endif /* !_WIN32 */
#endif /* CHARADE_POSIX_H_INCLUDED */

#if defined(CHARADE_POSIX_IMPLEMENTATION) && !defined(_WIN32)
#ifndef CHARADE_POSIX_IMPLEMENTATION_ONCE
#define CHARADE_POSIX_IMPLEMENTATION_ONCE

#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static charade_status charade__posix_poll(void *ctx, int timeout_ms)
{
    charade_posix_terminal *terminal = (charade_posix_terminal *)ctx;
    struct pollfd descriptor;
    int result;
    descriptor.fd = terminal->input_fd;
    descriptor.events = POLLIN;
    descriptor.revents = 0;
    do { result = poll(&descriptor,1u,timeout_ms); } while (result < 0 && errno == EINTR);
    if (result < 0) return CHARADE_ERR_IO;
    if (result == 0) return CHARADE_AGAIN;
    if ((descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) return CHARADE_ERR_IO;
    return (descriptor.revents & POLLIN) != 0 ? CHARADE_OK : CHARADE_AGAIN;
}

static charade_status charade__posix_read(void *ctx, char *data, size_t cap, size_t *len)
{
    charade_posix_terminal *terminal = (charade_posix_terminal *)ctx;
    ssize_t result;
    if (len == NULL) return CHARADE_ERR_NULL;
    if (cap > (size_t)SSIZE_MAX) cap = (size_t)SSIZE_MAX;
    do { result = read(terminal->input_fd,data,cap); } while (result < 0 && errno == EINTR);
    if (result < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) { *len = 0u; return CHARADE_AGAIN; }
        return CHARADE_ERR_IO;
    }
    *len = (size_t)result;
    return result == 0 ? CHARADE_AGAIN : CHARADE_OK;
}

static charade_status charade__posix_write(void *ctx, const char *data, size_t len)
{
    charade_posix_terminal *terminal = (charade_posix_terminal *)ctx;
    size_t offset = 0u;
    while (offset < len) {
        size_t amount = len - offset;
        ssize_t result;
        if (amount > (size_t)SSIZE_MAX) amount = (size_t)SSIZE_MAX;
        result = write(terminal->output_fd,data + offset,amount);
        if (result < 0) {
            if (errno == EINTR) continue;
            return CHARADE_ERR_IO;
        }
        if (result == 0) return CHARADE_ERR_IO;
        offset += (size_t)result;
    }
    return CHARADE_OK;
}

static uint64_t charade__posix_now(void *ctx)
{
    struct timespec ts;
    (void)ctx;
    if (clock_gettime(CLOCK_MONOTONIC,&ts) != 0) return 0u;
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

charade_status charade_posix_init(charade_posix_terminal *terminal, int input_fd,
                              int output_fd, bool raw_mode)
{
    struct termios raw;
    if (terminal == NULL) return CHARADE_ERR_NULL;
    memset(terminal,0,sizeof(*terminal));
    terminal->input_fd = input_fd;
    terminal->output_fd = output_fd;
    terminal->caps.color = charade_color_profile_detect(getenv("TERM"),getenv("COLORTERM"));
    terminal->caps.utf8 = true;
    terminal->caps.alternate_screen = true;
    terminal->caps.bracketed_paste = true;
    terminal->caps.mouse = false;
    if (!raw_mode) return CHARADE_OK;
    if (tcgetattr(input_fd,&terminal->saved) != 0) return CHARADE_ERR_IO;
    raw = terminal->saved;
    raw.c_iflag &= (tcflag_t)~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR |
                               IGNCR | ICRNL | IXON);
    raw.c_oflag &= (tcflag_t)~OPOST;
    raw.c_lflag &= (tcflag_t)~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    raw.c_cflag &= (tcflag_t)~(CSIZE | PARENB);
    raw.c_cflag |= CS8;
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(input_fd,TCSAFLUSH,&raw) != 0) return CHARADE_ERR_IO;
    terminal->raw_enabled = true;
    return CHARADE_OK;
}

charade_status charade_posix_restore(charade_posix_terminal *terminal)
{
    if (terminal == NULL) return CHARADE_ERR_NULL;
    if (!terminal->raw_enabled) return CHARADE_OK;
    if (tcsetattr(terminal->input_fd,TCSAFLUSH,&terminal->saved) != 0) return CHARADE_ERR_IO;
    terminal->raw_enabled = false;
    return CHARADE_OK;
}

charade_status charade_posix_window_size(charade_posix_terminal *terminal,
                                     uint32_t *width, uint32_t *height)
{
    struct winsize size;
    if (terminal == NULL || width == NULL || height == NULL) return CHARADE_ERR_NULL;
    memset(&size,0,sizeof(size));
    if (ioctl(terminal->output_fd,TIOCGWINSZ,&size) != 0) return CHARADE_ERR_IO;
    *width = size.ws_col;
    *height = size.ws_row;
    return CHARADE_OK;
}

charade_backend charade_posix_backend(charade_posix_terminal *terminal)
{
    charade_backend backend;
    memset(&backend,0,sizeof(backend));
    backend.ctx = terminal;
    backend.poll = charade__posix_poll;
    backend.read = charade__posix_read;
    backend.write = charade__posix_write;
    backend.monotonic_ms = charade__posix_now;
    return backend;
}

#endif /* CHARADE_POSIX_IMPLEMENTATION_ONCE */
#endif /* CHARADE_POSIX_IMPLEMENTATION && !_WIN32 */
