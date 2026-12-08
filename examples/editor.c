#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_components.h"
#define CHARADE_POSIX_IMPLEMENTATION
#include "charade_posix.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define W 72u
#define H 16u

static charade_cell front[W * H];
static charade_cell back[W * H];
static charade_msg events[32];
static charade_cmd commands[16];
static charade_timer timers[8];
static char output[262144];
static char input_bytes[256];
static char editor_storage[512];

typedef struct editor_app {
    charade_program program;
    charade_textinput input;
    charade_textarea area;
    uint32_t tick_ms;
    int focus_area;
} editor_app;

static charade_status editor_init(void *model, charade_cmd_queue *queue, void *ctx)
{
    (void)model;
    (void)ctx;
    return charade_cmd_push(queue,charade_cmd_every(1u,100u));
}

static charade_status editor_update(void *model, const charade_msg *msg,
                                  charade_cmd_queue *queue, void *ctx)
{
    editor_app *app = (editor_app *)ctx;
    charade_status status = CHARADE_OK;
    (void)model;
    if (msg->type == CHARADE_MSG_TICK) {
        app->tick_ms += 100u;
        status = charade_cursor_step(app->focus_area ? &app->area.cursor : &app->input.cursor,100u);
    } else if (msg->type == CHARADE_MSG_KEY) {
        if (msg->as.key.code == CHARADE_KEY_ESCAPE ||
            (msg->as.key.rune == (uint32_t)'c' && msg->as.key.mods == CHARADE_MOD_CTRL)) {
            return charade_cmd_push(queue,charade_cmd_quit());
        }
        if (msg->as.key.code == CHARADE_KEY_TAB && msg->as.key.mods == 0u) {
            app->focus_area = !app->focus_area;
            status = charade_cursor_focus(&app->input.cursor,!app->focus_area);
            if (status == CHARADE_OK) status = charade_cursor_focus(&app->area.cursor,app->focus_area != 0);
        } else if (app->focus_area) {
            status = charade_textarea_update(&app->area,msg);
        } else {
            status = charade_textinput_update(&app->input,msg);
        }
    } else if (msg->type == CHARADE_MSG_PASTE) {
        status = app->focus_area ? charade_textarea_update(&app->area,msg)
                                 : charade_textinput_update(&app->input,msg);
    }
    return status;
}

static charade_status editor_view(void *model, charade_canvas *canvas, void *ctx)
{
    editor_app *app = (editor_app *)ctx;
    charade_style heading = charade_style_new();
    charade_status status;
    uint32_t x = 0u, y = 0u;
    bool visible;
    charade_cursor_shape shape;
    static const char help[] = "Tab switches focus · Ctrl+C/Esc quits · arrows/Home/End/edit keys work";
    (void)model;
    heading = charade_style_attributes(heading,CHARADE_ATTR_BOLD,true);
    heading = charade_style_fg(heading,charade_color_rgb(100u,220u,255u));
    {
        static const char title[] = "CHARADE REAL-CURSOR EDITOR";
        status = charade_canvas_draw_text(canvas,2u,0u,title,sizeof(title)-1u,heading,NULL);
    }
    if (status == CHARADE_OK) status = charade_textinput_view(&app->input,canvas,3u,3u);
    if (status == CHARADE_OK) status = charade_textarea_view(&app->area,canvas,3u,6u);
    if (status == CHARADE_OK) status = charade_canvas_draw_text(canvas,2u,13u,help,sizeof(help)-1u,
                                                            charade_style_new(),NULL);
    if (status != CHARADE_OK) return status;
    if (app->focus_area) {
        status = charade_textarea_cursor_position(&app->area,&x,&y);
        x += 3u; y += 6u;
        visible = app->area.cursor.visible;
        shape = app->area.cursor.shape;
    } else {
        status = charade_textinput_cursor_position(&app->input,&x,&y);
        x += 3u; y += 3u;
        visible = app->input.cursor.visible;
        shape = app->input.cursor.shape;
    }
    if (status == CHARADE_OK) status = charade_screen_set_cursor(&app->program.screen,x,y,visible,shape);
    return status;
}

int main(void)
{
    charade_posix_terminal terminal;
    charade_program_config config;
    editor_app app;
    charade_status status;
    static const char area_text[] = "A logical-line textarea.\nUnicode editing: 界面, é, 👩‍💻.\nMove vertically; horizontal scrolling follows the cursor.";
    memset(&app,0,sizeof(app));
    status = charade_textinput_init(&app.input,editor_storage,sizeof(editor_storage));
    if (status == CHARADE_OK) status = charade_textinput_set(&app.input,"edit me",7u);
    app.input.width = 64u;
    app.input.prompt = (charade_str){"input › ",8u};
    if (status == CHARADE_OK) status = charade_textarea_init(&app.area,editor_storage + 256u,256u);
    if (status == CHARADE_OK) status = charade_textarea_set(&app.area,area_text,sizeof(area_text)-1u);
    app.area.width = 64u;
    app.area.height = 5u;
    if (status == CHARADE_OK) status = charade_cursor_focus(&app.input.cursor,true);
    if (status == CHARADE_OK) status = charade_cursor_focus(&app.area.cursor,false);
    if (status == CHARADE_OK) status = charade_posix_init(&terminal,STDIN_FILENO,STDOUT_FILENO,true);
    if (status != CHARADE_OK) {
        (void)fprintf(stderr,"editor setup: %s\n",charade_status_string(status));
        return 1;
    }
    memset(&config,0,sizeof(config));
    config.init = editor_init;
    config.update = editor_update;
    config.view = editor_view;
    config.ctx = &app;
    config.backend = charade_posix_backend(&terminal);
    config.caps = terminal.caps;
    config.front_cells = front;
    config.back_cells = back;
    config.width = W; config.height = H;
    config.output = output; config.output_cap = sizeof(output);
    config.events = events; config.event_cap = 32u;
    config.commands = commands; config.command_cap = 16u;
    config.timers = timers; config.timer_cap = 8u;
    config.read_buffer = input_bytes; config.read_cap = sizeof(input_bytes);
    status = charade_program_init(&app.program,&config);
    if (status == CHARADE_OK) status = charade_program_run(&app.program);
    {
        charade_status restored = charade_posix_restore(&terminal);
        if (status == CHARADE_OK) status = restored;
    }
    if (status != CHARADE_OK) (void)fprintf(stderr,"charade_editor: %s\n",charade_status_string(status));
    return status == CHARADE_OK ? 0 : 1;
}
