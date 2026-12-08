#include "charade.h"
#include "minitest.h"
#include <stdio.h>
#include <stdlib.h>

static bool contains_bytes(const char *haystack, size_t haystack_len,
                           const char *needle, size_t needle_len)
{
    size_t i;
    if (needle_len > haystack_len) return false;
    for (i = 0u; i + needle_len <= haystack_len; ++i) {
        if (memcmp(haystack+i,needle,needle_len) == 0) return true;
    }
    return false;
}

typedef struct fake_backend {
    uint64_t now;
    const char *input;
    size_t input_len;
    bool input_pending;
    char output[4096];
    size_t output_len;
    unsigned polls;
} fake_backend;

static charade_status fake_poll(void *ctx, int timeout_ms)
{
    fake_backend *fake = (fake_backend *)ctx;
    (void)timeout_ms;
    ++fake->polls;
    return fake->input_pending ? CHARADE_OK : CHARADE_AGAIN;
}

static charade_status fake_read(void *ctx, char *data, size_t cap, size_t *len)
{
    fake_backend *fake = (fake_backend *)ctx;
    if (!fake->input_pending) { *len = 0u; return CHARADE_AGAIN; }
    if (fake->input_len > cap) return CHARADE_ERR_CAPACITY;
    memcpy(data,fake->input,fake->input_len);
    *len = fake->input_len;
    fake->input_pending = false;
    return CHARADE_OK;
}

static charade_status fake_write(void *ctx, const char *data, size_t len)
{
    fake_backend *fake = (fake_backend *)ctx;
    if (len > sizeof(fake->output)-fake->output_len) return CHARADE_ERR_CAPACITY;
    memcpy(fake->output+fake->output_len,data,len);
    fake->output_len += len;
    return CHARADE_OK;
}

static uint64_t fake_now(void *ctx)
{
    return ((fake_backend *)ctx)->now;
}

typedef struct model {
    unsigned ticks;
    unsigned users;
    unsigned escapes;
    unsigned views;
    bool custom_on_key;
} model;

static charade_status model_init(void *raw, charade_cmd_queue *cmds, void *ctx)
{
    (void)ctx;
    (void)raw;
    return charade_cmd_push(cmds,charade_cmd_tick(77u,10u));
}

static charade_status overflow_init(void *raw, charade_cmd_queue *cmds, void *ctx)
{
    (void)raw;
    (void)ctx;
    return charade_cmd_push(cmds,charade_cmd_tick(78u,UINT64_MAX));
}

static charade_status periodic_init(void *raw, charade_cmd_queue *cmds, void *ctx)
{
    (void)raw;
    (void)ctx;
    return charade_cmd_push(cmds,charade_cmd_every(79u,2u));
}

static charade_status custom_user(void *ctx, charade_msg *out)
{
    (void)ctx;
    memset(out,0,sizeof(*out));
    out->type = CHARADE_MSG_USER;
    out->as.user.u64 = 42u;
    return CHARADE_OK;
}

static charade_status model_update(void *raw, const charade_msg *msg,
                                 charade_cmd_queue *cmds, void *ctx)
{
    model *m = (model *)raw;
    (void)ctx;
    if (msg->type == CHARADE_MSG_TICK) {
        CHARADE_CHECK_EQ(77u,msg->as.tick.id);
        ++m->ticks;
        if (m->ticks == 2u) return charade_cmd_push(cmds,charade_cmd_quit());
        return charade_cmd_push(cmds,charade_cmd_tick(77u,10u));
    }
    if (msg->type == CHARADE_MSG_USER && msg->as.user.u64 == 42u) ++m->users;
    if (msg->type == CHARADE_MSG_KEY && msg->as.key.code == CHARADE_KEY_ESCAPE) ++m->escapes;
    if (msg->type == CHARADE_MSG_KEY && msg->as.key.rune == 'u' && m->custom_on_key) {
        return charade_cmd_push(cmds,charade_cmd_custom(custom_user,NULL));
    }
    if (msg->type == CHARADE_MSG_KEY && msg->as.key.rune == 'q') {
        return charade_cmd_push(cmds,charade_cmd_quit());
    }
    return CHARADE_OK;
}

static charade_status model_view(void *raw, charade_canvas *canvas, void *ctx)
{
    model *m = (model *)raw;
    char text[64];
    int len;
    (void)ctx;
    ++m->views;
    len = snprintf(text,sizeof(text),"ticks=%u users=%u",m->ticks,m->users);
    if (len < 0) return CHARADE_ERR_IO;
    return charade_canvas_draw_text(canvas,0u,0u,text,(size_t)len,charade_style_new(),NULL);
}

static void configure(charade_program_config *config, model *m, fake_backend *fake,
                      charade_cell *front, charade_cell *back, charade_msg *events,
                      charade_cmd *commands, charade_timer *timers, char *output,
                      size_t output_cap, char *read_buffer)
{
    memset(config,0,sizeof(*config));
    config->model = m;
    config->init = model_init;
    config->update = model_update;
    config->view = model_view;
    config->backend.ctx = fake;
    config->backend.poll = fake_poll;
    config->backend.read = fake_read;
    config->backend.write = fake_write;
    config->backend.monotonic_ms = fake_now;
    config->caps.color = CHARADE_PROFILE_XTERM256;
    config->front_cells = front;
    config->back_cells = back;
    config->width = 8u;
    config->height = 2u;
    config->output = output;
    config->output_cap = output_cap;
    config->events = events;
    config->event_cap = 8u;
    config->commands = commands;
    config->command_cap = 4u;
    config->timers = timers;
    config->timer_cap = 4u;
    config->read_buffer = read_buffer;
    config->read_cap = 64u;
}

static int test_program_timers_and_quit(void)
{
    charade_cell front[16],back[16];
    charade_msg events[8];
    charade_cmd commands[4];
    charade_timer timers[4];
    char output[2048],read_buffer[64];
    charade_program_config config;
    charade_program program;
    fake_backend fake;
    model m;
    memset(&fake,0,sizeof(fake));
    memset(&m,0,sizeof(m));
    configure(&config,&m,&fake,front,back,events,commands,timers,output,sizeof(output),read_buffer);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_init(&program,&config));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_step(&program,0));
    CHARADE_CHECK_EQ(1u,m.views);
    fake.now = 9u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_step(&program,0));
    CHARADE_CHECK_EQ(0u,m.ticks);
    fake.now = 10u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_step(&program,0));
    CHARADE_CHECK_EQ(1u,m.ticks);
    fake.now = 20u;
    CHARADE_CHECK_EQ(CHARADE_QUIT,charade_program_step(&program,0));
    CHARADE_CHECK_EQ(2u,m.ticks);
    CHARADE_CHECK_EQ(64u,_Alignof(charade_program));
    return 0;
}

static int test_program_custom_message_and_input(void)
{
    charade_cell front[16],back[16];
    charade_msg events[8];
    charade_cmd commands[4];
    charade_timer timers[4];
    char output[2048],read_buffer[64];
    charade_program_config config;
    charade_program program;
    fake_backend fake;
    model m;
    memset(&fake,0,sizeof(fake));
    memset(&m,0,sizeof(m));
    fake.input = "u";
    fake.input_len = 1u;
    fake.input_pending = true;
    m.custom_on_key = true;
    configure(&config,&m,&fake,front,back,events,commands,timers,output,sizeof(output),read_buffer);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_init(&program,&config));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_step(&program,0));
    CHARADE_CHECK_EQ(1u,m.users);
    return 0;
}

static int test_program_run_and_shutdown(void)
{
    charade_cell front[16],back[16];
    charade_msg events[8];
    charade_cmd commands[4];
    charade_timer timers[4];
    char output[2048],read_buffer[64];
    charade_program_config config;
    charade_program program;
    fake_backend fake;
    model m;
    memset(&fake,0,sizeof(fake));
    memset(&m,0,sizeof(m));
    fake.input = "q";
    fake.input_len = 1u;
    fake.input_pending = true;
    configure(&config,&m,&fake,front,back,events,commands,timers,output,sizeof(output),read_buffer);
    config.caps.alternate_screen = true;
    config.caps.bracketed_paste = true;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_init(&program,&config));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_run(&program));
    CHARADE_CHECK(fake.output_len != 0u);
    CHARADE_CHECK(contains_bytes(fake.output,fake.output_len,"\033[?1049l",8u));
    return 0;
}

static int test_program_escape_timeout(void)
{
    charade_cell front[16],back[16];
    charade_msg events[8];
    charade_cmd commands[4];
    charade_timer timers[4];
    char output[2048],read_buffer[64];
    charade_program_config config;
    charade_program program;
    fake_backend fake;
    model m;
    memset(&fake,0,sizeof(fake)); memset(&m,0,sizeof(m));
    fake.input = "\033"; fake.input_len = 1u; fake.input_pending = true;
    configure(&config,&m,&fake,front,back,events,commands,timers,output,sizeof(output),read_buffer);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_init(&program,&config));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_step(&program,0));
    CHARADE_CHECK_EQ(0u,m.escapes);
    fake.now = 10u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_program_step(&program,0));
    CHARADE_CHECK_EQ(1u,m.escapes);
    return 0;
}

static int test_queue_and_timer_cancellation(void)
{
    charade_cmd commands[4];
    charade_cmd_queue queue;
    queue.items = commands; queue.cap = 1u; queue.len = 0u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_cmd_push(&queue,charade_cmd_tick(1u,1u)));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_cmd_push(&queue,charade_cmd_quit()));
    queue.items = NULL; queue.len = 0u;
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_cmd_push(&queue,charade_cmd_quit()));
    queue.cap = 0u;
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_cmd_push(&queue,charade_cmd_quit()));
    {
        charade_cell front[16],back[16];
        charade_msg events[8];
        charade_timer timers[4];
        char output[2048],read_buffer[64];
        charade_program_config config;
        charade_program program;
        fake_backend fake;
        model m;
        memset(&fake,0,sizeof(fake)); memset(&m,0,sizeof(m));
        configure(&config,&m,&fake,front,back,events,commands,timers,output,sizeof(output),read_buffer);
        config.command_cap = 1u;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_program_init(&program,&config));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_program_cancel_timer(&program,99u));
    }
    {
        charade_cell front[16],back[16];
        charade_msg events[8];
        charade_timer timers[4];
        char output[2048],read_buffer[64];
        charade_program_config config;
        charade_program program;
        fake_backend fake;
        model m;
        memset(&fake,0,sizeof(fake)); memset(&m,0,sizeof(m));
        fake.now = 1u;
        configure(&config,&m,&fake,front,back,events,commands,timers,output,sizeof(output),read_buffer);
        config.init = overflow_init;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_program_init(&program,&config));
        CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_program_step(&program,0));
    }
    {
        charade_cell front[16],back[16];
        charade_msg events[8];
        charade_timer timers[4];
        char output[2048],read_buffer[64];
        charade_program_config config;
        charade_program program;
        fake_backend fake;
        model m;
        memset(&fake,0,sizeof(fake)); memset(&m,0,sizeof(m));
        fake.now = UINT64_MAX - 2u;
        configure(&config,&m,&fake,front,back,events,commands,timers,output,sizeof(output),read_buffer);
        config.init = periodic_init;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_program_init(&program,&config));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_program_step(&program,0));
        fake.now = UINT64_MAX;
        CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_program_step(&program,0));
    }
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_program_timers_and_quit);
    CHARADE_RUN(test_program_custom_message_and_input);
    CHARADE_RUN(test_program_run_and_shutdown);
    CHARADE_RUN(test_program_escape_timeout);
    CHARADE_RUN(test_queue_and_timer_cancellation);
    (void)printf("program: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
