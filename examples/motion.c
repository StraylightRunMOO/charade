#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_anim.h"
#include "charade_compose.h"
#include "charade_components.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define W 72u
#define H 18u
#define FRAMES 72u
#define CHECK(call) do { status = (call); if (status != CHARADE_OK) goto done; } while (0)

static charade_cell front[W * H];
static charade_cell back[W * H];
static charade_cell base_cells[W * H];
static charade_cell card_cells[24 * 6];
static char output[4194304];

static charade_status write_stdout(void *ctx, const char *data, size_t len)
{
    FILE *file = (FILE *)ctx;
    return fwrite(data,1u,len,file) == len ? CHARADE_OK : CHARADE_ERR_IO;
}

static void pause_frame(void)
{
    struct timespec delay;
    delay.tv_sec = 0;
    delay.tv_nsec = 33333333L;
    while (nanosleep(&delay,&delay) != 0) { /* Retry only when interrupted. */ }
}

int main(int argc, char **argv)
{
    bool capture = argc == 2 && strcmp(argv[1],"--capture") == 0;
    charade_canvas base, card;
    charade_layer layers[2];
    uint32_t order[2];
    charade_compositor compositor;
    charade_spring spring;
    charade_progress progress;
    charade_box_style panel = charade_box_style_new();
    charade_style style;
    charade_caps caps;
    charade_screen screen;
    charade_status status = CHARADE_OK;
    unsigned frame;
    double x = 2.0;
    static const char guide[] =
        "ANALYTIC SPRING / STABLE COMPOSITION\n\n"
        "Closed-form motion stays frame-rate independent.\n"
        "Transparent cells reveal the lower canvas.\n"
        "Every buffer and animation slot is caller-owned.\n\n"
        "Target reverses halfway through this capture.";
    if (argc > 2 || (argc == 2 && !capture)) {
        (void)fprintf(stderr,"usage: %s [--capture]\n",argv[0]);
        return EXIT_FAILURE;
    }
    CHECK(charade_canvas_init(&base,base_cells,W,H,0u));
    CHECK(charade_canvas_init(&card,card_cells,24u,6u,0u));
    CHECK(charade_canvas_clear(&base,charade_style_new()));
    style = charade_style_attributes(charade_style_new(),CHARADE_ATTR_BOLD,true);
    style = charade_style_fg(style,charade_color_rgb(95u,225u,255u));
    {
        static const char title[] = "CHARADE / MOTION STUDY";
        CHECK(charade_canvas_draw_text(&base,2u,0u,title,sizeof(title)-1u,style,NULL));
    }
    panel.border_kind = CHARADE_BORDER_ROUNDED;
    panel.border_text = charade_style_fg(charade_style_new(),charade_color_indexed(39u));
    panel.text = charade_style_fg(charade_style_new(),charade_color_indexed(252u));
    panel.width = 66u; panel.height = 12u; panel.padding[3] = 2u;
    CHECK(charade_canvas_draw_block(&base,(charade_rect){2u,2u,68u,14u},guide,sizeof(guide)-1u,&panel));
    CHECK(charade_spring_init(&spring,2.0,1.55,0.68));
    CHECK(charade_spring_set_target(&spring,46.0));
    CHECK(charade_progress_init(&progress,20u));
    progress.show_percent = false;
    layers[0] = (charade_layer){&base,0,0,0,1u,true};
    layers[1] = (charade_layer){&card,2,5,10,2u,true};
    CHECK(charade_compositor_init(&compositor,layers,2u,order,2u));
    memset(&caps,0,sizeof(caps));
    caps.color = CHARADE_PROFILE_TRUECOLOR;
    caps.utf8 = true;
    CHECK(charade_screen_init(&screen,front,back,W,H,0u,output,sizeof(output),caps,write_stdout,stdout));
    for (frame = 0u; frame < FRAMES; ++frame) {
        if (frame == FRAMES / 2u) CHECK(charade_spring_set_target(&spring,2.0));
        x = charade_spring_step(&spring,1000.0 / 30.0);
        layers[1].x = (int32_t)x;
        CHECK(charade_canvas_clear_transparent(&card));
        panel.width = 24u; panel.height = 6u;
        panel.border_text = charade_style_fg(charade_style_new(),charade_color_rgb(255u,190u,80u));
        {
            static const char card_text[] =
                "SPRING\n\nposition follows target;\nvelocity is preserved.";
            CHECK(charade_canvas_draw_block(&card,(charade_rect){0u,0u,24u,6u},
                card_text,sizeof(card_text)-1u,&panel));
        }
        CHECK(charade_progress_set(&progress,(x - 2.0) / 44.0));
        CHECK(charade_progress_view(&progress,&card,1u,4u));
        CHECK(charade_screen_begin(&screen,charade_style_new()));
        CHECK(charade_compositor_compose(&compositor,charade_screen_canvas(&screen)));
        CHECK(charade_screen_present(&screen));
        if (capture) {
            static const char marker[] = "\033]777;charade-frame\a";
            if (fwrite(marker,1u,sizeof(marker)-1u,stdout) != sizeof(marker)-1u) {
                status = CHARADE_ERR_IO; goto done;
            }
        } else {
            pause_frame();
        }
    }
    CHECK(charade_screen_shutdown(&screen));

done:
    if (status != CHARADE_OK) {
        (void)fprintf(stderr,"charade_motion: %s\n",charade_status_string(status));
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
