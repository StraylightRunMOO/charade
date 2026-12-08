/* Reuse the original component semantic assertions against native compact cells.
 * The inline grid is a test fixture/oracle, never used during paint. */
#include "charade_components.h"
#define TEST_CELL_CAP 4096u
static charade_cell8 compact_fixture[TEST_CELL_CAP];
static charade_style fixture_styles[2048];
static charade_glyph_entry fixture_glyphs[128];
static uint32_t fixture_ss[4096],fixture_gs[256];
static charade_status fixture_begin(charade_canvas *cv,charade_compact *pool,charade_compact_canvas *compact,charade_paint *paint)
{
    if(!cv)return CHARADE_ERR_NULL;
    if((uint64_t)cv->width*cv->height>TEST_CELL_CAP)return CHARADE_ERR_CAPACITY;
    charade_status st=charade_compact_init(pool,fixture_styles,2048,fixture_ss,4096,fixture_glyphs,128,fixture_gs,256);
    if(st!=CHARADE_OK)return st;
    st=charade_compact_canvas_init(compact,pool,compact_fixture,TEST_CELL_CAP,cv->width,cv->height,0);if(st!=CHARADE_OK)return st;
    for(uint32_t y=0;y<cv->height;++y)for(uint32_t x=0;x<cv->width;++x){
        st=charade_compact_encode(pool,&cv->cells[(size_t)y*cv->stride+x],&compact_fixture[(size_t)y*cv->width+x]);if(st!=CHARADE_OK)return st;
    }
    return charade_paint_init(paint,compact);
}
static charade_status fixture_charade_cursor_view(const charade_cursor *cursor, charade_canvas *canvas,
                               uint32_t x, uint32_t y,
                               const char *grapheme, size_t len)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_cursor_paint(cursor, &paint, x, y, grapheme, len);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_spinner_view(const charade_spinner *spinner,
                                charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_spinner_paint(spinner, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_progress_view(const charade_progress *progress,
                                 charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_progress_paint(progress, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_paginator_view(const charade_paginator *paginator,
                                  charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_paginator_paint(paginator, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_timer_component_view(const charade_timer_component *timer,
                                        charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_timer_component_paint(timer, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_stopwatch_view(const charade_stopwatch *watch,
                                  charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_stopwatch_paint(watch, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_tabs_view(const charade_tabs *tabs, charade_canvas *canvas,
                             uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_tabs_paint(tabs, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_help_view(const charade_help *help, charade_canvas *canvas,
                             uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_help_paint(help, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_textinput_view(charade_textinput *input, charade_canvas *canvas,
                                  uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_textinput_paint(input, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_textarea_view(charade_textarea *area, charade_canvas *canvas,
                                 uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_textarea_paint(area, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_list_view(charade_list *list, charade_canvas *canvas,
                             uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_list_paint(list, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_table_view(charade_table *table, charade_canvas *canvas,
                              uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_table_paint(table, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_viewport_view(const charade_viewport *viewport,
                                 charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_viewport_paint(viewport, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}
static charade_status fixture_charade_filepicker_view(const charade_filepicker *picker,
                                   charade_canvas *canvas, uint32_t x, uint32_t y)
{
    charade_compact pool;charade_compact_canvas compact;charade_paint paint;
    charade_status st=fixture_begin(canvas,&pool,&compact,&paint);if(st!=CHARADE_OK)return st;
    st=charade_filepicker_paint(picker, &paint, x, y);if(st!=CHARADE_OK)return st;
    return charade_compact_canvas_expand(&compact,canvas);
}

#define charade_cursor_view fixture_charade_cursor_view
#define charade_spinner_view fixture_charade_spinner_view
#define charade_progress_view fixture_charade_progress_view
#define charade_paginator_view fixture_charade_paginator_view
#define charade_timer_component_view fixture_charade_timer_component_view
#define charade_stopwatch_view fixture_charade_stopwatch_view
#define charade_tabs_view fixture_charade_tabs_view
#define charade_help_view fixture_charade_help_view
#define charade_textinput_view fixture_charade_textinput_view
#define charade_textarea_view fixture_charade_textarea_view
#define charade_list_view fixture_charade_list_view
#define charade_table_view fixture_charade_table_view
#define charade_viewport_view fixture_charade_viewport_view
#define charade_filepicker_view fixture_charade_filepicker_view
#include "test_components.c"
