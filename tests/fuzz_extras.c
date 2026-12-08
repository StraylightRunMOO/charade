#include "charade_anim.h"
#include "charade_compose.h"
#include "charade_components.h"
#include "charade_flex.h"
#include "charade_mouse.h"
#include <math.h>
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

static charade_msg random_key(uint32_t random)
{
    static const uint8_t codes[] = {
        CHARADE_KEY_RUNE,CHARADE_KEY_LEFT,CHARADE_KEY_RIGHT,CHARADE_KEY_HOME,CHARADE_KEY_END,
        CHARADE_KEY_BACKSPACE,CHARADE_KEY_DELETE,CHARADE_KEY_UP,CHARADE_KEY_DOWN,
        CHARADE_KEY_PGUP,CHARADE_KEY_PGDN,CHARADE_KEY_ENTER
    };
    static const uint32_t runes[] = {'a','Z',' ',0xa2u,0x754cu,0x1f600u,0xd800u,0x110000u};
    charade_msg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_KEY;
    msg.as.key.code = codes[random % sizeof(codes)];
    msg.as.key.rune = runes[(random >> 8) % (sizeof(runes)/sizeof(runes[0]))];
    msg.as.key.mods = (uint8_t)((random >> 16) & 7u);
    return msg;
}

int main(void)
{
    unsigned char bytes[96];
    char input_bytes[128], area_bytes[128];
    charade_cell cells[32u*8u], layer_cells[16u*4u];
    charade_canvas canvas, layer_canvas;
    charade_textinput input;
    charade_textarea area;
    charade_viewport viewport;
    charade_mouse_tracker tracker;
    charade_mouse_region regions[3];
    charade_mouse_event events[8];
    charade_flex_node nodes[5];
    charade_flex_item items[4];
    uint32_t stack[5];
    charade_flex_work work;
    charade_motion motions[4];
    charade_animator animator;
    charade_layer layer;
    uint32_t order[1];
    charade_compositor compositor;
    uint32_t random = 0x5ee9c11u;
    unsigned iteration;
    regions[0] = (charade_mouse_region){{0u,0u,8u,4u},1u,true};
    regions[1] = (charade_mouse_region){{4u,2u,8u,4u},2u,true};
    regions[2] = (charade_mouse_region){{0u,0u,32u,8u},3u,false};
    work.items = items; work.item_cap = 4u; work.stack = stack; work.stack_cap = 5u;
    (void)charade_canvas_init(&canvas,cells,32u,8u,0u);
    (void)charade_canvas_init(&layer_canvas,layer_cells,16u,4u,0u);
    (void)charade_textinput_init(&input,input_bytes,sizeof(input_bytes));
    (void)charade_textarea_init(&area,area_bytes,sizeof(area_bytes));
    (void)charade_viewport_init(&viewport,16u,4u);
    (void)charade_mouse_tracker_init(&tracker);
    (void)charade_animator_init(&animator,motions,4u);
    layer.canvas = &layer_canvas;
    layer.id = 42u;
    layer.visible = true;
    (void)charade_compositor_init(&compositor,&layer,1u,order,1u);
    for (iteration = 0u; iteration < 10000u; ++iteration) {
        size_t len = next_random(&random) % sizeof(bytes);
        size_t i;
        charade_msg msg;
        charade_status status;
        for (i = 0u; i < sizeof(bytes); ++i) bytes[i] = (unsigned char)next_random(&random);
        (void)charade_textinput_clear(&input);
        msg.type = CHARADE_MSG_PASTE;
        msg.flags = 0u;
        memset(&msg.as,0,sizeof(msg.as));
        msg.as.paste.len = len;
        msg.as.paste.truncated = (iteration % 997u) == 0u;
        if (len != 0u) memcpy(msg.as.paste.bytes,bytes,len);
        status = charade_textinput_update(&input,&msg);
        if (status != CHARADE_OK && status != CHARADE_ERR_INVALID_UTF8 && status != CHARADE_ERR_CAPACITY && status != CHARADE_ERR_INVALID_ARGUMENT) {
            return EXIT_FAILURE;
        }
        for (i = 0u; i < 6u; ++i) {
            msg = random_key(next_random(&random));
            status = charade_textinput_update(&input,&msg);
            if (status != CHARADE_OK && status != CHARADE_ERR_INVALID_UTF8 && status != CHARADE_ERR_CAPACITY && status != CHARADE_ERR_INVALID_ARGUMENT) {
                return EXIT_FAILURE;
            }
        }
        if (input.len > input.cap || input.cursor_byte > input.len || input.view_byte > input.cursor_byte) {
            return EXIT_FAILURE;
        }
        input.echo = (iteration & 1u) != 0u ? '*' : '\0';
        (void)charade_canvas_clear(&canvas,charade_style_new());
        (void)charade_textinput_view(&input,&canvas,0u,0u);
        (void)charade_textarea_set(&area,(const char *)bytes,len);
        for (i = 0u; i < 4u; ++i) {
            msg = random_key(next_random(&random));
            status = charade_textarea_update(&area,&msg);
            if (status != CHARADE_OK && status != CHARADE_ERR_INVALID_UTF8 && status != CHARADE_ERR_CAPACITY && status != CHARADE_ERR_INVALID_ARGUMENT) {
                return EXIT_FAILURE;
            }
        }
        if (area.len > area.cap || area.cursor_byte > area.len) return EXIT_FAILURE;
        (void)charade_textarea_view(&area,&canvas,0u,1u);
        (void)charade_viewport_set_content(&viewport,(const char *)bytes,len);
        (void)charade_viewport_scroll(&viewport,(int32_t)(next_random(&random)%31u)-15,
                                    (int32_t)(next_random(&random)%31u)-15);
        (void)charade_viewport_view(&viewport,&canvas,0u,4u);
        memset(&msg,0,sizeof(msg));
        msg.type = CHARADE_MSG_MOUSE;
        msg.as.mouse.x = (int32_t)(next_random(&random)%48u)-8;
        msg.as.mouse.y = (int32_t)(next_random(&random)%24u)-8;
        msg.as.mouse.kind = (uint8_t)(next_random(&random)%4u);
        msg.as.mouse.button = (uint8_t)(next_random(&random)%4u);
        {
            size_t written = 0u;
            size_t cap = next_random(&random)%9u;
            status = charade_mouse_tracker_track(&tracker,&msg,iteration,regions,3u,events,cap,&written);
            if (status != CHARADE_OK && status != CHARADE_ERR_CAPACITY) return EXIT_FAILURE;
            if (written > cap) return EXIT_FAILURE;
        }
        for (i = 0u; i < 5u; ++i) (void)charade_flex_node_init(&nodes[i]);
        for (i = 1u; i < 5u; ++i) {
            (void)charade_flex_add_child(nodes,5u,0u,(uint32_t)i);
            nodes[i].width = next_random(&random)%30u;
            nodes[i].height = next_random(&random)%8u;
            nodes[i].grow = (double)(next_random(&random)%4u);
            nodes[i].shrink = (double)(next_random(&random)%4u);
            nodes[i].min_width = next_random(&random)%8u;
            nodes[i].max_width = 24u;
        }
        nodes[0].direction = (uint8_t)(iteration&1u);
        nodes[0].justify = (uint8_t)(iteration%6u);
        nodes[0].gap = (uint16_t)(iteration%4u);
        status = charade_flex_layout(nodes,5u,0u,(charade_rect){0u,0u,64u,16u},&work);
        if (status != CHARADE_OK) return EXIT_FAILURE;
        (void)charade_animator_tween(&animator,1u,0.0,100.0,50.0,CHARADE_EASE_CUBIC_IN_OUT);
        (void)charade_animator_spring(&animator,2u,0.0,50.0,1.0+(double)(iteration%3u),
                                    (double)(iteration%4u)*0.5);
        (void)charade_animator_step(&animator,(double)(next_random(&random)%80u));
        for (i = 0u; i < 2u; ++i) {
            double value;
            if (charade_animator_value(&animator,i+1u,&value) == CHARADE_OK && !isfinite(value)) {
                return EXIT_FAILURE;
            }
        }
        (void)charade_canvas_clear_transparent(&layer_canvas);
        (void)charade_canvas_draw_text(&layer_canvas,0u,0u,(const char *)bytes,len,charade_style_new(),NULL);
        layer.x = (int32_t)(next_random(&random)%40u)-20;
        layer.y = (int32_t)(next_random(&random)%16u)-8;
        layer.z = (int32_t)(next_random(&random)%11u)-5;
        (void)charade_canvas_clear(&canvas,charade_style_new());
        if (charade_compositor_compose(&compositor,&canvas) != CHARADE_OK) return EXIT_FAILURE;
        {
            uint64_t id;
            uint32_t x,y;
            status = charade_compositor_hit(&compositor,layer.x,layer.y,&id,&x,&y);
            if (status != CHARADE_OK && status != CHARADE_AGAIN) return EXIT_FAILURE;
        }
    }
    (void)printf("extras fuzz regression: 10000 mixed arbitrary-byte/UI states passed\n");
    return EXIT_SUCCESS;
}
