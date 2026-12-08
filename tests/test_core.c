#include "charade.h"
#include "minitest.h"
#include <stdlib.h>

static int test_utf8_ascii_and_multibyte(void)
{
    static const char utf[] = "A¢€😀";
    static const uint32_t expected[] = {0x41u,0xa2u,0x20acu,0x1f600u};
    size_t offset = 0u;
    size_t i;
    for (i = 0u; i < 4u; ++i) {
        uint32_t cp = 0u;
        size_t used = 0u;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_utf8_decode(utf+offset,sizeof(utf)-1u-offset,&cp,&used));
        CHARADE_CHECK_EQ(expected[i],cp);
        CHARADE_CHECK(used >= 1u && used <= 4u);
        offset += used;
    }
    CHARADE_CHECK_EQ(sizeof(utf)-1u,offset);
    return 0;
}

static int test_utf8_rejects_bad_sequences(void)
{
    static const char overlong[] = {(char)0xc0,(char)0xaf};
    static const char surrogate[] = {(char)0xed,(char)0xa0,(char)0x80};
    static const char high[] = {(char)0xf4,(char)0x90,(char)0x80,(char)0x80};
    static const char continuation[] = {(char)0x80};
    uint32_t cp;
    size_t used;
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_UTF8,charade_utf8_decode(overlong,2u,&cp,&used));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_UTF8,charade_utf8_decode(surrogate,3u,&cp,&used));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_UTF8,charade_utf8_decode(high,4u,&cp,&used));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_UTF8,charade_utf8_decode(continuation,1u,&cp,&used));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_utf8_decode("€",2u,&cp,&used));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_utf8_decode("",0u,&cp,&used));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_utf8_decode(NULL,0u,&cp,&used));
    return 0;
}

static int test_width_and_graphemes(void)
{
    static const char composed[] = "e\xcc\x81";       /* e + combining acute */
    static const char family[] = "👩‍💻";             /* woman + ZWJ + laptop */
    static const char flag[] = "🇺🇳";
    charade_cluster c;
    CHARADE_CHECK_EQ(-1,charade_codepoint_width('\n'));
    CHARADE_CHECK_EQ(0,charade_codepoint_width(0x301u));
    CHARADE_CHECK_EQ(1,charade_codepoint_width('A'));
    CHARADE_CHECK_EQ(2,charade_codepoint_width(0x754cu));
    CHARADE_CHECK_EQ(2,charade_text_width("界",3u));
    CHARADE_CHECK_EQ(1,charade_text_width(composed,sizeof(composed)-1u));
    CHARADE_CHECK_EQ(2,charade_text_width(family,sizeof(family)-1u));
    CHARADE_CHECK_EQ(2,charade_text_width(flag,sizeof(flag)-1u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_grapheme_next(composed,sizeof(composed)-1u,0u,&c));
    CHARADE_CHECK_EQ(sizeof(composed)-1u,c.len);
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_grapheme_next("x",1u,1u,&c));
    {
        charade_extent e = charade_text_measure("ab\n界c\n",8u);
        CHARADE_CHECK_EQ(3u,e.width);
        CHARADE_CHECK_EQ(3u,e.height);
    }
    return 0;
}

static int test_output_capacity_and_format(void)
{
    char bytes[8];
    charade_out out;
    charade_out_init(&out,bytes,sizeof(bytes));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_out_write(&out,"abc",3u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_out_format(&out,"%u",42u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_out_finish(&out));
    CHARADE_CHECK_EQ(5u,out.len);
    CHARADE_CHECK(memcmp(bytes,"abc42",5u) == 0);
    charade_out_init(&out,bytes,3u);
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_out_write(&out,"abcd",4u));
    CHARADE_CHECK_EQ(4u,out.len);
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_out_finish(&out));
    CHARADE_CHECK_EQ('\0',bytes[2]);
    return 0;
}

static int test_color_parse_and_palette(void)
{
    charade_color c;
    uint8_t r,g,b;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_color_parse("#0f8",4u,&c));
    CHARADE_CHECK(c.kind == CHARADE_COLOR_RGB && c.r == 0u && c.g == 255u && c.b == 136u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_color_parse("#123456",7u,&c));
    CHARADE_CHECK(c.r == 0x12u && c.g == 0x34u && c.b == 0x56u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_color_parse("ansi202",7u,&c));
    CHARADE_CHECK(c.kind == CHARADE_COLOR_INDEXED && c.index == 202u);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_color_parse("red",3u,&c));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_color_parse("ansi999",7u,&c));
    charade_xterm256_rgb(16u,&r,&g,&b);
    CHARADE_CHECK(r == 0u && g == 0u && b == 0u);
    charade_xterm256_rgb(231u,&r,&g,&b);
    CHARADE_CHECK(r == 255u && g == 255u && b == 255u);
    charade_xterm256_rgb(244u,&r,&g,&b);
    CHARADE_CHECK(r == 128u && g == 128u && b == 128u);
    CHARADE_CHECK_EQ(16u,charade_xterm256_from_rgb(0u,0u,0u));
    CHARADE_CHECK_EQ(231u,charade_xterm256_from_rgb(255u,255u,255u));
    CHARADE_CHECK_EQ(244u,charade_xterm256_from_rgb(128u,128u,128u));
    CHARADE_CHECK_EQ(9u,charade_ansi16_from_rgb(255u,0u,0u));
    return 0;
}

static int test_color_profiles_and_sgr(void)
{
    char bytes[512];
    charade_out out;
    charade_style style = charade_style_new();
    CHARADE_CHECK_EQ(CHARADE_PROFILE_TRUECOLOR,charade_color_profile_detect("xterm-256color","truecolor"));
    CHARADE_CHECK_EQ(CHARADE_PROFILE_XTERM256,charade_color_profile_detect("xterm-256color",NULL));
    CHARADE_CHECK_EQ(CHARADE_PROFILE_MONO,charade_color_profile_detect("dumb",NULL));
    style = charade_style_fg(style,charade_color_rgb(1u,2u,3u));
    style = charade_style_bg(style,charade_color_indexed(42u));
    style = charade_style_attributes(style,CHARADE_ATTR_BOLD | CHARADE_ATTR_UNDERLINE,true);
    charade_out_init(&out,bytes,sizeof(bytes));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_sgr(&out,style,CHARADE_PROFILE_TRUECOLOR));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_out_finish(&out));
    CHARADE_CHECK(strstr(bytes,"\033[1m") != NULL);
    CHARADE_CHECK(strstr(bytes,"\033[38;2;1;2;3m") != NULL);
    CHARADE_CHECK(strstr(bytes,"\033[48;5;42m") != NULL);
    charade_out_init(&out,bytes,sizeof(bytes));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_sgr(&out,style,CHARADE_PROFILE_XTERM256));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_out_finish(&out));
    CHARADE_CHECK(strstr(bytes,"38;5;") != NULL);
    charade_out_init(&out,bytes,sizeof(bytes));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_sgr(&out,style,CHARADE_PROFILE_ANSI16));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_out_finish(&out));
    CHARADE_CHECK(strstr(bytes,";2;") == NULL);
    charade_out_init(&out,bytes,sizeof(bytes));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_sgr_transition(&out,style,style,CHARADE_PROFILE_TRUECOLOR));
    CHARADE_CHECK_EQ(0u,out.len);
    return 0;
}

static int test_canvas_wide_and_repair(void)
{
    charade_cell cells[8];
    charade_canvas canvas;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_init(&canvas,cells,8u,1u,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_clear(&canvas,charade_style_new()));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_text(&canvas,0u,0u,"A界B",6u,charade_style_new(),NULL));
    CHARADE_CHECK(cells[0].text[0] == 'A');
    CHARADE_CHECK_EQ(2u,cells[1].width);
    CHARADE_CHECK_EQ(1u,cells[2].continuation);
    CHARADE_CHECK(cells[3].text[0] == 'B');
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_put(&canvas,2u,0u,"x",1u,charade_style_new()));
    CHARADE_CHECK(cells[1].text[0] == ' ' && cells[1].width == 1u);
    CHARADE_CHECK(cells[2].text[0] == 'x');
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_put(&canvas,1u,0u,"y",1u,charade_style_new()));
    CHARADE_CHECK(cells[2].text[0] == 'x' && cells[2].continuation == 0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_put(&canvas,7u,0u,"界",3u,charade_style_new()));
    CHARADE_CHECK(cells[7].text[0] == ' ');
    CHARADE_CHECK_EQ(64u,_Alignof(charade_canvas));
    return 0;
}

static int test_canvas_blit_and_join(void)
{
    charade_cell a_cells[4], b_cells[4], d_cells[16];
    charade_canvas a,b,d;
    charade_canvas sources[2];
    charade_canvas_init(&a,a_cells,2u,2u,0u);
    charade_canvas_init(&b,b_cells,2u,2u,0u);
    charade_canvas_init(&d,d_cells,8u,2u,0u);
    charade_canvas_clear(&a,charade_style_new());
    charade_canvas_clear(&b,charade_style_new());
    charade_canvas_clear(&d,charade_style_new());
    charade_canvas_draw_text(&a,0u,0u,"AA",2u,charade_style_new(),NULL);
    charade_canvas_draw_text(&b,0u,0u,"BB",2u,charade_style_new(),NULL);
    sources[0] = a; sources[1] = b;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_join_horizontal(&d,sources,2u,CHARADE_ALIGN_START));
    CHARADE_CHECK(d_cells[0].text[0] == 'A' && d_cells[2].text[0] == 'B');
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_blit(&d,&a,7u,1u));
    return 0;
}

static int test_block_border_wrap_alignment(void)
{
    charade_cell cells[40*8];
    charade_canvas canvas;
    charade_box_style box = charade_box_style_new();
    charade_canvas_init(&canvas,cells,40u,8u,0u);
    charade_canvas_clear(&canvas,charade_style_new());
    box.width = 5u;
    box.wrap = CHARADE_WRAP_WORD;
    box.border_kind = CHARADE_BORDER_ASCII;
    box.padding[3] = 1u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_block(&canvas,(charade_rect){0u,0u,40u,8u},
                                                    "hello world",11u,&box));
    CHARADE_CHECK(cells[0].text[0] == '+');
    CHARADE_CHECK(cells[7].text[0] == '+');
    CHARADE_CHECK(cells[40].text[0] == '|');
    CHARADE_CHECK(cells[40+2].text[0] == 'h');
    box = charade_box_style_new();
    box.width = 7u;
    box.align = CHARADE_ALIGN_CENTER;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_block(&canvas,(charade_rect){0u,4u,20u,2u},
                                                    "x",1u,&box));
    CHARADE_CHECK(cells[4u*40u+3u].text[0] == 'x');
    return 0;
}

static int test_screen_diff_and_overflow(void)
{
    charade_cell front[4],back[4];
    char output[512];
    charade_caps caps;
    charade_screen screen;
    memset(&caps,0,sizeof(caps));
    caps.color = CHARADE_PROFILE_TRUECOLOR;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_init(&screen,front,back,4u,1u,0u,
                                               output,sizeof(output),caps,NULL,NULL));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_begin(&screen,charade_style_new()));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_text(charade_screen_canvas(&screen),0u,0u,
                                                    "test",4u,charade_style_new(),NULL));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_present(&screen));
    CHARADE_CHECK_EQ(1u,screen.frame);
    CHARADE_CHECK_EQ(4u,screen.changed_cells);
    CHARADE_CHECK(strstr(output,"test") != NULL);
    {
        uint64_t previous = screen.emitted_bytes;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_begin(&screen,charade_style_new()));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_text(charade_screen_canvas(&screen),0u,0u,
                                                        "test",4u,charade_style_new(),NULL));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_present(&screen));
        CHARADE_CHECK_EQ(0u,screen.changed_cells);
        CHARADE_CHECK(screen.emitted_bytes >= previous);
    }
    {
        charade_cell tiny_front[1],tiny_back[1];
        char tiny[4];
        charade_screen small;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_init(&small,tiny_front,tiny_back,1u,1u,0u,
                                                   tiny,sizeof(tiny),caps,NULL,NULL));
        CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_screen_present(&small));
        CHARADE_CHECK_EQ(0u,small.frame);
    }
    CHARADE_CHECK_EQ(64u,_Alignof(charade_screen));
    return 0;
}

static int test_null_and_invalid_arguments(void)
{
    charade_canvas canvas;
    charade_out out;
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_canvas_init(NULL,NULL,0u,0u,0u));
    {
        charade_cell cells[4];
        CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_canvas_init(&canvas,cells,2u,2u,1u));
    }
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_canvas_clear(NULL,charade_style_new()));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_screen_present(NULL));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_out_byte(NULL,'x'));
    charade_out_init(&out,NULL,0u);
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_out_write(&out,"x",1u));
    CHARADE_CHECK(charade_status_string(CHARADE_ERR_CAPACITY) != NULL);
    CHARADE_CHECK(charade_status_string((charade_status)999) != NULL);
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_utf8_ascii_and_multibyte);
    CHARADE_RUN(test_utf8_rejects_bad_sequences);
    CHARADE_RUN(test_width_and_graphemes);
    CHARADE_RUN(test_output_capacity_and_format);
    CHARADE_RUN(test_color_parse_and_palette);
    CHARADE_RUN(test_color_profiles_and_sgr);
    CHARADE_RUN(test_canvas_wide_and_repair);
    CHARADE_RUN(test_canvas_blit_and_join);
    CHARADE_RUN(test_block_border_wrap_alignment);
    CHARADE_RUN(test_screen_diff_and_overflow);
    CHARADE_RUN(test_null_and_invalid_arguments);
    (void)printf("core: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
