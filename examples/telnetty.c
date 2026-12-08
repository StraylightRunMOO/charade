#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define CHARADE_IMPLEMENTATION
#include "charade.h"
#define TELNETTY_IMPLEMENTATION
#define TELNETTY_OPTIONS_IMPLEMENTATION
#include "telnetty_core.h"
#include "telnetty_options.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define W 64u
#define H 16u
#define PENDING_CAP 1048576u

typedef struct telnet_app {
    telnetty_context_t *telnet;
    charade_input_parser parser;
    charade_screen screen;
    charade_status status;
    int value;
    bool dirty;
    bool quitting;
} telnet_app;

static charade_cell front[W * H];
static charade_cell back[W * H];
static char render_output[262144];
static uint8_t pending[PENDING_CAP];
static size_t pending_len;
static volatile sig_atomic_t running = 1;

static uint64_t monotonic_ms(void)
{
    struct timespec ts;
    (void)clock_gettime(CLOCK_MONOTONIC,&ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static charade_status telnet_write(void *ctx, const char *data, size_t len)
{
    telnet_app *app = (telnet_app *)ctx;
    return telnetty_send(app->telnet,(const uint8_t *)data,len) < 0 ? CHARADE_ERR_IO : CHARADE_OK;
}

static charade_status render(telnet_app *app)
{
    charade_canvas *canvas = charade_screen_canvas(&app->screen);
    charade_box_style box = charade_box_style_new();
    charade_style title = charade_style_new();
    char text[512];
    uint16_t width = 0u, height = 0u;
    int len;
    len = snprintf(text,sizeof(text),
        "CHARADE OVER TELNET\n\n"
        "value: %d\n\n"
        "+ / Up increments\n- / Down decrements\nq quits this session\n\n"
        "Telnetty owns protocol framing and option negotiation.\n"
        "charade owns Unicode cells, style, diffing, and SGR output.\n"
        "The host owns sockets, poll, timeouts, and backpressure.",
        app->value);
    if (len < 0 || (size_t)len >= sizeof(text)) return CHARADE_ERR_CAPACITY;
    title = charade_style_attributes(title,CHARADE_ATTR_BOLD,true);
    box.border_kind = CHARADE_BORDER_ROUNDED;
    box.border_text = charade_style_fg(title,charade_color_rgb(100u,220u,255u));
    box.text = charade_style_fg(charade_style_new(),charade_color_indexed(252u));
    box.width = 60u; box.height = 13u; box.padding[3] = 2u;
    app->status = charade_screen_begin(&app->screen,charade_style_new());
    if (app->status == CHARADE_OK) {
        app->status = charade_canvas_draw_block(canvas,(charade_rect){1u,1u,62u,14u},
                                              text,(size_t)len,&box);
    }
    if (app->status == CHARADE_OK && telnetty_get_window_size(app->telnet,&width,&height) == 0) {
        len = snprintf(text,sizeof(text)," NAWS %ux%u ",(unsigned)width,(unsigned)height);
        if (len > 0) app->status = charade_canvas_draw_text(canvas,3u,1u,text,(size_t)len,title,NULL);
    }
    if (app->status == CHARADE_OK) app->status = charade_screen_present(&app->screen);
    app->dirty = false;
    return app->status;
}

static void on_telnet_event(telnetty_context_t *ctx, telnetty_event_type_t event,
                            const telnetty_event_data_union_t *data, void *user_data)
{
    telnet_app *app = (telnet_app *)user_data;
    (void)ctx;
    if (event == TELNETTY_EVENT_ERROR) {
        app->status = CHARADE_ERR_IO;
    } else if (event == TELNETTY_EVENT_DATA && app->status == CHARADE_OK) {
        charade_msg messages[16];
        size_t count = 0u, i;
        app->status = charade_input_feed(&app->parser,(const char *)data->data.data,data->data.length,
                                       messages,16u,&count);
        for (i = 0u; i < count && app->status == CHARADE_OK; ++i) {
            if (messages[i].type != CHARADE_MSG_KEY) continue;
            if (messages[i].as.key.rune == (uint32_t)'q') app->quitting = true;
            if (messages[i].as.key.rune == (uint32_t)'+' ||
                messages[i].as.key.code == CHARADE_KEY_UP) ++app->value;
            if (messages[i].as.key.rune == (uint32_t)'-' ||
                messages[i].as.key.code == CHARADE_KEY_DOWN) --app->value;
            app->dirty = true;
        }
    }
}

/* Copy before telnetty_flush: the protocol output buffer is reused. */
static charade_status flush_telnet(int fd, telnetty_context_t *telnet)
{
    telnetty_buffer_t *out = telnetty_get_output_buffer(telnet);
    if (out != NULL && out->length != 0u) {
        if (out->length > PENDING_CAP - pending_len) return CHARADE_ERR_CAPACITY;
        memcpy(pending + pending_len,out->data,out->length);
        pending_len += out->length;
        if (telnetty_flush(telnet) != 0) return CHARADE_ERR_IO;
    }
    while (pending_len != 0u) {
        ssize_t n = write(fd,pending,pending_len);
        if (n > 0) {
            memmove(pending,pending + (size_t)n,pending_len - (size_t)n);
            pending_len -= (size_t)n;
        } else if (n < 0 && errno == EINTR) {
            continue;
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            break;
        } else {
            return CHARADE_ERR_IO;
        }
    }
    return CHARADE_OK;
}

static int nonblocking(int fd)
{
    int flags = fcntl(fd,F_GETFL,0);
    return flags < 0 || fcntl(fd,F_SETFL,flags | O_NONBLOCK) < 0 ? -1 : 0;
}

static int open_listener(unsigned long port)
{
    struct sockaddr_in address;
    int fd = socket(AF_INET,SOCK_STREAM,0);
    int one = 1;
    if (fd < 0) return -1;
    (void)setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));
    memset(&address,0,sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons((uint16_t)port);
    if (bind(fd,(struct sockaddr *)&address,sizeof(address)) < 0 || listen(fd,4) < 0) {
        (void)close(fd);
        return -1;
    }
    return fd;
}

static void stop_signal(int signal_number)
{
    (void)signal_number;
    running = 0;
}

int main(int argc, char **argv)
{
    unsigned long port = 4000ul;
    char *end = NULL;
    int listener, client = -1;
    telnet_app app;
    charade_caps caps;
    struct pollfd fds[2];
    uint8_t input[4096];
    if (argc > 2) {
        (void)fprintf(stderr,"usage: %s [port]\n",argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2) {
        port = strtoul(argv[1],&end,10);
        if (end == argv[1] || *end != '\0' || port == 0ul || port > 65535ul) {
            (void)fprintf(stderr,"invalid port\n");
            return EXIT_FAILURE;
        }
    }
    memset(&app,0,sizeof(app));
    app.status = CHARADE_OK;
    app.dirty = true;
    pending_len = 0u;
    (void)signal(SIGPIPE,SIG_IGN);
    (void)signal(SIGINT,stop_signal);
    (void)signal(SIGTERM,stop_signal);
    listener = open_listener(port);
    if (listener < 0) {
        (void)perror("listen");
        return EXIT_FAILURE;
    }
    (void)printf("charade telnetty session on 127.0.0.1:%lu (one client)\n",port);
    (void)fflush(stdout);
    while (running && app.status == CHARADE_OK && !app.quitting) {
        int ready;
        fds[0].fd = listener; fds[0].events = POLLIN; fds[0].revents = 0;
        fds[1].fd = client; fds[1].events = client >= 0 ? (short)(POLLIN |
            (pending_len != 0u ? POLLOUT : 0)) : 0; fds[1].revents = 0;
        ready = poll(fds,client >= 0 ? 2u : 1u,100);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0) { app.status = CHARADE_ERR_IO; break; }
        if (client < 0 && (fds[0].revents & POLLIN) != 0) {
            client = accept(listener,NULL,NULL);
            if (client < 0) { app.status = CHARADE_ERR_IO; break; }
            if (nonblocking(client) != 0) { app.status = CHARADE_ERR_IO; break; }
            app.telnet = telnetty_create(on_telnet_event,&app);
            if (app.telnet == NULL) { app.status = CHARADE_ERR_CAPACITY; break; }
            telnetty_tick(app.telnet,monotonic_ms());
            (void)telnetty_set_negotiation_timeout(app.telnet,5000u);
            (void)telnetty_enable_echo(app.telnet);
            (void)telnetty_enable_sga(app.telnet);
            (void)telnetty_enable_naws(app.telnet);
            (void)telnetty_enable_ttype(app.telnet,0u);
            charade_input_init(&app.parser);
            memset(&caps,0,sizeof(caps));
            caps.color = CHARADE_PROFILE_TRUECOLOR;
            caps.utf8 = true;
            app.status = charade_screen_init(&app.screen,front,back,W,H,0u,
                render_output,sizeof(render_output),caps,telnet_write,&app);
            if (app.status == CHARADE_OK) app.status = render(&app);
            if (app.status == CHARADE_OK) app.status = flush_telnet(client,app.telnet);
        }
        if (client >= 0 && app.status == CHARADE_OK) {
            if ((fds[1].revents & (POLLERR | POLLHUP)) != 0) app.quitting = true;
            if ((fds[1].revents & POLLIN) != 0) {
                ssize_t n = read(client,input,sizeof(input));
                if (n == 0) app.quitting = true;
                else if (n > 0) {
                    if (telnetty_process(app.telnet,input,(size_t)n) < 0) app.status = CHARADE_ERR_IO;
                    if (app.status == CHARADE_OK && app.dirty) app.status = render(&app);
                } else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
                    app.status = CHARADE_ERR_IO;
                }
            }
            if (app.telnet != NULL) telnetty_tick(app.telnet,monotonic_ms());
            if (app.status == CHARADE_OK) app.status = flush_telnet(client,app.telnet);
        }
    }
    if (app.telnet != NULL) {
        (void)charade_screen_shutdown(&app.screen);
        (void)flush_telnet(client,app.telnet);
        telnetty_destroy(app.telnet);
    }
    if (client >= 0) (void)close(client);
    (void)close(listener);
    if (app.status != CHARADE_OK) (void)fprintf(stderr,"charade_telnetty: %s\n",charade_status_string(app.status));
    return app.status == CHARADE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
