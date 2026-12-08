#include "charade_compose.h"
#include "minitest.h"
#include <stdlib.h>
#include <string.h>

static charade_canvas make_canvas(charade_cell *cells, uint32_t w, uint32_t h, int transparent)
{
    charade_canvas canvas;
    (void)charade_canvas_init(&canvas,cells,w,h,0u);
    if (transparent) (void)charade_canvas_clear_transparent(&canvas);
    else (void)charade_canvas_clear(&canvas,charade_style_new());
    return canvas;
}

static int test_stable_z_order_and_transparency(void)
{
    charade_cell low_cells[4], high_cells[4], top_cells[4], dst_cells[16];
    charade_canvas low = make_canvas(low_cells,2u,2u,1);
    charade_canvas high = make_canvas(high_cells,2u,2u,1);
    charade_canvas top = make_canvas(top_cells,2u,2u,1);
    charade_canvas dst = make_canvas(dst_cells,4u,4u,0);
    charade_layer layers[3];
    uint32_t order[3];
    charade_compositor compositor;
    memset(layers,0,sizeof(layers));
    (void)charade_canvas_put(&low,0u,0u,"L",1u,charade_style_new());
    (void)charade_canvas_put(&high,0u,0u,"H",1u,charade_style_new());
    (void)charade_canvas_put(&top,1u,0u,"T",1u,charade_style_new());
    layers[0] = (charade_layer){&high,0u,0u,5u,10u,true};
    layers[1] = (charade_layer){&low,0u,0u,1u,11u,true};
    layers[2] = (charade_layer){&top,0u,0u,5u,12u,true};
    CHARADE_CHECK_EQ(64u,_Alignof(charade_compositor));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_init(&compositor,layers,3u,order,3u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_compose(&compositor,&dst));
    CHARADE_CHECK(dst_cells[0].text[0] == 'H');
    CHARADE_CHECK(dst_cells[1].text[0] == 'T');
    CHARADE_CHECK_EQ(3u,compositor.composed_cells);
    CHARADE_CHECK_EQ(1u,order[0]);
    CHARADE_CHECK(order[1] == 0u && order[2] == 2u);
    return 0;
}

static int test_clipping_wide_cells_and_invisible_layers(void)
{
    charade_cell source_cells[4], dst_cells[6];
    charade_canvas source = make_canvas(source_cells,2u,2u,1);
    charade_canvas dst = make_canvas(dst_cells,3u,2u,0);
    charade_layer layer;
    uint32_t order[1];
    charade_compositor compositor;
    (void)charade_canvas_put(&source,0u,0u,"界",3u,charade_style_new());
    (void)charade_canvas_put(&source,0u,1u,"x",1u,charade_style_new());
    layer = (charade_layer){&source,2u,0u,0u,44u,true};
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_init(&compositor,&layer,1u,order,1u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_compose(&compositor,&dst));
    CHARADE_CHECK_EQ(1u,compositor.composed_cells);
    CHARADE_CHECK(dst_cells[5u].text[0] == 'x');
    layer.x = 1u;
    (void)charade_canvas_clear_transparent(&source);
    (void)charade_canvas_put(&source,0u,0u,"界",3u,charade_style_new());
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_compose(&compositor,&dst));
    CHARADE_CHECK_EQ(2u,dst_cells[1].width);
    CHARADE_CHECK_EQ(1u,dst_cells[2].continuation);
    layer.x = -1;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_compose(&compositor,&dst));
    layer.visible = false;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_compose(&compositor,&dst));
    CHARADE_CHECK_EQ(0u,compositor.composed_cells);
    return 0;
}

static int test_hit_testing_is_independent_and_transparent(void)
{
    charade_cell a_cells[1], b_cells[2];
    charade_canvas a = make_canvas(a_cells,1u,1u,1);
    charade_canvas b = make_canvas(b_cells,2u,1u,1);
    charade_layer layers[2];
    uint32_t order[2];
    charade_compositor compositor;
    uint64_t id = 0u;
    uint32_t x = 99u,y = 99u;
    (void)charade_canvas_put(&a,0u,0u,"a",1u,charade_style_new());
    (void)charade_canvas_put(&b,1u,0u,"b",1u,charade_style_new());
    layers[0] = (charade_layer){&a,0u,0u,8u,100u,true};
    layers[1] = (charade_layer){&b,0u,0u,8u,200u,true};
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_init(&compositor,layers,2u,order,2u));
    order[0] = 1u; order[1] = 0u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_hit(&compositor,0u,0u,&id,&x,&y));
    CHARADE_CHECK_EQ(100u,id);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_hit(&compositor,1u,0u,&id,&x,&y));
    CHARADE_CHECK_EQ(200u,id);
    CHARADE_CHECK_EQ(1u,x);
    layers[0].z = 9u;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_hit(&compositor,0u,0u,&id,&x,&y));
    CHARADE_CHECK_EQ(100u,id);
    layers[0].visible = false;
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_compositor_hit(&compositor,0u,0u,&id,&x,&y));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_compositor_hit(&compositor,-1,0u,&id,&x,&y));
    return 0;
}

static int test_compositor_errors_and_empty(void)
{
    charade_compositor compositor;
    charade_layer layer;
    uint32_t order[1];
    uint64_t id;
    uint32_t x,y;
    charade_cell cell;
    charade_canvas dst = make_canvas(&cell,1u,1u,0);
    memset(&layer,0,sizeof(layer));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_compositor_init(&compositor,&layer,1u,order,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_init(&compositor,NULL,0u,NULL,0u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_compose(&compositor,&dst));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_compositor_hit(&compositor,0u,0u,&id,&x,&y));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_compositor_compose(NULL,&dst));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_compositor_init(&compositor,&layer,1u,order,1u));
    layer.visible = true;
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_compositor_compose(&compositor,&dst));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_compositor_hit(&compositor,0u,0u,&id,&x,&y));
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_stable_z_order_and_transparency);
    CHARADE_RUN(test_clipping_wide_cells_and_invisible_layers);
    CHARADE_RUN(test_hit_testing_is_independent_and_transparent);
    CHARADE_RUN(test_compositor_errors_and_empty);
    (void)printf("compose: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
