#define CHARADE_IMPLEMENTATION
#include "charade.h"
#include "charade_anim.h"
#include "charade_compose.h"
#include "charade_flex.h"
#include "charade_mouse.h"
#include "charade_components.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 80u
#define H 24u
#define CHECK(call) do { status = (call); if (status != CHARADE_OK) goto done; } while (0)

static charade_cell front[W * H];
static charade_cell back[W * H];
static charade_cell base_cells[W * H];
static charade_cell overlay_cells[26 * 6];
static char output[1048576];

static charade_status write_stdout(void *ctx, const char *data, size_t len)
{
    FILE *file = (FILE *)ctx;
    return fwrite(data,1u,len,file) == len ? CHARADE_OK : CHARADE_ERR_IO;
}

int main(void)
{
    charade_flex_node nodes[3];
    charade_flex_item items[3];
    uint32_t stack[3];
    charade_flex_work work;
    charade_canvas base, overlay;
    charade_layer layers[2];
    uint32_t order[2];
    charade_compositor compositor;
    charade_motion motions[2];
    charade_animator animator;
    charade_progress progress;
    charade_mouse_tracker tracker;
    charade_mouse_region region;
    charade_mouse_event mouse_events[8];
    charade_msg mouse;
    charade_box_style panel = charade_box_style_new();
    charade_style title = charade_style_new();
    charade_caps caps;
    charade_screen screen;
    charade_status status = CHARADE_OK;
    size_t event_count = 0u, i;
    double value = 0.0;
    int32_t overlay_x = 0;
    char line[160];
    int len;
    static const char left_text[] =
        "FLEX / ROW\n\nleft.grow = 1\nright.grow = 2\ngap = 1\npadding = 1\n\nMin/max constraints and\nfractional remainders are\nresolved without recursion.";
    static const char right_text[] =
        "TRANSACTIONAL MOUSE\n\nSynthetic press + release\nat (58, 15).\n\nHover, click, drag, and wheel\nevents use fixed event storage.\nA full output queue rolls back\nthe tracker unchanged.";

    for (i = 0u; i < 3u; ++i) CHECK(charade_flex_node_init(&nodes[i]));
    nodes[0].direction = CHARADE_FLEX_ROW;
    nodes[0].gap = 1u;
    nodes[0].padding[0] = nodes[0].padding[2] = 1u;
    nodes[0].padding[1] = nodes[0].padding[3] = 1u;
    nodes[1].grow = 1.0;
    nodes[2].grow = 2.0;
    nodes[1].height = nodes[2].height = 18u;
    CHECK(charade_flex_add_child(nodes,3u,0u,1u));
    CHECK(charade_flex_add_child(nodes,3u,0u,2u));
    work.items = items; work.item_cap = 3u;
    work.stack = stack; work.stack_cap = 3u;
    CHECK(charade_flex_layout(nodes,3u,0u,(charade_rect){0u,2u,W,20u},&work));

    CHECK(charade_canvas_init(&base,base_cells,W,H,0u));
    CHECK(charade_canvas_init(&overlay,overlay_cells,26u,6u,0u));
    CHECK(charade_canvas_clear(&base,charade_style_new()));
    CHECK(charade_canvas_clear_transparent(&overlay));
    panel.border_kind = CHARADE_BORDER_ROUNDED;
    panel.border_text = charade_style_fg(charade_style_new(),charade_color_indexed(45u));
    panel.text = charade_style_fg(charade_style_new(),charade_color_indexed(252u));
    panel.padding[3] = 1u;
    panel.width = nodes[1].rect.w;
    panel.height = nodes[1].rect.h;
    CHECK(charade_canvas_draw_block(&base,nodes[1].rect,left_text,sizeof(left_text)-1u,&panel));
    panel.width = nodes[2].rect.w;
    panel.height = nodes[2].rect.h;
    panel.border_text = charade_style_fg(charade_style_new(),charade_color_indexed(213u));
    CHECK(charade_canvas_draw_block(&base,nodes[2].rect,right_text,sizeof(right_text)-1u,&panel));

    CHECK(charade_animator_init(&animator,motions,2u));
    CHECK(charade_animator_spring(&animator,1u,0.0,48.0,1.7,0.72));
    CHECK(charade_animator_tween(&animator,2u,0.0,0.86,900.0,CHARADE_EASE_CUBIC_IN_OUT));
    for (i = 0u; i < 24u; ++i) (void)charade_animator_step(&animator,1000.0 / 60.0);
    CHECK(charade_animator_value(&animator,1u,&value));
    overlay_x = (int32_t)value;
    CHECK(charade_animator_value(&animator,2u,&value));
    CHECK(charade_progress_init(&progress,22u));
    CHECK(charade_progress_set(&progress,value));
    progress.gradient = true;
    progress.gradient_from = charade_color_rgb(90u,100u,255u);
    progress.gradient_to = charade_color_rgb(80u,255u,180u);

    panel.width = 26u;
    panel.height = 6u;
    panel.padding[3] = 1u;
    panel.border_text = charade_style_fg(charade_style_new(),charade_color_rgb(255u,190u,80u));
    {
        static const char overlay_text[] =
            "SPRING OVERLAY\n\nStable z-order; transparent\nsource cells preserve the\nunderlying dashboard.";
        CHECK(charade_canvas_draw_block(&overlay,(charade_rect){0u,0u,26u,6u},
            overlay_text,sizeof(overlay_text)-1u,&panel));
    }
    CHECK(charade_progress_view(&progress,&overlay,1u,4u));

    layers[0] = (charade_layer){&base,0,0,0,100u,true};
    layers[1] = (charade_layer){&overlay,overlay_x,3,10,200u,true};
    CHECK(charade_compositor_init(&compositor,layers,2u,order,2u));

    CHECK(charade_mouse_tracker_init(&tracker));
    region.rect = (charade_rect){nodes[2].rect.x,nodes[2].rect.y,nodes[2].rect.w,nodes[2].rect.h};
    region.id = 42u; region.enabled = true;
    memset(&mouse,0,sizeof(mouse));
    mouse.type = CHARADE_MSG_MOUSE;
    mouse.as.mouse.x = 58; mouse.as.mouse.y = 15;
    mouse.as.mouse.kind = CHARADE_MOUSE_PRESS;
    CHECK(charade_mouse_tracker_track(&tracker,&mouse,1000u,&region,1u,mouse_events,8u,&event_count));
    mouse.as.mouse.kind = CHARADE_MOUSE_RELEASE;
    CHECK(charade_mouse_tracker_track(&tracker,&mouse,1010u,&region,1u,mouse_events,8u,&event_count));

    title = charade_style_attributes(title,CHARADE_ATTR_BOLD,true);
    title = charade_style_fg(title,charade_color_rgb(100u,220u,255u));
    CHECK(charade_canvas_draw_text(&base,2u,0u,
        "CHARADE 0.1 · ANIMATION / COMPOSITION / FLEX / MOUSE",52u,title,NULL));
    len = snprintf(line,sizeof(line),"mouse events=%zu  spring x=%d  composed cells are counted per frame",
                   event_count,(int)overlay_x);
    if (len < 0 || (size_t)len >= sizeof(line)) { status = CHARADE_ERR_CAPACITY; goto done; }
    CHECK(charade_canvas_draw_text(&base,2u,22u,line,(size_t)len,charade_style_new(),NULL));

    memset(&caps,0,sizeof(caps));
    caps.color = charade_color_profile_detect(getenv("TERM"),getenv("COLORTERM"));
    caps.utf8 = true;
    CHECK(charade_screen_init(&screen,front,back,W,H,0u,output,sizeof(output),caps,write_stdout,stdout));
    CHECK(charade_screen_begin(&screen,charade_style_new()));
    CHECK(charade_compositor_compose(&compositor,charade_screen_canvas(&screen)));
    CHECK(charade_screen_present(&screen));
    CHECK(charade_screen_shutdown(&screen));

done:
    if (status != CHARADE_OK) {
        (void)fprintf(stderr,"charade_dashboard: %s\n",charade_status_string(status));
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
