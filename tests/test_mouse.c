#include "charade_mouse.h"
#include "minitest.h"
#include <stdlib.h>
#include <string.h>

static charade_msg mouse(int32_t x, int32_t y, uint8_t kind, uint8_t button)
{
    charade_msg msg;
    memset(&msg,0,sizeof(msg));
    msg.type = CHARADE_MSG_MOUSE;
    msg.as.mouse.x = x;
    msg.as.mouse.y = y;
    msg.as.mouse.kind = kind;
    msg.as.mouse.button = button;
    return msg;
}

static charade_status track(charade_mouse_tracker *tracker, charade_msg msg, uint64_t now,
                          const charade_mouse_region *regions, size_t count,
                          charade_mouse_event *events, size_t cap, size_t *written)
{
    return charade_mouse_tracker_track(tracker,&msg,now,regions,count,events,cap,written);
}

static int test_region_hit_order_and_boundaries(void)
{
    charade_mouse_region regions[3];
    uint64_t id = 0u;
    regions[0] = (charade_mouse_region){{0u,0u,4u,4u},10u,true};
    regions[1] = (charade_mouse_region){{2u,2u,4u,4u},20u,true};
    regions[2] = (charade_mouse_region){{0u,0u,8u,8u},30u,false};
    CHARADE_CHECK_EQ(CHARADE_OK,charade_mouse_hit_regions(regions,3u,2,2,&id));
    CHARADE_CHECK_EQ(20u,id);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_mouse_hit_regions(regions,3u,1,1,&id));
    CHARADE_CHECK_EQ(10u,id);
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_mouse_hit_regions(regions,3u,-1,0,&id));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_mouse_hit_regions(regions,3u,8,8,&id));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_mouse_hit_regions(NULL,0u,0,0,&id));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_mouse_hit_regions(NULL,1u,0,0,&id));
    return 0;
}

static int test_hover_move_enter_and_leave(void)
{
    charade_mouse_tracker tracker;
    charade_mouse_region region = {{2u,1u,3u,2u},55u,true};
    charade_mouse_event events[4];
    size_t n;
    CHARADE_CHECK_EQ(64u,_Alignof(charade_mouse_tracker));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_mouse_tracker_init(&tracker));
    CHARADE_CHECK_EQ(300u,tracker.double_click_ms);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(2,1,CHARADE_MOUSE_MOTION,0u),0u,&region,1u,events,4u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_ENTER,events[0].kind);
    CHARADE_CHECK_EQ(55u,events[0].region);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_MOVE,events[1].kind);
    CHARADE_CHECK_EQ(0,events[1].dx);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(4,2,CHARADE_MOUSE_MOTION,0u),1u,&region,1u,events,4u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(2,events[0].dx);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(8,2,CHARADE_MOUSE_MOTION,0u),2u,&region,1u,events,4u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_LEAVE,events[0].kind);
    CHARADE_CHECK_EQ(55u,events[0].region);
    CHARADE_CHECK_EQ(0u,events[1].region);
    return 0;
}

static int test_click_double_click_timeout_and_position(void)
{
    charade_mouse_tracker tracker;
    charade_mouse_event events[4];
    size_t n;
    charade_mouse_tracker_init(&tracker);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(3,4,CHARADE_MOUSE_PRESS,0u),100u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_PRESS,events[0].kind);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(3,4,CHARADE_MOUSE_RELEASE,0u),110u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_CLICK,events[1].kind);
    CHARADE_CHECK_EQ(1u,events[1].clicks);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(3,4,CHARADE_MOUSE_PRESS,0u),200u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(3,4,CHARADE_MOUSE_RELEASE,0u),250u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_DOUBLE_CLICK,events[1].kind);
    CHARADE_CHECK_EQ(2u,events[1].clicks);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(3,4,CHARADE_MOUSE_PRESS,0u),600u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(3,4,CHARADE_MOUSE_RELEASE,0u),601u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_CLICK,events[1].kind);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(3,4,CHARADE_MOUSE_PRESS,0u),650u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(4,4,CHARADE_MOUSE_RELEASE,0u),651u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_CLICK,events[1].kind);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(9,9,CHARADE_MOUSE_RELEASE,1u),700u,NULL,0u,events,4u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_RELEASE,events[0].kind);
    return 0;
}

static int test_drag_start_move_end_and_wheel(void)
{
    charade_mouse_tracker tracker;
    charade_mouse_event events[8];
    size_t n;
    charade_mouse_tracker_init(&tracker);
    track(&tracker,mouse(0,0,CHARADE_MOUSE_PRESS,0u),0u,NULL,0u,events,8u,&n);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(1,0,CHARADE_MOUSE_MOTION,0u),1u,NULL,0u,events,8u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_MOVE,events[0].kind);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(2,0,CHARADE_MOUSE_MOTION,0u),2u,NULL,0u,events,8u,&n));
    CHARADE_CHECK_EQ(3u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_DRAG_START,events[1].kind);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_DRAG,events[2].kind);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(4,1,CHARADE_MOUSE_MOTION,0u),3u,NULL,0u,events,8u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_DRAG,events[1].kind);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(4,1,CHARADE_MOUSE_RELEASE,0u),4u,NULL,0u,events,8u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_DRAG_END,events[1].kind);
    CHARADE_CHECK_EQ(0u,tracker.buttons);
    CHARADE_CHECK_EQ(CHARADE_OK,track(&tracker,mouse(4,1,CHARADE_MOUSE_WHEEL,1u),5u,NULL,0u,events,8u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_EVENT_WHEEL,events[0].kind);
    return 0;
}

static int test_capacity_is_transactional_and_reset_preserves_config(void)
{
    charade_mouse_tracker tracker, before;
    charade_mouse_region region = {{0u,0u,4u,4u},1u,true};
    charade_mouse_event event;
    size_t n = 99u;
    charade_mouse_tracker_init(&tracker);
    tracker.double_click_ms = 123u;
    tracker.drag_threshold = 7u;
    before = tracker;
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,track(&tracker,mouse(1,1,CHARADE_MOUSE_MOTION,0u),0u,&region,1u,&event,0u,&n));
    CHARADE_CHECK_EQ(0u,n);
    CHARADE_CHECK(memcmp(&tracker,&before,sizeof(tracker)) == 0);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_mouse_tracker_reset(&tracker));
    CHARADE_CHECK_EQ(123u,tracker.double_click_ms);
    CHARADE_CHECK_EQ(7u,tracker.drag_threshold);
    CHARADE_CHECK(!tracker.positioned && !tracker.hovering);
    return 0;
}

static int test_mouse_invalid_messages(void)
{
    charade_mouse_tracker tracker;
    charade_mouse_event events[2];
    size_t n;
    charade_msg msg;
    charade_mouse_tracker_init(&tracker);
    memset(&msg,0,sizeof(msg));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,track(&tracker,msg,0u,NULL,0u,events,2u,&n));
    msg = mouse(0,0,CHARADE_MOUSE_PRESS,4u);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,track(&tracker,msg,0u,NULL,0u,events,2u,&n));
    msg = mouse(0,0,99u,0u);
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,track(&tracker,msg,0u,NULL,0u,events,2u,&n));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_mouse_tracker_track(NULL,&msg,0u,NULL,0u,events,2u,&n));
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_mouse_tracker_reset(NULL));
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_region_hit_order_and_boundaries);
    CHARADE_RUN(test_hover_move_enter_and_leave);
    CHARADE_RUN(test_click_double_click_timeout_and_position);
    CHARADE_RUN(test_drag_start_move_end_and_wheel);
    CHARADE_RUN(test_capacity_is_transactional_and_reset_preserves_config);
    CHARADE_RUN(test_mouse_invalid_messages);
    (void)printf("mouse: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
