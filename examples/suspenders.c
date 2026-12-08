#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#define MEMENTO_IMPLEMENTATION
#include "memento.h"
#define SUSPENDERS_IMPLEMENTATION
#include "suspenders.h"

#define CHARADE_IMPLEMENTATION
#include "charade.h"

#include <stdio.h>
#include <string.h>

#define W 56u
#define H 10u
#define FRAMES 8u

typedef struct fiber_app {
    suspenders_chan_t *channel;
    memento_arena_t *arena;
    charade_screen screen;
    charade_status status;
    unsigned received;
} fiber_app;

static char output[262144];

static charade_status write_stdout(void *ctx, const char *data, size_t len)
{
    FILE *file = (FILE *)ctx;
    return fwrite(data,1u,len,file) == len ? CHARADE_OK : CHARADE_ERR_IO;
}

static void producer(void *argument)
{
    fiber_app *app = (fiber_app *)argument;
    unsigned i;
    for (i = 0u; i < FRAMES; ++i) {
        if (suspenders_chan_send(app->channel,&i) != SUSPENDERS_OK) return;
        suspenders_yield();
    }
}

static void ui_fiber(void *argument)
{
    fiber_app *app = (fiber_app *)argument;
    charade_canvas *canvas = charade_screen_canvas(&app->screen);
    unsigned i;
    app->status = CHARADE_OK;
    for (i = 0u; i < FRAMES; ++i) {
        unsigned value = 0u;
        char line[192];
        int len;
        if (suspenders_chan_recv(app->channel,&value) != SUSPENDERS_OK) {
            app->status = CHARADE_ERR_IO;
            return;
        }
        app->status = charade_screen_begin(&app->screen,charade_style_new());
        len = snprintf(line,sizeof(line),
            "suspenders fiber frame %u/%u\n\n"
            "Channel handoff: %u\n"
            "Memento arena owns both cell grids.\n"
            "No allocation occurs in clear/draw/present.",
            i + 1u,FRAMES,value);
        if (len < 0 || (size_t)len >= sizeof(line)) {
            app->status = CHARADE_ERR_CAPACITY;
            return;
        }
        if (app->status == CHARADE_OK) {
            app->status = charade_canvas_draw_text(canvas,2u,1u,line,(size_t)len,
                charade_style_fg(charade_style_new(),charade_color_rgb(100u,220u,255u)),NULL);
        }
        if (app->status == CHARADE_OK) app->status = charade_screen_present(&app->screen);
        if (app->status != CHARADE_OK) return;
        ++app->received;
        suspenders_yield();
    }
}

int main(void)
{
    fiber_app app;
    charade_cell *front = NULL, *back = NULL;
    charade_caps caps;
    int runtime_status;
    memset(&app,0,sizeof(app));
    app.status = CHARADE_OK;
    if (!memento_init()) {
        (void)fprintf(stderr,"memento_init failed\n");
        return 1;
    }
    runtime_status = suspenders_init(0u,256u);
    if (runtime_status != SUSPENDERS_OK) {
        (void)fprintf(stderr,"suspenders_init: %d\n",runtime_status);
        memento_shutdown();
        return 1;
    }
    app.arena = memento_arena_create(2u * W * H * sizeof(charade_cell) + 256u,
                                    memento_thread_heap_get());
    if (app.arena != NULL) {
        front = (charade_cell *)memento_arena_alloc(app.arena,W * H * sizeof(charade_cell),64u);
        back = (charade_cell *)memento_arena_alloc(app.arena,W * H * sizeof(charade_cell),64u);
    }
    memset(&caps,0,sizeof(caps));
    caps.color = CHARADE_PROFILE_ANSI16;
    caps.utf8 = true;
    if (front == NULL || back == NULL) app.status = CHARADE_ERR_CAPACITY;
    if (app.status == CHARADE_OK) {
        app.status = charade_screen_init(&app.screen,front,back,W,H,0u,output,sizeof(output),
                                       caps,write_stdout,stdout);
    }
    if (app.status == CHARADE_OK) {
        app.channel = suspenders_chan_create(sizeof(unsigned),1u);
        if (app.channel == NULL) app.status = CHARADE_ERR_CAPACITY;
    }
    if (app.status == CHARADE_OK) {
        if (suspenders_go(producer,&app) == NULL || suspenders_go(ui_fiber,&app) == NULL) {
            app.status = CHARADE_ERR_CAPACITY;
        } else {
            suspenders_run();
        }
    }
    if (app.received != 0u) {
        charade_status shutdown_status = charade_screen_shutdown(&app.screen);
        if (app.status == CHARADE_OK) app.status = shutdown_status;
    }
    if (app.channel != NULL) suspenders_chan_destroy(app.channel);
    if (app.arena != NULL) memento_arena_destroy(app.arena);
    suspenders_shutdown();
    if (app.status != CHARADE_OK || app.received != FRAMES) {
        (void)fprintf(stderr,"charade_suspenders: %s; frames=%u\n",
                      charade_status_string(app.status),app.received);
        return 1;
    }
    return 0;
}
