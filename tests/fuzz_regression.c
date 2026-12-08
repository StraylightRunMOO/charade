#include "charade.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t next_random(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

int main(void)
{
    unsigned char bytes[257];
    charade_cell cells[16u * 4u];
    charade_canvas canvas;
    charade_input_parser parser;
    charade_msg messages[64];
    char output[512];
    uint32_t random = 0x51ee123u;
    unsigned iteration;
    (void)charade_canvas_init(&canvas,cells,16u,4u,0u);
    charade_input_init(&parser);
    for (iteration = 0u; iteration < 20000u; ++iteration) {
        size_t len = next_random(&random) % sizeof(bytes);
        size_t i;
        size_t offset = 0u;
        uint32_t cp;
        size_t used;
        for (i = 0u; i < sizeof(bytes); ++i) bytes[i] = (unsigned char)next_random(&random);
        (void)charade_utf8_decode((const char *)bytes,len,&cp,&used);
        while (offset < len) {
            charade_cluster cluster;
            if (charade_grapheme_next((const char *)bytes,len,offset,&cluster) != CHARADE_OK ||
                cluster.len == 0u) {
                (void)fprintf(stderr,"grapheme made no progress at %u\n",iteration);
                return EXIT_FAILURE;
            }
            offset += cluster.len;
        }
        (void)charade_canvas_clear(&canvas,charade_style_new());
        (void)charade_canvas_draw_text(&canvas,0u,0u,(const char *)bytes,len,
                                     charade_style_new(),NULL);
        {
            size_t written = 0u;
            charade_status status = charade_input_feed(&parser,(const char *)bytes,len,
                                                   messages,64u,&written);
            if (status == CHARADE_ERR_CAPACITY) charade_input_init(&parser);
            else if (status != CHARADE_OK) return EXIT_FAILURE;
        }
        {
            charade_out out;
            charade_style style = charade_style_new();
            style.fg = charade_color_rgb(bytes[0],bytes[1],bytes[2]);
            charade_out_init(&out,output,sizeof(output));
            (void)charade_sgr(&out,style,(charade_color_profile)(iteration % 4u));
            (void)charade_out_finish(&out);
        }
    }
    (void)printf("fuzz regression: 20000 arbitrary byte strings passed\n");
    return EXIT_SUCCESS;
}
