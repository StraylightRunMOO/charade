#define CHARADE_IMPLEMENTATION
#include "charade.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#if (defined(__i386__) || defined(__x86_64__)) && (defined(__GNUC__) || defined(__clang__))
#include <x86intrin.h>
#define CHARADE_BENCH_RDTSC 1
#else
#define CHARADE_BENCH_RDTSC 0
#endif

#define BENCH_W 80u
#define BENCH_H 24u
#define BENCH_REPS 7u

static uint64_t bench_sink;
static charade_cell front_cells[BENCH_W * BENCH_H];
static charade_cell back_cells[BENCH_W * BENCH_H];
static char output[1048576];

static uint64_t nanoseconds(void)
{
    struct timespec ts;
    (void)timespec_get(&ts,TIME_UTC);
    return (uint64_t)ts.tv_sec * 1000000000u + (uint64_t)ts.tv_nsec;
}

static uint64_t cycles(void)
{
#if CHARADE_BENCH_RDTSC
    return (uint64_t)__rdtsc();
#else
    return 0u;
#endif
}

typedef void (*bench_fn)(void *ctx, size_t iterations);

typedef struct bench_result {
    uint64_t ns;
    uint64_t cycles;
} bench_result;

static bench_result run_best(const char *name, bench_fn fn, void *ctx,
                             size_t iterations, uint64_t units_per_iteration)
{
    bench_result best = {UINT64_MAX,UINT64_MAX};
    unsigned rep;
    fn(ctx,iterations / 10u + 1u);
    for (rep = 0u; rep < BENCH_REPS; ++rep) {
        uint64_t c0 = cycles();
        uint64_t n0 = nanoseconds();
        uint64_t elapsed;
        fn(ctx,iterations);
        elapsed = nanoseconds() - n0;
        if (elapsed < best.ns) {
            best.ns = elapsed;
            best.cycles = cycles() - c0;
        }
    }
    (void)printf("%-24s %9.3f ms %10.1f ns/op %10.1f cyc/op %10.2f Munits/s\n",
        name,(double)best.ns / 1.0e6,(double)best.ns / (double)iterations,
        best.cycles == 0u ? 0.0 : (double)best.cycles / (double)iterations,
        best.ns == 0u ? 0.0 : (double)units_per_iteration * (double)iterations * 1000.0 /
                              (double)best.ns);
    return best;
}

static void bench_utf8(void *ctx, size_t iterations)
{
    static const char text[] = "ASCII 界 é 👩‍💻 🇺🇳 multilingual terminal text\n";
    size_t i;
    (void)ctx;
    for (i = 0u; i < iterations; ++i) {
        bench_sink += charade_text_width(text,sizeof(text)-1u);
    }
}

static void bench_color(void *ctx, size_t iterations)
{
    size_t i;
    uint32_t sum = 0u;
    (void)ctx;
    for (i = 0u; i < iterations; ++i) {
        uint8_t r = (uint8_t)i;
        uint8_t g = (uint8_t)(i * 3u);
        uint8_t b = (uint8_t)(i * 7u);
        sum += charade_xterm256_from_rgb(r,g,b);
        sum += charade_ansi16_from_rgb(r,g,b);
    }
    bench_sink += sum;
}

static void bench_canvas(void *ctx, size_t iterations)
{
    charade_canvas *canvas = (charade_canvas *)ctx;
    static const char line[] = "The quick brown fox jumps over 界面 and 👩‍💻";
    size_t i;
    for (i = 0u; i < iterations; ++i) {
        uint32_t y;
        (void)charade_canvas_clear(canvas,charade_style_new());
        for (y = 0u; y < canvas->height; ++y) {
            (void)charade_canvas_draw_text(canvas,0u,y,line,sizeof(line)-1u,
                                         charade_style_new(),NULL);
        }
    }
}

static charade_status sink_write(void *ctx, const char *data, size_t len)
{
    (void)ctx; (void)data;
    bench_sink += len;
    return CHARADE_OK;
}

static void bench_diff(void *ctx, size_t iterations)
{
    charade_screen *screen = (charade_screen *)ctx;
    static const char line[] = "unchanged frame with 界面 and truecolor";
    size_t i;
    for (i = 0u; i < iterations; ++i) {
        (void)charade_screen_begin(screen,charade_style_new());
        (void)charade_canvas_draw_text(charade_screen_canvas(screen),0u,0u,
                                     line,sizeof(line)-1u,charade_style_new(),NULL);
        (void)charade_screen_present(screen);
    }
}

static void bench_input(void *ctx, size_t iterations)
{
    charade_input_parser *parser = (charade_input_parser *)ctx;
    static const char keys[] = "a\033[A\033[1;5C\033[3~";
    charade_msg messages[4];
    size_t i;
    for (i = 0u; i < iterations; ++i) {
        size_t n = 0u;
        (void)charade_input_feed(parser,keys,sizeof(keys)-1u,messages,4u,&n);
        bench_sink += n;
    }
}

int main(void)
{
    charade_canvas canvas;
    charade_screen screen;
    charade_input_parser parser;
    charade_caps caps;
    memset(&caps,0,sizeof(caps));
    caps.color = CHARADE_PROFILE_TRUECOLOR;
    (void)charade_canvas_init(&canvas,back_cells,BENCH_W,BENCH_H,0u);
    (void)charade_screen_init(&screen,front_cells,back_cells,BENCH_W,BENCH_H,0u,
                            output,sizeof(output),caps,sink_write,NULL);
    charade_input_init(&parser);
    (void)printf("charade benchmark; best of %u; -O3 -march=native recommended\n",BENCH_REPS);
    (void)printf("%-24s %12s %15s %15s %17s\n","workload","elapsed","latency","cycles","throughput");
    (void)run_best("utf8-width",bench_utf8,NULL,200000u,1u);
    (void)run_best("rgb-to-256+16",bench_color,NULL,1000000u,2u);
    (void)run_best("canvas-80x24",bench_canvas,&canvas,20000u,BENCH_W*BENCH_H);
    (void)run_best("diff-noop-80x24",bench_diff,&screen,200000u,BENCH_W*BENCH_H);
    (void)run_best("input-four-keys",bench_input,&parser,1000000u,4u);
    (void)printf("checksum=%" PRIu64 " (optimizer barrier)\n",bench_sink);
    return 0;
}
