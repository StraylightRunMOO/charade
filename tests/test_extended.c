#include "charade.h"
#include "minitest.h"
#include <stdlib.h>

static int test_output_long_format_and_errors(void)
{
    char data[256];
    char tiny[4];
    charade_out out;
    charade_out_init(&out,data,sizeof(data));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_out_format(NULL,"x"));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_out_format(&out,NULL));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_out_format(&out,"%0200d",1));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_out_finish(&out));
    CHARADE_CHECK_EQ(200u,out.len);
    charade_out_init(&out,tiny,sizeof(tiny));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_out_write(&out,"abcd",4u));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_out_write(&out,"z",1u));
    CHARADE_CHECK_EQ(5u,out.len);
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_out_finish(NULL));
    return 0;
}

static int test_unicode_edge_clusters(void)
{
    static const char bad[] = {(char)0xc0,'x'};
    static const char text[] = "☺️👍🏽";
    static const char dangling[] = "a‍";
    charade_cluster c;
    CHARADE_CHECK_EQ(1u,charade_text_width(bad,1u));
    CHARADE_CHECK_EQ(2u,charade_text_width("☺️",4u));
    CHARADE_CHECK_EQ(4u,charade_text_width(text,sizeof(text)-1u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_grapheme_next(dangling,sizeof(dangling)-1u,0u,&c));
    CHARADE_CHECK_EQ(1u,c.width);
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_grapheme_next(NULL,0u,0u,&c));
    CHARADE_CHECK_EQ(0u,charade_text_measure(NULL,4u).width);
    CHARADE_CHECK_EQ(1u,charade_text_measure("",0u).height);
    return 0;
}

static int test_color_and_style_edges(void)
{
    charade_color c;
    charade_style s = charade_style_new();
    charade_out out;
    char data[256];
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_color_parse("#12",3u,&c));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_color_parse("#gggggg",7u,&c));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_color_parse("ansi2x",6u,&c));
    CHARADE_CHECK_EQ(CHARADE_PROFILE_TRUECOLOR,charade_color_profile_detect(NULL,"24bit"));
    CHARADE_CHECK_EQ(CHARADE_PROFILE_ANSI16,charade_color_profile_detect(NULL,NULL));
    c = charade_color_ansi(31u);
    CHARADE_CHECK_EQ(15u,c.index);
    s = charade_style_fg(s,c);
    s = charade_style_bg(s,charade_color_ansi(15u));
    s = charade_style_underline_color(s,charade_color_rgb(10u,20u,30u));
    s = charade_style_attributes(s,CHARADE_ATTR_UNDERLINE,true);
    s = charade_style_attributes(s,CHARADE_ATTR_UNDERLINE,false);
    CHARADE_CHECK_EQ(0u,s.attrs & CHARADE_ATTR_UNDERLINE);
    charade_out_init(&out,data,sizeof(data));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_sgr(&out,s,CHARADE_PROFILE_ANSI16));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_out_finish(&out));
    CHARADE_CHECK(strstr(data,"\033[107m") != NULL);
    charade_out_init(&out,data,sizeof(data));
    s.bg.kind = 99u;
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_sgr(&out,s,CHARADE_PROFILE_TRUECOLOR));
    return 0;
}

static int test_every_border_and_vertical_join(void)
{
    charade_cell cells[20u*20u];
    charade_canvas canvas;
    charade_box_style box = charade_box_style_new();
    charade_border_kind kind;
    charade_canvas_init(&canvas,cells,20u,20u,0u);
    for (kind = CHARADE_BORDER_PLAIN; kind <= CHARADE_BORDER_ASCII; kind = (charade_border_kind)(kind+1)) {
        charade_border border = charade_border_get(kind);
        CHARADE_CHECK(border.top.data != NULL);
        box = charade_box_style_new();
        box.border_kind = kind;
        box.width = 2u;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_block(&canvas,(charade_rect){0u,0u,20u,5u},
                                                        "x",1u,&box));
    }
    {
        charade_cell acells[2],bcells[4];
        charade_canvas a,b;
        charade_canvas sources[2];
        charade_canvas_init(&a,acells,2u,1u,0u);
        charade_canvas_init(&b,bcells,2u,2u,0u);
        charade_canvas_clear(&a,charade_style_new()); charade_canvas_clear(&b,charade_style_new());
        sources[0]=a; sources[1]=b;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_join_vertical(&canvas,sources,2u,CHARADE_ALIGN_CENTER));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_join_horizontal(&canvas,sources,2u,CHARADE_ALIGN_END));
        CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_join_vertical(NULL,sources,2u,CHARADE_ALIGN_START));
    }
    return 0;
}

static int test_layout_clipping_and_char_wrap(void)
{
    charade_cell cells[12u*6u];
    charade_canvas canvas;
    charade_box_style box = charade_box_style_new();
    charade_canvas_init(&canvas,cells,12u,6u,0u);
    charade_canvas_clear(&canvas,charade_style_new());
    box.width=3u; box.height=2u; box.wrap=CHARADE_WRAP_CHAR;
    box.max_width=3u; box.max_height=2u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_block(&canvas,(charade_rect){0u,0u,12u,6u},
                                                    "abcdefgh",8u,&box));
    CHARADE_CHECK(cells[0].text[0]=='a' && cells[2].text[0]=='c');
    CHARADE_CHECK(cells[12].text[0]=='d');
    box.margin[0]=8u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_block(&canvas,(charade_rect){0u,0u,12u,6u},
                                                    "x",1u,&box));
    box=charade_box_style_new(); box.wrap=CHARADE_WRAP_WORD;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_canvas_draw_block(&canvas,(charade_rect){0u,0u,1u,1u},
                                                    "x",1u,&box));
    return 0;
}

static int test_renderer_modes_and_writer_success(void)
{
    charade_cell front[1],back[1];
    char output[256];
    charade_caps caps;
    charade_screen screen;
    memset(&caps,0,sizeof(caps));
    caps.color=CHARADE_PROFILE_MONO; caps.mouse=true; caps.bracketed_paste=true;
    caps.alternate_screen=true;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_init(&screen,front,back,1u,1u,0u,
                                               output,sizeof(output),caps,NULL,NULL));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_present(&screen));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_invalidate(&screen));
    CHARADE_CHECK(!screen.front_valid);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_screen_shutdown(&screen));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_screen_init(&screen,front,front,1u,1u,0u,
                                                                 output,sizeof(output),caps,NULL,NULL));
    return 0;
}

static int test_more_input_sequences(void)
{
    charade_input_parser p;
    charade_msg messages[24];
    size_t n;
    static const char keys[] = "\033OB\033OC\033OD\033OH\033OF\033OQ\033OR\033OS"
                               "\033[1~\033[2~\033[5~\033[6~\033[15~\033[17~\033[18~";
    charade_input_init(&p);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_input_feed(&p,keys,sizeof(keys)-1u,messages,24u,&n));
    CHARADE_CHECK_EQ(15u,n);
    CHARADE_CHECK_EQ(CHARADE_KEY_DOWN,messages[0].as.key.code);
    static const char mouse[] = "\033[<2;4;5M\033[<36;4;5m";
    CHARADE_CHECK_EQ(CHARADE_KEY_F7,messages[14].as.key.code);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_input_feed(&p,mouse,sizeof(mouse)-1u,messages,24u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_PRESS,messages[0].as.mouse.kind);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_MOTION,messages[1].as.mouse.kind);
    CHARADE_CHECK(messages[1].as.mouse.mods & CHARADE_MOD_SHIFT);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_input_feed(&p,"\003",1u,messages,24u,&n));
    CHARADE_CHECK_EQ(CHARADE_MSG_INTERRUPT,messages[0].type);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_input_feed(&p,"\300x",2u,messages,24u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK_EQ(0xfffdu,messages[0].as.key.rune);
    return 0;
}

static int test_input_false_paste_terminator_and_null(void)
{
    charade_input_parser p;
    charade_msg messages[2];
    size_t n;
    charade_input_init(&p);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_input_feed(&p,"\033[200~a\033[20x",12u,messages,2u,&n));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_input_feed(&p,"\033[201~",6u,messages,2u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(CHARADE_MSG_PASTE,messages[0].type);
    CHARADE_CHECK(messages[0].as.paste.len >= 6u);
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_input_feed(NULL,"x",1u,messages,2u,&n));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_input_flush(NULL,&messages[0]));
    return 0;
}

int main(void)
{
    unsigned failures=0u;
    CHARADE_RUN(test_output_long_format_and_errors);
    CHARADE_RUN(test_unicode_edge_clusters);
    CHARADE_RUN(test_color_and_style_edges);
    CHARADE_RUN(test_every_border_and_vertical_join);
    CHARADE_RUN(test_layout_clipping_and_char_wrap);
    CHARADE_RUN(test_renderer_modes_and_writer_success);
    CHARADE_RUN(test_more_input_sequences);
    CHARADE_RUN(test_input_false_paste_terminator_and_null);
    (void)printf("extended: %u failure(s)\n",failures);
    return failures==0u?EXIT_SUCCESS:EXIT_FAILURE;
}
