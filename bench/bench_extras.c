#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_anim.h"
#include "charade_compose.h"
#include "charade_flex.h"
#include "charade_mouse.h"
#include "charade_components.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
#include <x86intrin.h>
#define HAVE_RDTSC 1
#else
#define HAVE_RDTSC 0
#endif

#define W 80u
#define H 24u
#define REPS 7u

static uint64_t sink;
static charade_cell output_cells[W * H];
static charade_cell base_cells[W * H];
static charade_cell overlay_cells[24 * 6];
static charade_cell component_cells[W * 4];

static uint64_t now_ns(void)
{
    struct timespec ts;
    (void)timespec_get(&ts,TIME_UTC);
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

static uint64_t cycles(void)
{
#if HAVE_RDTSC
    return (uint64_t)__rdtsc();
#else
    return 0u;
#endif
}

typedef void (*bench_fn)(void *ctx, size_t iterations);

static void run_best(const char *name, bench_fn fn, void *ctx, size_t iterations,
                     uint64_t units)
{
    uint64_t best_ns = UINT64_MAX, best_cycles = 0u;
    unsigned rep;
    fn(ctx,iterations / 10u + 1u);
    for (rep = 0u; rep < REPS; ++rep) {
        uint64_t c0 = cycles();
        uint64_t n0 = now_ns();
        uint64_t elapsed;
        fn(ctx,iterations);
        elapsed = now_ns() - n0;
        if (elapsed < best_ns) {
            best_ns = elapsed;
            best_cycles = cycles() - c0;
        }
    }
    (void)printf("%-24s %9.3f ms %10.1f ns/op %10.1f cyc/op %10.2f Munits/s\n",
        name,(double)best_ns / 1.0e6,(double)best_ns / (double)iterations,
        best_cycles == 0u ? 0.0 : (double)best_cycles / (double)iterations,
        best_ns == 0u ? 0.0 : (double)units * (double)iterations * 1000.0 / (double)best_ns);
}

static void bench_spring(void *ctx, size_t iterations)
{
    charade_spring *spring = (charade_spring *)ctx;
    size_t i;
    for (i = 0u; i < iterations; ++i) {
        if ((i & 1023u) == 0u) (void)charade_spring_set_target(spring,(i & 1024u) ? 0.0 : 70.0);
        sink += (uint64_t)charade_spring_step(spring,1.0);
    }
}

static void bench_easing(void *ctx, size_t iterations)
{
    size_t i;
    double sum = 0.0;
    (void)ctx;
    for (i = 0u; i < iterations; ++i) {
        double t = (double)(i & 1023u) / 1023.0;
        sum += charade_ease_apply(CHARADE_EASE_CUBIC_IN_OUT,t);
        sum += charade_ease_apply(CHARADE_EASE_BOUNCE_OUT,t);
    }
    sink += (uint64_t)sum;
}

typedef struct compose_ctx {
    charade_canvas base, overlay, output;
    charade_layer layers[2];
    charade_compositor compositor;
    uint32_t order[2];
} compose_ctx;

static void bench_compose(void *opaque, size_t iterations)
{
    compose_ctx *ctx = (compose_ctx *)opaque;
    size_t i;
    for (i = 0u; i < iterations; ++i) {
        ctx->layers[1].x = (int32_t)(i % 50u);
        (void)charade_compositor_compose(&ctx->compositor,&ctx->output);
        sink += ctx->compositor.composed_cells;
    }
}

typedef struct flex_ctx {
    charade_flex_node nodes[5];
    charade_flex_item items[4];
    uint32_t stack[5];
    charade_flex_work work;
} flex_ctx;

static void bench_flex(void *opaque, size_t iterations)
{
    flex_ctx *ctx = (flex_ctx *)opaque;
    size_t i;
    for (i = 0u; i < iterations; ++i) {
        (void)charade_flex_layout(ctx->nodes,5u,0u,(charade_rect){0u,0u,W,H},&ctx->work);
        sink += ctx->nodes[4].rect.x;
    }
}

typedef struct mouse_ctx {
    charade_mouse_tracker tracker;
    charade_mouse_region region;
    charade_mouse_event events[8];
    charade_msg press, release;
} mouse_ctx;

static void bench_mouse(void *opaque, size_t iterations)
{
    mouse_ctx *ctx = (mouse_ctx *)opaque;
    size_t i;
    for (i = 0u; i < iterations; ++i) {
        size_t count = 0u;
        (void)charade_mouse_tracker_track(&ctx->tracker,&ctx->press,i*2u,
            &ctx->region,1u,ctx->events,8u,&count);
        sink += count;
        (void)charade_mouse_tracker_track(&ctx->tracker,&ctx->release,i*2u+1u,
            &ctx->region,1u,ctx->events,8u,&count);
        sink += count;
    }
}

typedef struct edit_ctx {
    charade_textinput input;
    charade_canvas canvas;
    charade_msg left, right;
    char storage[128];
} edit_ctx;

static void bench_edit(void *opaque, size_t iterations)
{
    edit_ctx *ctx = (edit_ctx *)opaque;
    size_t i;
    for (i = 0u; i < iterations; ++i) {
        (void)charade_canvas_clear(&ctx->canvas,charade_style_new());
        (void)charade_textinput_view(&ctx->input,&ctx->canvas,0u,0u);
        (void)charade_textinput_update(&ctx->input,(i & 1u) ? &ctx->left : &ctx->right);
        sink += ctx->input.len;
    }
}

static void init_compose(compose_ctx *ctx)
{
    memset(ctx,0,sizeof(*ctx));
    (void)charade_canvas_init(&ctx->base,base_cells,W,H,0u);
    (void)charade_canvas_init(&ctx->overlay,overlay_cells,24u,6u,0u);
    (void)charade_canvas_init(&ctx->output,output_cells,W,H,0u);
    (void)charade_canvas_clear(&ctx->base,charade_style_new());
    (void)charade_canvas_clear(&ctx->output,charade_style_new());
    (void)charade_canvas_clear_transparent(&ctx->overlay);
    (void)charade_canvas_draw_text(&ctx->base,0u,0u,"base layer",10u,charade_style_new(),NULL);
    (void)charade_canvas_fill(&ctx->overlay,(charade_rect){0u,0u,24u,6u},"x",1u,charade_style_new());
    ctx->layers[0] = (charade_layer){&ctx->base,0,0,0,1u,true};
    ctx->layers[1] = (charade_layer){&ctx->overlay,0,3,1,2u,true};
    (void)charade_compositor_init(&ctx->compositor,ctx->layers,2u,ctx->order,2u);
}

static void init_flex(flex_ctx *ctx)
{
    size_t i;
    memset(ctx,0,sizeof(*ctx));
    for (i = 0u; i < 5u; ++i) (void)charade_flex_node_init(&ctx->nodes[i]);
    ctx->nodes[0].direction = CHARADE_FLEX_ROW;
    ctx->nodes[0].gap = 1u;
    for (i = 1u; i < 5u; ++i) {
        ctx->nodes[i].grow = (double)i;
        ctx->nodes[i].height = 10u;
        (void)charade_flex_add_child(ctx->nodes,5u,0u,(uint32_t)i);
    }
    ctx->work.items = ctx->items; ctx->work.item_cap = 4u;
    ctx->work.stack = ctx->stack; ctx->work.stack_cap = 5u;
}

static void init_mouse(mouse_ctx *ctx)
{
    memset(ctx,0,sizeof(*ctx));
    (void)charade_mouse_tracker_init(&ctx->tracker);
    ctx->region.rect = (charade_rect){0u,0u,W,H}; ctx->region.id = 1u; ctx->region.enabled = true;
    ctx->press.type = ctx->release.type = CHARADE_MSG_MOUSE;
    ctx->press.as.mouse.kind = CHARADE_MOUSE_PRESS;
    ctx->release.as.mouse.kind = CHARADE_MOUSE_RELEASE;
    ctx->press.as.mouse.x = ctx->release.as.mouse.x = 4;
    ctx->press.as.mouse.y = ctx->release.as.mouse.y = 4;
}

static void init_edit(edit_ctx *ctx)
{
    static const char text[] = "The quick brown fox jumps over 界面";
    memset(ctx,0,sizeof(*ctx));
    (void)charade_textinput_init(&ctx->input,ctx->storage,sizeof(ctx->storage));
    (void)charade_textinput_set(&ctx->input,text,sizeof(text)-1u);
    ctx->input.width = W;
    (void)charade_cursor_focus(&ctx->input.cursor,false);
    (void)charade_canvas_init(&ctx->canvas,component_cells,W,4u,0u);
    ctx->left.type = ctx->right.type = CHARADE_MSG_KEY;
    ctx->left.as.key.code = CHARADE_KEY_LEFT;
    ctx->right.as.key.code = CHARADE_KEY_RIGHT;
}

int main(void)
{
    charade_spring spring;
    compose_ctx compose;
    flex_ctx flex;
    mouse_ctx mouse;
    edit_ctx edit;
    (void)charade_spring_init(&spring,0.0,1.5,0.7);
    (void)charade_spring_set_target(&spring,70.0);
    init_compose(&compose);
    init_flex(&flex);
    init_mouse(&mouse);
    init_edit(&edit);
    (void)printf("charade extras benchmark; best of %u; -O3 -march=native recommended\n",REPS);
    (void)printf("%-24s %12s %15s %15s %17s\n","workload","elapsed","latency","cycles","throughput");
    run_best("spring-analytic",bench_spring,&spring,1000000u,1u);
    run_best("easing-two-curves",bench_easing,NULL,500000u,2u);
    run_best("compose-80x24",bench_compose,&compose,30000u,2u*W*H);
    run_best("flex-four-children",bench_flex,&flex,200000u,5u);
    run_best("mouse-click-cycle",bench_mouse,&mouse,500000u,2u);
    run_best("textinput-view-edit",bench_edit,&edit,300000u,1u);
    (void)printf("checksum=%" PRIu64 " (optimizer barrier)\n",sink);
    return 0;
}
