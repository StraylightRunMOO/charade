#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_components.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 100u
#define H 36u
#define S(literal) {literal, sizeof(literal) - 1u}
#define CHECK(call) do { status = (call); if (status != CHARADE_OK) goto done; } while (0)

static charade_cell front[W * H];
static charade_cell back[W * H];
static char output[1048576];

static charade_status write_stdout(void *ctx, const char *data, size_t len)
{
    FILE *file = (FILE *)ctx;
    return fwrite(data,1u,len,file) == len ? CHARADE_OK : CHARADE_ERR_IO;
}

int main(void)
{
    static const charade_str spinner_frames[] = {S("⠋"),S("⠙"),S("⠹"),S("⠸")};
    static const charade_str tab_names[] = {S("Overview"),S("Editor"),S("Files")};
    static const charade_list_item list_items[] = {
        {S("charade.h"),S("runtime, renderer, Unicode"),1u,true},
        {S("charade_anim.h"),S("tweens and analytic springs"),2u,true},
        {S("charade_flex.h"),S("fixed-storage flex layout"),3u,true},
        {S("charade_mouse.h"),S("transactional gesture tracking"),4u,true}
    };
    static const charade_table_column columns[] = {
        {S("subsystem"),18u},{S("storage"),12u},{S("state"),10u}
    };
    static const charade_str row0[] = {S("canvas"),S("caller"),S("ready")};
    static const charade_str row1[] = {S("layout"),S("caller"),S("ready")};
    static const charade_str row2[] = {S("input"),S("inline"),S("ready")};
    static const charade_table_row rows[] = {
        {row0,3u,0u},{row1,3u,1u},{row2,3u,2u}
    };
    static const charade_file_entry files[] = {
        {S("include"),1u,true,false},{S(".git"),2u,true,true},
        {S("README.md"),3u,false,false},{S("CMakeLists.txt"),4u,false,false}
    };
    static const char document[] =
        "A viewport borrows its document.\n"
        "No rope copy is made while drawing.\n"
        "Unicode: 界面 · é · 👩‍💻\n"
        "Wheel, keyboard, and explicit scrolling\n"
        "operate on grapheme boundaries.\n"
        "The final line remains bounded.";
    static charade_key_binding bindings[3];
    static size_t visible[4];
    static char input_buffer[128];
    static char area_buffer[256];
    charade_spinner spinner;
    charade_timer_component timer;
    charade_stopwatch watch;
    charade_tabs tabs;
    charade_progress progress;
    charade_textinput input;
    charade_textarea area;
    charade_list list;
    charade_table table;
    charade_viewport viewport;
    charade_filepicker picker;
    charade_paginator paginator;
    charade_help help;
    charade_caps caps;
    charade_screen screen;
    charade_style heading = charade_style_new();
    charade_status status = CHARADE_OK;
    static const char initial_area[] = "Grapheme-aware editing.\nSecond logical line: λ and 界.";

    memset(&caps,0,sizeof(caps));
    caps.color = charade_color_profile_detect(getenv("TERM"),getenv("COLORTERM"));
    caps.utf8 = true;
    heading = charade_style_attributes(heading,CHARADE_ATTR_BOLD,true);
    heading = charade_style_fg(heading,charade_color_rgb(100u,220u,255u));

    CHECK(charade_spinner_init(&spinner,spinner_frames,4u,80u));
    CHECK(charade_timer_component_init(&timer,1u,12500u,100u));
    CHECK(charade_stopwatch_init(&watch,2u));
    CHECK(charade_tabs_init(&tabs,tab_names,3u));
    CHECK(charade_progress_init(&progress,42u));
    CHECK(charade_textinput_init(&input,input_buffer,sizeof(input_buffer)));
    CHECK(charade_textarea_init(&area,area_buffer,sizeof(area_buffer)));
    CHECK(charade_list_init(&list,list_items,4u,visible,4u));
    CHECK(charade_table_init(&table,columns,3u,rows,3u));
    CHECK(charade_viewport_init(&viewport,44u,6u));
    CHECK(charade_filepicker_init(&picker,files,4u));
    CHECK(charade_paginator_init(&paginator,17u,4u));
    CHECK(charade_help_init(&help,bindings,3u));

    (void)charade_timer_component_start(&timer);
    (void)charade_stopwatch_start(&watch);
    CHECK(charade_timer_component_step(&timer,1250u));
    CHECK(charade_stopwatch_step(&watch,3420u));
    CHECK(charade_spinner_step(&spinner,80u));
    CHECK(charade_progress_set(&progress,0.68));
    progress.gradient = true;
    progress.gradient_from = charade_color_rgb(80u,120u,255u);
    progress.gradient_to = charade_color_rgb(80u,255u,170u);
    input.width = 39u;
    input.prompt = (charade_str)S("search › ");
    CHECK(charade_textinput_set(&input,"charade 界面",strlen("charade 界面")));
    CHECK(charade_cursor_focus(&input.cursor,false));
    area.width = 39u;
    area.height = 4u;
    CHECK(charade_textarea_set(&area,initial_area,sizeof(initial_area)-1u));
    CHECK(charade_cursor_focus(&area.cursor,false));
    list.width = 45u;
    list.height = 8u;
    CHECK(charade_list_set_filter(&list,"charade",5u));
    CHECK(charade_viewport_set_content(&viewport,document,sizeof(document)-1u));
    picker.height = 5u;
    CHECK(charade_paginator_set_page(&paginator,2u));

    memset(bindings,0,sizeof(bindings));
    bindings[0].runes[0] = (uint32_t)'q'; bindings[0].rune_count = 1u;
    bindings[0].enabled = true; bindings[0].help_key = (charade_str)S("q"); bindings[0].help_description = (charade_str)S("quit");
    bindings[1].codes[0] = CHARADE_KEY_ENTER; bindings[1].code_count = 1u;
    bindings[1].enabled = true; bindings[1].help_key = (charade_str)S("enter"); bindings[1].help_description = (charade_str)S("activate");
    bindings[2].codes[0] = CHARADE_KEY_TAB; bindings[2].code_count = 1u;
    bindings[2].enabled = true; bindings[2].help_key = (charade_str)S("tab"); bindings[2].help_description = (charade_str)S("focus");
    help.width = 96u;
    help.show_all = true;

    CHECK(charade_screen_init(&screen,front,back,W,H,0u,output,sizeof(output),caps,write_stdout,stdout));
    CHECK(charade_screen_begin(&screen,charade_style_new()));
    CHECK(charade_canvas_draw_text(charade_screen_canvas(&screen),2u,0u,
        "CHARADE STOCK COMPONENTS",22u,heading,NULL));
    CHECK(charade_spinner_view(&spinner,charade_screen_canvas(&screen),2u,2u));
    CHECK(charade_timer_component_view(&timer,charade_screen_canvas(&screen),12u,2u));
    CHECK(charade_stopwatch_view(&watch,charade_screen_canvas(&screen),30u,2u));
    CHECK(charade_tabs_view(&tabs,charade_screen_canvas(&screen),2u,4u));
    CHECK(charade_progress_view(&progress,charade_screen_canvas(&screen),2u,6u));
    CHECK(charade_textinput_view(&input,charade_screen_canvas(&screen),2u,8u));
    CHECK(charade_textarea_view(&area,charade_screen_canvas(&screen),2u,10u));
    CHECK(charade_list_view(&list,charade_screen_canvas(&screen),50u,8u));
    CHECK(charade_table_view(&table,charade_screen_canvas(&screen),2u,16u));
    CHECK(charade_viewport_view(&viewport,charade_screen_canvas(&screen),50u,17u));
    CHECK(charade_filepicker_view(&picker,charade_screen_canvas(&screen),2u,24u));
    CHECK(charade_paginator_view(&paginator,charade_screen_canvas(&screen),50u,25u));
    CHECK(charade_help_view(&help,charade_screen_canvas(&screen),2u,32u));
    CHECK(charade_screen_present(&screen));
    CHECK(charade_screen_shutdown(&screen));

done:
    if (status != CHARADE_OK) {
        (void)fprintf(stderr,"charade_components: %s\n",charade_status_string(status));
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
