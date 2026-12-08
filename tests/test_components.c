#include "charade_components.h"
#include "minitest.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CHARADE__STRLEN(s) (sizeof(s)-1u)

static charade_msg key(charade_key_code code, uint32_t rune, uint8_t mods)
{
    charade_msg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_KEY;
    msg.as.key.code = (uint8_t)code;
    msg.as.key.rune = rune;
    msg.as.key.mods = mods;
    return msg;
}

static charade_msg paste(const char *bytes, size_t len, int truncated)
{
    charade_msg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_PASTE;
    if (len > CHARADE_PASTE_CAP) len = CHARADE_PASTE_CAP;
    if (len != 0u) memcpy(msg.as.paste.bytes,bytes,len);
    msg.as.paste.len = len;
    msg.as.paste.truncated = truncated != 0;
    return msg;
}

static charade_msg tick(uint64_t id, uint64_t time_ms)
{
    charade_msg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_TICK;
    msg.as.tick.id = id;
    msg.as.tick.time_ms = time_ms;
    return msg;
}

static charade_msg mouse_press(int32_t x, int32_t y)
{
    charade_msg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_MOUSE;
    msg.as.mouse.kind = CHARADE_MOUSE_PRESS;
    msg.as.mouse.x = x;
    msg.as.mouse.y = y;
    return msg;
}

static charade_canvas canvas_for(charade_cell *cells, uint32_t width, uint32_t height)
{
    charade_canvas canvas;
    (void)charade_canvas_init(&canvas,cells,width,height,0u);
    (void)charade_canvas_clear(&canvas,charade_style_new());
    return canvas;
}

static int test_key_bindings_cursor_and_spinner(void)
{
    charade_key_binding binding;
    charade_msg msg = key(CHARADE_KEY_UP,0u,0u);
    charade_cursor cursor;
    charade_spinner spinner;
    charade_cell cells[4];
    charade_canvas canvas = canvas_for(cells,4u,1u);
    memset(&binding,0,sizeof(binding));
    binding.enabled = true;
    binding.codes[0] = CHARADE_KEY_UP;
    binding.code_count = 1u;
    binding.runes[0] = 'x';
    binding.rune_count = 1u;
    CHARADE_CHECK(charade_key_binding_matches(&binding,&msg));
    msg = key(CHARADE_KEY_RUNE,'x',0u);
    CHARADE_CHECK(charade_key_binding_matches(&binding,&msg));
    msg.as.key.mods = CHARADE_MOD_CTRL;
    CHARADE_CHECK(!charade_key_binding_matches(&binding,&msg));
    binding.enabled = false;
    CHARADE_CHECK(!charade_key_binding_matches(&binding,&msg));
    CHARADE_CHECK(charade_key_is(&msg,CHARADE_KEY_RUNE,'x',CHARADE_MOD_CTRL));
    CHARADE_CHECK(!charade_key_is(&msg,CHARADE_KEY_DOWN,0u,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_cursor_init(&cursor));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_cursor_step(&cursor,530u));
    CHARADE_CHECK(!cursor.visible);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_cursor_step(&cursor,1060u));
    CHARADE_CHECK(!cursor.visible);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_cursor_focus(&cursor,false));
    CHARADE_CHECK(!cursor.focused && cursor.visible);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_cursor_view(&cursor,&canvas,0u,0u,"x",1u));
    CHARADE_CHECK(cells[0].text[0] == ' ');
    cursor.focused = true;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_cursor_view(&cursor,&canvas,0u,0u,"x",1u));
    CHARADE_CHECK(cells[0].text[0] == 'x');
    CHARADE_CHECK_EQ(CHARADE_OK,charade_spinner_default(&spinner));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_spinner_step(&spinner,160u));
    CHARADE_CHECK_EQ(2u,spinner.index);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_spinner_view(&spinner,&canvas,1u,0u));
    CHARADE_CHECK_EQ(3u,cells[1].len);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_spinner_init(&spinner,NULL,0u,80u));
    return 0;
}

static int test_progress_and_paginator(void)
{
    charade_progress progress;
    charade_paginator paginator;
    charade_cell cells[40];
    charade_canvas canvas = canvas_for(cells,40u,1u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_progress_init(&progress,10u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_progress_set(&progress,0.5));
    progress.gradient = true;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_progress_view(&progress,&canvas,0u,0u));
    CHARADE_CHECK_EQ(3u,cells[0].len);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_progress_set(&progress,INFINITY));
    CHARADE_CHECK_EQ(1.0,progress.percent);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_progress_set(&progress,-4.0));
    CHARADE_CHECK_EQ(0.0,progress.percent);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_progress_set(&progress,NAN));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_paginator_init(&paginator,21u,10u));
    CHARADE_CHECK_EQ(3u,charade_paginator_pages(&paginator));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_paginator_set_page(&paginator,99u));
    CHARADE_CHECK_EQ(2u,paginator.page);
    {
        charade_msg msg = key(CHARADE_KEY_RIGHT,0u,0u);
        CHARADE_CHECK_EQ(CHARADE_OK,charade_paginator_update(&paginator,&msg));
        CHARADE_CHECK_EQ(2u,paginator.page);
        msg = key(CHARADE_KEY_LEFT,0u,0u);
        CHARADE_CHECK_EQ(CHARADE_OK,charade_paginator_update(&paginator,&msg));
        CHARADE_CHECK_EQ(1u,paginator.page);
    }
    CHARADE_CHECK_EQ(CHARADE_OK,charade_paginator_view(&paginator,&canvas,0u,0u));
    paginator.style = CHARADE_PAGINATOR_NUMERIC;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_paginator_view(&paginator,&canvas,0u,0u));
    CHARADE_CHECK(cells[0].text[0] == '2' && cells[1].text[0] == '/' && cells[2].text[0] == '3');
    CHARADE_CHECK_EQ(CHARADE_OK,charade_paginator_init(&paginator,0u,1u));
    CHARADE_CHECK_EQ(1u,charade_paginator_pages(&paginator));
    return 0;
}

static int test_timer_and_stopwatch(void)
{
    charade_timer_component timer;
    charade_stopwatch watch;
    charade_cell cells[32];
    charade_canvas canvas = canvas_for(cells,32u,1u);
    charade_msg msg;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_init(&timer,7u,1000u,100u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_start(&timer));
    msg = tick(8u,900u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_update(&timer,&msg));
    CHARADE_CHECK_EQ(1000u,timer.remaining_ms);
    msg = tick(7u,100u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_update(&timer,&msg));
    CHARADE_CHECK_EQ(1000u,timer.remaining_ms);
    msg = tick(7u,250u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_update(&timer,&msg));
    CHARADE_CHECK_EQ(850u,timer.remaining_ms);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_step(&timer,850u));
    CHARADE_CHECK(timer.timed_out && !timer.running && timer.remaining_ms == 0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_view(&timer,&canvas,0u,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_reset(&timer,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_timer_component_start(&timer));
    CHARADE_CHECK(!timer.running);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_stopwatch_init(&watch,9u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_stopwatch_start(&watch));
    msg = tick(9u,10u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_stopwatch_update(&watch,&msg));
    msg = tick(9u,35u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_stopwatch_update(&watch,&msg));
    CHARADE_CHECK_EQ(25u,watch.elapsed_ms);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_stopwatch_step(&watch,5u));
    CHARADE_CHECK_EQ(30u,watch.elapsed_ms);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_stopwatch_stop(&watch));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_stopwatch_step(&watch,100u));
    CHARADE_CHECK_EQ(30u,watch.elapsed_ms);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_stopwatch_view(&watch,&canvas,0u,0u));
    watch.elapsed_ms = UINT64_MAX;
    watch.running = true;
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_stopwatch_step(&watch,1u));
    return 0;
}

static int test_tabs_and_help(void)
{
    static const charade_str names[] = {{"One",3u},{"二",3u},{"Three",5u}};
    charade_tabs tabs;
    charade_help help;
    charade_key_binding bindings[2];
    charade_cell cells[240];
    charade_canvas canvas = canvas_for(cells,80u,3u);
    charade_msg msg;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_tabs_init(&tabs,names,3u));
    msg = key(CHARADE_KEY_LEFT,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_tabs_update(&tabs,&msg));
    CHARADE_CHECK_EQ(2u,tabs.active);
    msg = key(CHARADE_KEY_TAB,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_tabs_update(&tabs,&msg));
    CHARADE_CHECK_EQ(0u,tabs.active);
    msg = key(CHARADE_KEY_END,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_tabs_update(&tabs,&msg));
    CHARADE_CHECK_EQ(2u,tabs.active);
    msg = mouse_press(0,0);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_tabs_update(&tabs,&msg));
    CHARADE_CHECK_EQ(0u,tabs.active);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_tabs_view(&tabs,&canvas,0u,0u));
    memset(bindings,0,sizeof(bindings));
    bindings[0].enabled = true;
    bindings[0].help_key = (charade_str){"?",1u};
    bindings[0].help_description = (charade_str){"help",4u};
    bindings[1].enabled = true;
    bindings[1].help_key = (charade_str){"q",1u};
    bindings[1].help_description = (charade_str){"quit",4u};
    CHARADE_CHECK_EQ(CHARADE_OK,charade_help_init(&help,bindings,2u));
    help.width = 12u;
    help.show_all = true;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_help_view(&help,&canvas,0u,1u));
    CHARADE_CHECK(cells[80u].text[0] == '?');
    CHARADE_CHECK(cells[82u].text[0] == 'h');
    CHARADE_CHECK_EQ(3u,cells[87u].len);
    CHARADE_CHECK(memcmp(cells[87u].text,"\xe2\x80\xa2",3u) == 0);
    return 0;
}

static int test_textinput_unicode_editing_and_transactional_errors(void)
{
    char buffer[64];
    charade_textinput input;
    charade_msg msg;
    static const char text[] = "A€😀";
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_init(&input,buffer,sizeof(buffer)));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_set(&input,text,CHARADE__STRLEN(text)));
    CHARADE_CHECK_EQ(CHARADE__STRLEN(text),input.cursor_byte);
    msg = key(CHARADE_KEY_LEFT,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(4u,input.cursor_byte);
    msg = key(CHARADE_KEY_BACKSPACE,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(5u,input.len);
    CHARADE_CHECK(buffer[0] == 'A' && buffer[1] == (char)0xf0);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_set(&input,"one two",7u));
    msg = key(CHARADE_KEY_LEFT,0u,CHARADE_MOD_ALT);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(4u,input.cursor_byte);
    msg = key(CHARADE_KEY_RUNE,'w',CHARADE_MOD_CTRL);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(3u,input.len);
    CHARADE_CHECK(memcmp(buffer,"two",3u) == 0 && input.cursor_byte == 0u);
    msg = key(CHARADE_KEY_RUNE,'k',CHARADE_MOD_CTRL);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(0u,input.len);
    msg = paste("e\xcc\x81",3u,0);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(3u,input.len);
    msg = key(CHARADE_KEY_BACKSPACE,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(0u,input.len);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_set(&input,"safe",4u));
    msg = key(CHARADE_KEY_RUNE,0xd800u,0u);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_UTF8,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(4u,input.len);
    CHARADE_CHECK(memcmp(buffer,"safe",4u) == 0);
    /* Impose a smaller explicit character limit before testing rollback. */
    input.char_limit = 4u;
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_textinput_set(&input,"12345",5u));
    CHARADE_CHECK_EQ(4u,input.len);
    msg = paste("x",1u,0);
    input.cursor_byte = input.len;
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_textinput_update(&input,&msg));
    msg = paste("x",1u,1);
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(4u,input.len);
    input.char_limit = 0u;
    {
        char tiny[2];
        charade_textinput small;
        charade_textinput_init(&small,tiny,sizeof(tiny));
        charade_textinput_set(&small,"ok",2u);
        CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_textinput_set(&small,"long",4u));
        CHARADE_CHECK_EQ(2u,small.len);
        CHARADE_CHECK(memcmp(tiny,"ok",2u) == 0);
    }
    return 0;
}

static int test_textinput_echo_scrolling_placeholder_and_zero_capacity(void)
{
    char buffer[32];
    charade_textinput input;
    charade_cell cells[16];
    charade_canvas canvas = canvas_for(cells,16u,1u);
    uint32_t x,y;
    static const char secret[] = "界😀";
    charade_textinput_init(&input,buffer,sizeof(buffer));
    input.echo = '*';
    input.width = 8u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_set(&input,secret,CHARADE__STRLEN(secret)));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_view(&input,&canvas,0u,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_cursor_position(&input,&x,&y));
    CHARADE_CHECK_EQ(4u,x);
    CHARADE_CHECK_EQ(0u,y);
    CHARADE_CHECK(cells[2].text[0] == '*' && cells[3].text[0] == '*');
    input.echo = '\0';
    input.prompt = (charade_str){NULL,0u};
    input.width = 4u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_set(&input,"abcdef",6u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_view(&input,&canvas,0u,0u));
    CHARADE_CHECK_EQ(2u,input.view_byte);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_cursor_position(&input,&x,&y));
    CHARADE_CHECK_EQ(4u,x);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_clear(&input));
    input.placeholder = (charade_str){"type",4u};
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_view(&input,&canvas,0u,0u));
    CHARADE_CHECK(cells[1].text[0] == 'y');
    {
        charade_textinput empty;
        charade_msg msg = paste(NULL,0u,0);
        CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_init(&empty,NULL,0u));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_set(&empty,NULL,0u));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&empty,&msg));
    }
    return 0;
}

static int test_textarea_vertical_editing_and_scrolling(void)
{
    char buffer[128];
    charade_textarea area;
    charade_msg msg;
    charade_cell cells[32];
    charade_canvas canvas = canvas_for(cells,8u,4u);
    uint32_t x,y;
    static const char text[] = "ab\n界c\nlast";
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_init(&area,buffer,sizeof(buffer)));
    area.width = 4u;
    area.height = 2u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_set(&area,text,CHARADE__STRLEN(text)));
    CHARADE_CHECK_EQ(1u,area.line_offset);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_cursor_position(&area,&x,&y));
    CHARADE_CHECK_EQ(3u,x);
    CHARADE_CHECK_EQ(1u,y);
    CHARADE_CHECK_EQ(1u,area.column_offset);
    msg = key(CHARADE_KEY_UP,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_update(&area,&msg));
    CHARADE_CHECK_EQ(7u,area.cursor_byte);
    CHARADE_CHECK(area.have_preferred_column && area.preferred_column == 4u);
    msg = key(CHARADE_KEY_DOWN,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_update(&area,&msg));
    CHARADE_CHECK_EQ(area.len,area.cursor_byte);
    msg = key(CHARADE_KEY_HOME,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_update(&area,&msg));
    CHARADE_CHECK_EQ(8u,area.cursor_byte);
    msg = key(CHARADE_KEY_BACKSPACE,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_update(&area,&msg));
    CHARADE_CHECK_EQ(7u,area.cursor_byte);
    CHARADE_CHECK(memcmp(buffer,"ab\n界clast",11u) == 0);
    msg = key(CHARADE_KEY_ENTER,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_update(&area,&msg));
    CHARADE_CHECK(buffer[area.cursor_byte-1u] == '\n');
    msg = key(CHARADE_KEY_PGUP,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_update(&area,&msg));
    msg = key(CHARADE_KEY_PGDN,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_update(&area,&msg));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_view(&area,&canvas,0u,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_set(&area,"keep",4u));
    msg = key(CHARADE_KEY_RUNE,0xd800u,0u);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_UTF8,charade_textarea_update(&area,&msg));
    CHARADE_CHECK_EQ(4u,area.len);
    msg = paste("x",1u,1);
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_textarea_update(&area,&msg));
    CHARADE_CHECK_EQ(4u,area.len);
    return 0;
}

static int test_list_filter_navigation_view_and_corruption(void)
{
    static const charade_list_item items[] = {
        {{"Alpha",5u},{"first",5u},10u,true},
        {{"Beta",4u},{"second",6u},20u,true},
        {{"Gamma",5u},{"third",5u},30u,true}
    };
    size_t visible[3];
    charade_list list;
    const charade_list_item *selected;
    charade_msg msg;
    charade_cell cells[160];
    charade_canvas canvas = canvas_for(cells,20u,8u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_list_init(&list,items,3u,visible,3u));
    list.height = 2u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_list_set_filter(&list,"ALP",3u));
    CHARADE_CHECK_EQ(1u,list.visible_count);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_list_selected(&list,&selected));
    CHARADE_CHECK_EQ(10u,selected->id);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_list_set_filter(&list,"zzz",3u));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_list_selected(&list,&selected));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_list_set_filter(&list,NULL,0u));
    msg = key(CHARADE_KEY_END,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_list_update(&list,&msg));
    CHARADE_CHECK_EQ(2u,list.selected);
    CHARADE_CHECK_EQ(1u,list.offset);
    msg = key(CHARADE_KEY_UP,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_list_update(&list,&msg));
    CHARADE_CHECK_EQ(1u,list.selected);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_list_view(&list,&canvas,0u,0u));
    visible[list.offset] = 99u;
    CHARADE_CHECK_EQ(CHARADE_ERR_STATE,charade_list_view(&list,&canvas,0u,0u));
    visible[1] = 1u;
    list.selected = 2u;
    list.visible_count = 1u;
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_list_selected(&list,&selected));
    list.visible_count = 4u;
    CHARADE_CHECK_EQ(CHARADE_ERR_STATE,charade_list_update(&list,&msg));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_list_init(&list,items,3u,visible,2u));
    return 0;
}

static int test_table_navigation_and_view(void)
{
    static const charade_table_column columns[] = {{{"Name",4u},6u},{{"Value",5u},5u}};
    static const charade_str row0[] = {{"a",1u},{"1",1u}};
    static const charade_str row1[] = {{"b",1u},{"2",1u}};
    static const charade_str row2[] = {{"界",3u},{"3",1u}};
    static const charade_table_row rows[] = {{row0,2u,0u},{row1,2u,1u},{row2,2u,2u}};
    charade_table table;
    charade_msg msg = key(CHARADE_KEY_END,0u,0u);
    charade_cell cells[160];
    charade_canvas canvas = canvas_for(cells,20u,8u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_table_init(&table,columns,2u,rows,3u));
    table.height = 2u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_table_update(&table,&msg));
    CHARADE_CHECK_EQ(2u,table.selected);
    CHARADE_CHECK_EQ(2u,table.offset);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_table_view(&table,&canvas,0u,0u));
    CHARADE_CHECK(cells[0].text[0] == 'N');
    CHARADE_CHECK_EQ(3u,cells[20u].len);
    msg = key(CHARADE_KEY_HOME,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_table_update(&table,&msg));
    CHARADE_CHECK_EQ(0u,table.selected);
    CHARADE_CHECK_EQ(0u,table.offset);
    return 0;
}

static int test_viewport_scroll_wheel_and_wide_clipping(void)
{
    static const char content[] = "abc\n012345\nz";
    charade_viewport viewport;
    charade_msg msg;
    charade_cell cells[32];
    charade_canvas canvas = canvas_for(cells,8u,4u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_init(&viewport,4u,2u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_set_content(&viewport,content,CHARADE__STRLEN(content)));
    CHARADE_CHECK(fabs(charade_viewport_percent(&viewport)) < 1e-12);
    msg = key(CHARADE_KEY_END,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_update(&viewport,&msg));
    CHARADE_CHECK_EQ(1u,viewport.y_offset);
    CHARADE_CHECK(fabs(charade_viewport_percent(&viewport)-1.0) < 1e-12);
    msg = key(CHARADE_KEY_RIGHT,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_update(&viewport,&msg));
    CHARADE_CHECK_EQ(1u,viewport.x_offset);
    msg = key(CHARADE_KEY_HOME,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_update(&viewport,&msg));
    CHARADE_CHECK_EQ(0u,viewport.y_offset);
    msg = mouse_press(0,0);
    msg.as.mouse.kind = CHARADE_MOUSE_WHEEL;
    msg.as.mouse.button = 1u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_update(&viewport,&msg));
    CHARADE_CHECK_EQ(1u,viewport.y_offset);
    msg.as.mouse.button = 0u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_update(&viewport,&msg));
    CHARADE_CHECK_EQ(0u,viewport.y_offset);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_scroll(&viewport,100,100));
    CHARADE_CHECK_EQ(2u,viewport.x_offset);
    CHARADE_CHECK_EQ(1u,viewport.y_offset);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_view(&viewport,&canvas,0u,0u));
    CHARADE_CHECK(cells[0].text[0] == '2');
    CHARADE_CHECK_EQ(CHARADE_OK,charade_viewport_goto(&viewport,false));
    CHARADE_CHECK_EQ(0u,viewport.y_offset);
    return 0;
}

static int test_filepicker_hidden_navigation_activation_and_narrow_view(void)
{
    static const charade_file_entry entries[] = {
        {{".secret",7u},1u,false,true},
        {{"src",3u},2u,true,false},
        {{"main.c",6u},3u,false,false}
    };
    static const charade_file_entry hidden[] = {{{".x",2u},1u,false,true}};
    charade_filepicker picker;
    const charade_file_entry *selected;
    charade_msg msg;
    charade_cell cells[4];
    charade_canvas canvas = canvas_for(cells,1u,4u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_init(&picker,entries,3u));
    CHARADE_CHECK_EQ(1u,picker.selected);
    msg = key(CHARADE_KEY_UP,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_update(&picker,&msg));
    CHARADE_CHECK_EQ(1u,picker.selected);
    msg = key(CHARADE_KEY_DOWN,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_update(&picker,&msg));
    CHARADE_CHECK_EQ(2u,picker.selected);
    msg = key(CHARADE_KEY_ENTER,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_update(&picker,&msg));
    CHARADE_CHECK(picker.activation_requested);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_selected(&picker,&selected));
    CHARADE_CHECK_EQ(3u,selected->id);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_view(&picker,&canvas,0u,0u));
    picker.show_hidden = true;
    msg = key(CHARADE_KEY_HOME,0u,0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_update(&picker,&msg));
    CHARADE_CHECK_EQ(0u,picker.selected);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_init(&picker,hidden,1u));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_filepicker_selected(&picker,&selected));
    msg = key(CHARADE_KEY_ENTER,0u,0u);
    picker.activation_requested = false;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_filepicker_update(&picker,&msg));
    CHARADE_CHECK(!picker.activation_requested);
    return 0;
}

static int test_component_null_and_invalid_contracts(void)
{
    charade_cursor cursor;
    charade_progress progress;
    charade_viewport viewport;
    char buffer[4];
    charade_textinput input;
    charade_textarea area;
    charade_msg msg = key(CHARADE_KEY_RUNE,'x',0u);
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_cursor_step(NULL,1u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_cursor_init(&cursor));
    cursor.interval_ms = 0u;
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_cursor_step(&cursor,1u));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_progress_init(&progress,0u));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_viewport_init(&viewport,0u,1u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_init(&input,buffer,sizeof(buffer)));
    msg.type = CHARADE_MSG_FOCUS;
    msg.as.focus.focused = false;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    msg = key(CHARADE_KEY_RUNE,'x',0u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textinput_update(&input,&msg));
    CHARADE_CHECK_EQ(0u,input.len);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_textarea_init(&area,buffer,sizeof(buffer)));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_textarea_update(&area,NULL));
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_key_bindings_cursor_and_spinner);
    CHARADE_RUN(test_progress_and_paginator);
    CHARADE_RUN(test_timer_and_stopwatch);
    CHARADE_RUN(test_tabs_and_help);
    CHARADE_RUN(test_textinput_unicode_editing_and_transactional_errors);
    CHARADE_RUN(test_textinput_echo_scrolling_placeholder_and_zero_capacity);
    CHARADE_RUN(test_textarea_vertical_editing_and_scrolling);
    CHARADE_RUN(test_list_filter_navigation_view_and_corruption);
    CHARADE_RUN(test_table_navigation_and_view);
    CHARADE_RUN(test_viewport_scroll_wheel_and_wide_clipping);
    CHARADE_RUN(test_filepicker_hidden_navigation_activation_and_narrow_view);
    CHARADE_RUN(test_component_null_and_invalid_contracts);
    (void)printf("components: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
