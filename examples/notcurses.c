#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_notcurses.h"

#include <string.h>

int main(void)
{
    charade_cell cells[40u * 6u];
    charade_canvas canvas;
    charade_notcurses renderer;
    charade_style style = charade_style_new();
    charade_status status = charade_notcurses_init(&renderer,true);
    if (status != CHARADE_OK) return 1;
    (void)charade_canvas_init(&canvas,cells,40u,6u,0u);
    (void)charade_canvas_clear(&canvas,charade_style_new());
    style = charade_style_fg(style,charade_color_rgb(255u,128u,64u));
    style = charade_style_attributes(style,CHARADE_ATTR_BOLD,true);
    {
        static const char text[] = "Notcurses + charade · 界面 · 👩‍💻";
        status = charade_canvas_draw_text(&canvas,2u,2u,text,sizeof(text)-1u,style,NULL);
    }
    if (status == CHARADE_OK) status = charade_notcurses_present(&renderer,&canvas);
    if (status == CHARADE_OK) status = charade_notcurses_shutdown(&renderer);
    return status == CHARADE_OK ? 0 : 1;
}
