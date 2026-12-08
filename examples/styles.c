#define CHARADE_IMPLEMENTATION
#include "charade.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEMO_W 60u
#define DEMO_H 10u

static charade_status stdout_write(void *ctx, const char *data, size_t len)
{
    FILE *file = (FILE *)ctx;
    if (fwrite(data,1u,len,file) != len) return CHARADE_ERR_IO;
    return fflush(file) == 0 ? CHARADE_OK : CHARADE_ERR_IO;
}

int main(void)
{
    static charade_cell front[DEMO_W * DEMO_H];
    static charade_cell back[DEMO_W * DEMO_H];
    static char output[262144];
    charade_screen screen;
    charade_caps caps;
    charade_box_style box = charade_box_style_new();
    charade_style heading = charade_style_new();
    charade_status status;
    memset(&caps,0,sizeof(caps));
    caps.color = charade_color_profile_detect(getenv("TERM"),getenv("COLORTERM"));
    caps.utf8 = true;
    status = charade_screen_init(&screen,front,back,DEMO_W,DEMO_H,0u,
                               output,sizeof(output),caps,stdout_write,stdout);
    if (status == CHARADE_OK) status = charade_screen_begin(&screen,charade_style_new());
    heading = charade_style_fg(heading,charade_color_rgb(80u,220u,255u));
    heading = charade_style_attributes(heading,CHARADE_ATTR_BOLD | CHARADE_ATTR_UNDERLINE,true);
    if (status == CHARADE_OK) {
        static const char title[] = "charade: UTF-8 · truecolor · xterm-256 · ANSI";
        status = charade_canvas_draw_text(charade_screen_canvas(&screen),2u,1u,
                                        title,sizeof(title)-1u,heading,NULL);
    }
    box.border_kind = CHARADE_BORDER_ROUNDED;
    box.border_text = charade_style_fg(charade_style_new(),charade_color_indexed(207u));
    box.text = charade_style_fg(charade_style_new(),charade_color_rgb(255u,215u,135u));
    box.width = 50u;
    box.height = 3u;
    box.padding[3] = 1u;
    box.align = CHARADE_ALIGN_CENTER;
    box.valign = CHARADE_ALIGN_CENTER;
    box.wrap = CHARADE_WRAP_WORD;
    if (status == CHARADE_OK) {
        static const char body[] = "Combining: é  CJK: 界面  Emoji: 👩‍💻  Flag: 🇺🇳\nCaller-owned cells; zero allocation in draw and present.";
        status = charade_canvas_draw_block(charade_screen_canvas(&screen),
                                         (charade_rect){2u,3u,56u,6u},body,sizeof(body)-1u,&box);
    }
    if (status == CHARADE_OK) status = charade_screen_present(&screen);
    if (status == CHARADE_OK) status = charade_screen_shutdown(&screen);
    if (status != CHARADE_OK) {
        (void)fprintf(stderr,"charade_styles: %s\n",charade_status_string(status));
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
