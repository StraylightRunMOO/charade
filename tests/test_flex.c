#include "charade_flex.h"
#include "minitest.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void init_nodes(charade_flex_node *nodes, size_t count)
{
    size_t i;
    for (i = 0u; i < count; ++i) (void)charade_flex_node_init(&nodes[i]);
}

static charade_status layout(charade_flex_node *nodes, size_t count, charade_rect rect,
                           charade_flex_item *items, size_t item_cap,
                           uint32_t *stack, size_t stack_cap)
{
    charade_flex_work work;
    work.items = items;
    work.item_cap = item_cap;
    work.stack = stack;
    work.stack_cap = stack_cap;
    return charade_flex_layout(nodes,count,0u,rect,&work);
}

static int test_node_init_and_tree_validation(void)
{
    charade_flex_node nodes[3];
    init_nodes(nodes,3u);
    CHARADE_CHECK_EQ(CHARADE_FLEX_ROW,nodes[0].direction);
    CHARADE_CHECK_EQ(CHARADE_FLEX_ALIGN_STRETCH,nodes[0].align_items);
    CHARADE_CHECK_EQ(1.0,nodes[0].shrink);
    CHARADE_CHECK_EQ(-1,nodes[0].basis);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_flex_add_child(nodes,3u,0u,1u));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_flex_add_child(nodes,3u,0u,2u));
    CHARADE_CHECK_EQ(1u,nodes[0].first_child);
    CHARADE_CHECK_EQ(2u,nodes[1].next_sibling);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_flex_add_child(nodes,3u,0u,1u));
    CHARADE_CHECK_EQ(CHARADE_ERR_BOUNDS,charade_flex_add_child(nodes,3u,0u,3u));
    init_nodes(nodes,3u);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_flex_add_child(nodes,3u,0u,1u));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_flex_add_child(nodes,3u,1u,0u));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_flex_add_child(nodes,3u,0u,0u));
    nodes[0].first_child = 99u;
    nodes[2].parent = CHARADE_FLEX_NIL;
    nodes[2].next_sibling = CHARADE_FLEX_NIL;
    CHARADE_CHECK_EQ(CHARADE_ERR_STATE,charade_flex_add_child(nodes,3u,0u,2u));
    return 0;
}

static int test_grow_odd_width_and_max_redistribution(void)
{
    charade_flex_node nodes[3];
    charade_flex_item items[2];
    uint32_t stack[3];
    init_nodes(nodes,3u);
    charade_flex_add_child(nodes,3u,0u,1u);
    charade_flex_add_child(nodes,3u,0u,2u);
    nodes[1].grow = nodes[2].grow = 1.0;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,3u,(charade_rect){0u,0u,11u,4u},items,2u,stack,3u));
    CHARADE_CHECK_EQ(5u,nodes[1].rect.w);
    CHARADE_CHECK_EQ(6u,nodes[2].rect.w);
    CHARADE_CHECK_EQ(5u,nodes[2].rect.x);
    nodes[1].width = nodes[2].width = 20u;
    nodes[1].max_width = 30u;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,3u,(charade_rect){0u,0u,100u,4u},items,2u,stack,3u));
    CHARADE_CHECK_EQ(30u,nodes[1].rect.w);
    CHARADE_CHECK_EQ(70u,nodes[2].rect.w);
    CHARADE_CHECK_EQ(30u,nodes[2].rect.x);
    return 0;
}

static int test_shrink_min_redistribution_and_zero_factors(void)
{
    charade_flex_node nodes[3];
    charade_flex_item items[2];
    uint32_t stack[3];
    init_nodes(nodes,3u);
    charade_flex_add_child(nodes,3u,0u,1u);
    charade_flex_add_child(nodes,3u,0u,2u);
    nodes[1].width = nodes[2].width = 50u;
    nodes[1].min_width = 40u;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,3u,(charade_rect){0u,0u,50u,4u},items,2u,stack,3u));
    CHARADE_CHECK_EQ(40u,nodes[1].rect.w);
    CHARADE_CHECK_EQ(10u,nodes[2].rect.w);
    CHARADE_CHECK_EQ(40u,nodes[2].rect.x);
    nodes[1].min_width = 0u;
    nodes[1].shrink = nodes[2].shrink = 0.0;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,3u,(charade_rect){0u,0u,20u,4u},items,2u,stack,3u));
    CHARADE_CHECK_EQ(50u,nodes[1].rect.w);
    CHARADE_CHECK_EQ(50u,nodes[2].rect.w);
    nodes[1].width = nodes[2].width = 10u;
    nodes[1].grow = nodes[2].grow = 0.0;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,3u,(charade_rect){0u,0u,40u,4u},items,2u,stack,3u));
    CHARADE_CHECK_EQ(10u,nodes[1].rect.w);
    CHARADE_CHECK_EQ(10u,nodes[2].rect.x);
    return 0;
}

static int test_justify_modes(void)
{
    charade_flex_node nodes[4];
    charade_flex_item items[3];
    uint32_t stack[4];
    size_t i;
    init_nodes(nodes,4u);
    for (i = 1u; i < 4u; ++i) {
        charade_flex_add_child(nodes,4u,0u,(uint32_t)i);
        nodes[i].width = 10u;
    }
    nodes[0].justify = CHARADE_FLEX_JUSTIFY_END;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,4u,(charade_rect){0u,0u,100u,4u},items,3u,stack,4u));
    CHARADE_CHECK_EQ(70u,nodes[1].rect.x);
    CHARADE_CHECK_EQ(90u,nodes[3].rect.x);
    nodes[0].justify = CHARADE_FLEX_JUSTIFY_CENTER;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,4u,(charade_rect){0u,0u,100u,4u},items,3u,stack,4u));
    CHARADE_CHECK_EQ(35u,nodes[1].rect.x);
    CHARADE_CHECK_EQ(55u,nodes[3].rect.x);
    nodes[0].justify = CHARADE_FLEX_JUSTIFY_SPACE_BETWEEN;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,4u,(charade_rect){0u,0u,100u,4u},items,3u,stack,4u));
    CHARADE_CHECK_EQ(0u,nodes[1].rect.x);
    CHARADE_CHECK_EQ(45u,nodes[2].rect.x);
    CHARADE_CHECK_EQ(90u,nodes[3].rect.x);
    nodes[0].justify = CHARADE_FLEX_JUSTIFY_SPACE_AROUND;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,4u,(charade_rect){0u,0u,100u,4u},items,3u,stack,4u));
    CHARADE_CHECK_EQ(11u,nodes[1].rect.x);
    CHARADE_CHECK_EQ(45u,nodes[2].rect.x);
    CHARADE_CHECK_EQ(78u,nodes[3].rect.x);
    nodes[0].justify = CHARADE_FLEX_JUSTIFY_SPACE_EVENLY;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,4u,(charade_rect){0u,0u,100u,4u},items,3u,stack,4u));
    CHARADE_CHECK_EQ(17u,nodes[1].rect.x);
    CHARADE_CHECK_EQ(45u,nodes[2].rect.x);
    CHARADE_CHECK_EQ(72u,nodes[3].rect.x);
    return 0;
}

static int test_cross_alignment_and_stretch(void)
{
    charade_flex_node nodes[4];
    charade_flex_item items[3];
    uint32_t stack[4];
    size_t i;
    init_nodes(nodes,4u);
    for (i = 1u; i < 4u; ++i) {
        charade_flex_add_child(nodes,4u,0u,(uint32_t)i);
        nodes[i].width = 10u;
    }
    nodes[1].height = 4u;
    nodes[1].align_self = CHARADE_FLEX_ALIGN_CENTER;
    nodes[2].height = 6u;
    nodes[2].align_self = CHARADE_FLEX_ALIGN_END;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,4u,(charade_rect){0u,0u,40u,20u},items,3u,stack,4u));
    CHARADE_CHECK_EQ(8u,nodes[1].rect.y);
    CHARADE_CHECK_EQ(14u,nodes[2].rect.y);
    CHARADE_CHECK_EQ(20u,nodes[3].rect.h);
    nodes[3].max_height = 7u;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,4u,(charade_rect){0u,0u,40u,20u},items,3u,stack,4u));
    CHARADE_CHECK_EQ(7u,nodes[3].rect.h);
    return 0;
}

static int test_column_padding_margins_and_gap(void)
{
    charade_flex_node nodes[3];
    charade_flex_item items[2];
    uint32_t stack[3];
    init_nodes(nodes,3u);
    nodes[0].direction = CHARADE_FLEX_COLUMN;
    nodes[0].padding[0] = 2u; nodes[0].padding[1] = 3u;
    nodes[0].padding[2] = 4u; nodes[0].padding[3] = 5u;
    nodes[0].gap = 2u;
    charade_flex_add_child(nodes,3u,0u,1u);
    charade_flex_add_child(nodes,3u,0u,2u);
    nodes[1].width = 3u; nodes[1].height = 5u;
    nodes[2].width = 4u; nodes[2].height = 6u;
    nodes[1].margin[0] = 1u; nodes[1].margin[2] = 2u;
    nodes[2].margin[0] = 3u; nodes[2].margin[2] = 4u;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,3u,(charade_rect){5u,7u,20u,30u},items,2u,stack,3u));
    CHARADE_CHECK_EQ(10u,nodes[1].rect.x);
    CHARADE_CHECK_EQ(10u,nodes[1].rect.y);
    CHARADE_CHECK_EQ(5u,nodes[1].rect.h);
    CHARADE_CHECK_EQ(22u,nodes[2].rect.y);
    CHARADE_CHECK_EQ(6u,nodes[2].rect.h);
    return 0;
}

static int test_nested_layout_and_absolute_children(void)
{
    charade_flex_node nodes[4];
    charade_flex_item items[2];
    uint32_t stack[4];
    init_nodes(nodes,4u);
    charade_flex_add_child(nodes,4u,0u,1u);
    charade_flex_add_child(nodes,4u,1u,2u);
    charade_flex_add_child(nodes,4u,0u,3u);
    nodes[0].padding[0] = nodes[0].padding[1] = 2u;
    nodes[0].padding[2] = nodes[0].padding[3] = 2u;
    nodes[1].grow = 1.0;
    nodes[2].width = 7u;
    nodes[2].height = 3u;
    nodes[3].absolute = true;
    nodes[3].left = -10;
    nodes[3].top = 3;
    nodes[3].width = 5u;
    nodes[3].height = 7u;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,4u,(charade_rect){0u,0u,50u,30u},items,2u,stack,4u));
    CHARADE_CHECK_EQ(2u,nodes[1].rect.x);
    CHARADE_CHECK_EQ(2u,nodes[1].rect.y);
    CHARADE_CHECK_EQ(26u,nodes[1].rect.h);
    CHARADE_CHECK_EQ(2u,nodes[2].rect.x);
    CHARADE_CHECK_EQ(7u,nodes[2].rect.w);
    CHARADE_CHECK_EQ(0u,nodes[3].rect.x);
    CHARADE_CHECK_EQ(5u,nodes[3].rect.y);
    CHARADE_CHECK_EQ(5u,nodes[3].rect.w);
    return 0;
}

static int test_text_measurement_and_absolute_available_axes(void)
{
    charade_flex_node nodes[2];
    charade_flex_item items[1];
    uint32_t stack[2];
    charade_str text = {"ab\n界c\n",8u};
    init_nodes(nodes,2u);
    charade_flex_add_child(nodes,2u,0u,1u);
    nodes[1].measure = charade_flex_measure_text;
    nodes[1].measure_ctx = &text;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,2u,(charade_rect){0u,0u,4u,2u},items,1u,stack,2u));
    CHARADE_CHECK_EQ(3u,nodes[1].rect.w);
    CHARADE_CHECK_EQ(2u,nodes[1].rect.h);
    text = (charade_str){"abcdef",6u};
    nodes[0].direction = CHARADE_FLEX_COLUMN;
    nodes[1].absolute = true;
    CHARADE_CHECK_EQ(CHARADE_OK,layout(nodes,2u,(charade_rect){0u,0u,10u,3u},items,1u,stack,2u));
    CHARADE_CHECK_EQ(6u,nodes[1].rect.w);
    CHARADE_CHECK_EQ(1u,nodes[1].rect.h);
    return 0;
}

static int test_layout_errors_cycles_and_extreme_coordinates(void)
{
    charade_flex_node nodes[3];
    charade_flex_item items[2];
    uint32_t stack[3];
    init_nodes(nodes,3u);
    charade_flex_add_child(nodes,3u,0u,1u);
    nodes[1].grow = NAN;
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,layout(nodes,3u,(charade_rect){0u,0u,10u,10u},items,2u,stack,3u));
    nodes[1].grow = 0.0;
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,layout(nodes,3u,(charade_rect){0u,0u,10u,10u},items,0u,stack,3u));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,layout(nodes,3u,(charade_rect){0u,0u,10u,10u},items,2u,stack,2u));
    nodes[0].first_child = 0u;
    nodes[0].parent = 0u;
    nodes[1].parent = 0u;
    CHARADE_CHECK_EQ(CHARADE_ERR_STATE,layout(nodes,3u,(charade_rect){0u,0u,10u,10u},items,2u,stack,3u));
    init_nodes(nodes,3u);
    nodes[0].max_width = 4u;
    nodes[0].min_width = 5u;
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,layout(nodes,3u,(charade_rect){0u,0u,10u,10u},items,2u,stack,3u));
    init_nodes(nodes,3u);
    nodes[0].padding[3] = 1u;
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,layout(nodes,3u,(charade_rect){UINT32_MAX,0u,1u,1u},items,2u,stack,3u));
    CHARADE_CHECK_EQ(CHARADE_ERR_BOUNDS,charade_flex_layout(nodes,3u,9u,(charade_rect){0u,0u,1u,1u},
        &(charade_flex_work){items,2u,stack,3u}));
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_node_init_and_tree_validation);
    CHARADE_RUN(test_grow_odd_width_and_max_redistribution);
    CHARADE_RUN(test_shrink_min_redistribution_and_zero_factors);
    CHARADE_RUN(test_justify_modes);
    CHARADE_RUN(test_cross_alignment_and_stretch);
    CHARADE_RUN(test_column_padding_margins_and_gap);
    CHARADE_RUN(test_nested_layout_and_absolute_children);
    CHARADE_RUN(test_text_measurement_and_absolute_available_axes);
    CHARADE_RUN(test_layout_errors_cycles_and_extreme_coordinates);
    (void)printf("flex: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
