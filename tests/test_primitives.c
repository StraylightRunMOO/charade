#include "charade.h"
#include "minitest.h"
#include <stdlib.h>
#include <string.h>

static int test_window_shares_parent_storage(void)
{
    charade_cell cells[20];
    charade_canvas parent, window;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_init(&parent,cells,5u,4u,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_clear(&parent,charade_style_new()));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_window(&window,&parent,(charade_rect){1u,1u,3u,2u}));
    CHARADE_CHECK(window.cells == cells + 6u);
    CHARADE_CHECK_EQ(5u,window.stride);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_text(&window,0u,0u,"xy",2u,charade_style_new(),NULL));
    CHARADE_CHECK(cells[6u].text[0] == 'x' && cells[7u].text[0] == 'y');
    CHARADE_CHECK_EQ(CHARADE_ERR_BOUNDS,charade_canvas_window(&window,&parent,(charade_rect){4u,3u,2u,2u}));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_window(&window,&parent,(charade_rect){5u,4u,0u,0u}));
    CHARADE_CHECK(window.cells == NULL);
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_canvas_window(NULL,&parent,(charade_rect){0u,0u,0u,0u}));
    return 0;
}

static int test_clone_strides_transparency_and_errors(void)
{
    charade_cell a[12], b[12];
    charade_canvas src, dst;
    size_t i;
    memset(a,0,sizeof(a));
    memset(b,0,sizeof(b));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_init(&src,a,3u,2u,6u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_init(&dst,b,3u,2u,4u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_clear_transparent(&src));
    for (i = 0u; i < 12u; ++i) CHARADE_CHECK(a[i].len == 0u && a[i].width == 0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_put(&src,1u,1u,"界",3u,charade_style_new()));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_clone(&dst,&src));
    CHARADE_CHECK(b[4u].len == 0u);
    CHARADE_CHECK_EQ(2u,b[5u].width);
    CHARADE_CHECK_EQ(1u,b[6u].continuation);
    {
        charade_canvas alias = dst;
        alias.cells = b;
        CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_canvas_clone(&dst,&alias));
    }
    dst.width = 2u;
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_canvas_clone(&dst,&src));
    return 0;
}

static int test_fill_clips_and_preserves_wide_cells(void)
{
    charade_cell cells[25];
    charade_canvas canvas;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_init(&canvas,cells,5u,5u,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_clear_transparent(&canvas));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_fill(&canvas,(charade_rect){3u,0u,8u,2u},"x",1u,charade_style_new()));
    CHARADE_CHECK(cells[3u].text[0] == 'x' && cells[4u].text[0] == 'x');
    CHARADE_CHECK(cells[8u].text[0] == 'x' && cells[9u].text[0] == 'x');
    CHARADE_CHECK_EQ(0u,cells[2u].len);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_clear_transparent(&canvas));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_fill(&canvas,(charade_rect){0u,0u,5u,1u},"界",3u,charade_style_new()));
    CHARADE_CHECK_EQ(2u,cells[0u].width);
    CHARADE_CHECK_EQ(1u,cells[1u].continuation);
    CHARADE_CHECK_EQ(2u,cells[2u].width);
    CHARADE_CHECK_EQ(1u,cells[3u].continuation);
    CHARADE_CHECK(cells[4u].text[0] == ' ' && cells[4u].width == 1u);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_canvas_fill(&canvas,(charade_rect){0u,0u,1u,1u},"ab",2u,charade_style_new()));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_fill(&canvas,(charade_rect){UINT32_MAX-1u,0u,8u,1u},"x",1u,charade_style_new()));
    return 0;
}

static int test_real_cursor_sequences_and_restore(void)
{
    charade_cell front[12], back[12];
    char output[1024];
    charade_caps caps;
    charade_screen screen;
    memset(&caps,0,sizeof(caps));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_init(&screen,front,back,4u,3u,0u,
                                               output,sizeof(output),caps,NULL,NULL));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_set_cursor(&screen,2u,1u,true,CHARADE_CURSOR_BAR));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_present(&screen));
    CHARADE_CHECK(strstr(output,"\033[6 q") != NULL);
    CHARADE_CHECK(strstr(output,"\033[2;3H") != NULL);
    CHARADE_CHECK(strstr(output,"\033[?25h") != NULL);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_begin(&screen,charade_style_new()));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_set_cursor(&screen,0u,0u,false,CHARADE_CURSOR_DEFAULT));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_present(&screen));
    CHARADE_CHECK(strstr(output,"\033[?25l") != NULL);
    CHARADE_CHECK_EQ(CHARADE_ERR_BOUNDS,charade_screen_set_cursor(&screen,4u,0u,true,CHARADE_CURSOR_BLOCK));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_screen_set_cursor(&screen,0u,0u,true,(charade_cursor_shape)99));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_shutdown(&screen));
    CHARADE_CHECK(strstr(output,"\033[0 q") != NULL);
    return 0;
}

static int test_primitive_null_and_empty_contracts(void)
{
    charade_canvas empty;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_init(&empty,NULL,0u,0u,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_clear_transparent(&empty));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_fill(&empty,(charade_rect){0u,0u,4u,4u},NULL,0u,charade_style_new()));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_canvas_clone(NULL,&empty));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_screen_set_cursor(NULL,0u,0u,false,CHARADE_CURSOR_DEFAULT));
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_window_shares_parent_storage);
    CHARADE_RUN(test_clone_strides_transparency_and_errors);
    CHARADE_RUN(test_fill_clips_and_preserves_wide_cells);
    CHARADE_RUN(test_real_cursor_sequences_and_restore);
    CHARADE_RUN(test_primitive_null_and_empty_contracts);
    (void)printf("primitives: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
