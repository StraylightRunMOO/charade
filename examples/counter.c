#define CHARADE_IMPLEMENTATION
#include "charade_compact_program.h"
#define CHARADE_POSIX_IMPLEMENTATION
#include "charade_posix.h"

#include <stdio.h>
#include <limits.h>
#include <unistd.h>

#define DEMO_W 64u
#define DEMO_H 16u

static charade_cell8 front_cells[DEMO_W * DEMO_H];
static charade_cell8 back_cells[DEMO_W * DEMO_H];
static charade_style styles[16];
static charade_glyph_entry glyphs[16];
static uint32_t style_slots[32],glyph_slots[32];
static uint64_t damage_words[64];
static charade_msg events[32];
static charade_cmd commands[16];
static charade_timer timers[8];
static char output[262144];
static char input[256];

typedef struct counter_model {
    int value;
    unsigned spinner;
} counter_model;

static charade_status counter_init(void *model, charade_cmd_queue *commands_out, void *ctx)
{
    (void)model;
    (void)ctx;
    return charade_cmd_push(commands_out,charade_cmd_every(1u,120u));
}

static charade_status counter_update(void *model_ptr, const charade_msg *msg,
                                   charade_cmd_queue *commands_out, void *ctx)
{
    counter_model *model = (counter_model *)model_ptr;
    (void)ctx;
    if (msg->type == CHARADE_MSG_TICK) ++model->spinner;
    if (msg->type == CHARADE_MSG_KEY) {
        if (msg->as.key.rune == 'q' || msg->as.key.code == CHARADE_KEY_ESCAPE) {
            return charade_cmd_push(commands_out,charade_cmd_quit());
        }
        if ((msg->as.key.code == CHARADE_KEY_UP || msg->as.key.rune == '+') && model->value<INT_MAX) ++model->value;
        if ((msg->as.key.code == CHARADE_KEY_DOWN || msg->as.key.rune == '-') && model->value>INT_MIN) --model->value;
    }
    return CHARADE_OK;
}

static charade_status counter_view(void *model_ptr, charade_paint *paint, void *ctx)
{
    static const char spinner[] = "|/-\\";
    counter_model *model = model_ptr;
    charade_style title=charade_style_attributes(charade_style_fg(charade_style_new(),charade_color_rgb(255u,175u,95u)),CHARADE_ATTR_BOLD,true);
    char text[128];
    (void)ctx;
    int len=snprintf(text,sizeof(text),"%c  CHARADE COUNTER | compact cells",spinner[model->spinner & 3u]);
    if(len<0||(size_t)len>=sizeof(text))return CHARADE_ERR_CAPACITY;
    charade_status st=charade_paint_text(paint,2,1,text,(size_t)len,title,NULL);
    if(st!=CHARADE_OK)return st;
    len=snprintf(text,sizeof(text),"value: %d\n\n↑/+ increment   ↓/- decrement   q quit",model->value);
    if(len<0||(size_t)len>=sizeof(text))return CHARADE_ERR_CAPACITY;
    return charade_paint_text(paint,2,3,text,(size_t)len,charade_style_new(),NULL);
}

int main(void)
{
    charade_posix_terminal terminal;
    charade_compact_program program;
    charade_compact pool;
    charade_damage damage;
    charade_compact_screen screen;
    charade_program_config config;
    counter_model model;
    charade_status status;
    model.value = 0;
    model.spinner = 0u;
    status = charade_posix_init(&terminal,STDIN_FILENO,STDOUT_FILENO,true);
    if (status != CHARADE_OK) {
        (void)fprintf(stderr,"terminal: %s\n",charade_status_string(status));
        return 1;
    }
    memset(&config,0,sizeof(config));
    config.model = &model;
    config.init = counter_init;
    config.update = counter_update;
    config.backend = charade_posix_backend(&terminal);
    config.caps = terminal.caps;
    config.events = events;
    config.event_cap = sizeof(events)/sizeof(events[0]);
    config.commands = commands;
    config.command_cap = sizeof(commands)/sizeof(commands[0]);
    config.timers = timers;
    config.timer_cap = sizeof(timers)/sizeof(timers[0]);
    config.read_buffer = input;
    config.read_cap = sizeof(input);
    status=charade_compact_init(&pool,styles,16,style_slots,32,glyphs,16,glyph_slots,32);
    if(status==CHARADE_OK&&!charade_damage_init(&damage,DEMO_W,DEMO_H,damage_words,64))status=CHARADE_ERR_CAPACITY;
    if(status==CHARADE_OK)status=charade_compact_screen_init(&screen,&pool,front_cells,DEMO_W*DEMO_H,back_cells,DEMO_W*DEMO_H,DEMO_W,DEMO_H,0,&damage,output,sizeof output,config.caps,config.backend.write,config.backend.ctx);
    if(status==CHARADE_OK)status=charade_compact_program_init(&program,&config,&screen,counter_view,false);
    if(status==CHARADE_OK)status=charade_program_run(&program.loop);
    {
        charade_status restored = charade_posix_restore(&terminal);
        if (status == CHARADE_OK) status = restored;
    }
    if (status != CHARADE_OK) (void)fprintf(stderr,"charade: %s\n",charade_status_string(status));
    return status == CHARADE_OK ? 0 : 1;
}
