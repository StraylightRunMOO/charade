#include "charade_anim.h"
#include "minitest.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int close_enough(double a, double b, double epsilon)
{
    return fabs(a-b) <= epsilon;
}

static int test_lerp_and_every_easing_curve(void)
{
    int easing;
    CHARADE_CHECK(close_enough(charade_lerp(2.0,4.0,0.25),2.5,1e-12));
    CHARADE_CHECK(close_enough(charade_lerp(2.0,4.0,1.5),5.0,1e-12));
    for (easing = CHARADE_EASE_LINEAR; easing <= CHARADE_EASE_BOUNCE_OUT; ++easing) {
        double t;
        CHARADE_CHECK(close_enough(charade_ease_apply((charade_easing)easing,0.0),0.0,1e-12));
        CHARADE_CHECK(close_enough(charade_ease_apply((charade_easing)easing,1.0),1.0,1e-12));
        for (t = 0.01; t < 1.0; t += 0.01) {
            double value = charade_ease_apply((charade_easing)easing,t);
            CHARADE_CHECK(isfinite(value));
        }
    }
    CHARADE_CHECK_EQ(0.0,charade_ease_apply(CHARADE_EASE_LINEAR,NAN));
    CHARADE_CHECK(close_enough(charade_ease_apply((charade_easing)99,0.25),0.25,1e-12));
    CHARADE_CHECK(close_enough(charade_ease_apply(CHARADE_EASE_QUAD_IN,0.5),0.25,1e-12));
    CHARADE_CHECK(close_enough(charade_ease_apply(CHARADE_EASE_QUAD_OUT,0.5),0.75,1e-12));
    return 0;
}

static int test_tween_seek_step_and_validation(void)
{
    charade_tween tween;
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_tween_init(NULL,0.0,1.0,1.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_tween_init(&tween,0.0,1.0,-1.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_tween_init(&tween,NAN,1.0,1.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_tween_init(&tween,0.0,1.0,1.0,(charade_easing)99));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_tween_init(&tween,10.0,20.0,100.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK(close_enough(charade_tween_value(&tween),10.0,1e-12));
    CHARADE_CHECK(close_enough(charade_tween_seek(&tween,25.0),12.5,1e-12));
    CHARADE_CHECK(close_enough(charade_tween_step(&tween,25.0),15.0,1e-12));
    CHARADE_CHECK(close_enough(charade_tween_step(&tween,INFINITY),20.0,1e-12));
    CHARADE_CHECK(tween.done);
    CHARADE_CHECK(close_enough(charade_tween_seek(&tween,-10.0),10.0,1e-12));
    CHARADE_CHECK(close_enough(charade_tween_seek(&tween,NAN),10.0,1e-12));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_tween_init(&tween,1.0,3.0,0.0,CHARADE_EASE_BOUNCE_OUT));
    CHARADE_CHECK(close_enough(charade_tween_value(&tween),3.0,1e-12));
    CHARADE_CHECK(close_enough(charade_tween_step(&tween,0.0),3.0,1e-12));
    CHARADE_CHECK(tween.done);
    return 0;
}

static int test_analytic_spring_regimes_and_partitioning(void)
{
    const double ratios[] = {0.35,1.0,2.0};
    size_t i;
    for (i = 0u; i < 3u; ++i) {
        charade_spring spring;
        unsigned step;
        CHARADE_CHECK_EQ(CHARADE_OK,charade_spring_init(&spring,0.0,2.0,ratios[i]));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_spring_set_target(&spring,10.0));
        for (step = 0u; step < 4000u && !charade_spring_settled(&spring,1e-5,1e-5); ++step) {
            (void)charade_spring_step(&spring,4.0);
        }
        CHARADE_CHECK(charade_spring_settled(&spring,1e-4,1e-4));
        CHARADE_CHECK(isfinite(spring.value) && isfinite(spring.velocity));
    }
    {
        charade_spring a,b;
        double target;
        charade_spring_init(&a,1.0,1.7,0.4);
        charade_spring_init(&b,1.0,1.7,0.4);
        charade_spring_set_target(&a,8.0);
        charade_spring_set_target(&b,8.0);
        a.velocity = b.velocity = 2.0;
        target = charade_spring_step(&a,40.0);
        (void)charade_spring_step(&b,17.0);
        (void)charade_spring_step(&b,23.0);
        CHARADE_CHECK(close_enough(target,b.value,1e-10));
        CHARADE_CHECK(close_enough(a.velocity,b.velocity,1e-10));
        CHARADE_CHECK(close_enough(charade_spring_step(&a,NAN),a.value,1e-12));
        CHARADE_CHECK(close_enough(charade_spring_step(&a,INFINITY),8.0,1e-12));
        CHARADE_CHECK_EQ(0.0,a.velocity);
    }
    CHARADE_CHECK_EQ(CHARADE_ERR_NULL,charade_spring_init(NULL,0.0,1.0,1.0));
    {
        charade_spring spring;
        CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_spring_init(&spring,0.0,0.0,1.0));
        CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_spring_init(&spring,0.0,1.0,-1.0));
        CHARADE_CHECK_EQ(CHARADE_OK,charade_spring_init(&spring,0.0,1.0,1.0));
        CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_spring_set_target(&spring,INFINITY));
        CHARADE_CHECK(!charade_spring_settled(&spring,-1.0,1.0));
    }
    return 0;
}

static int test_animator_capacity_retarget_completion_and_cancel(void)
{
    charade_motion slots[2];
    charade_animator animator;
    double value = 0.0;
    CHARADE_CHECK_EQ(64u,_Alignof(charade_animator));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_init(&animator,slots,2u));
    CHARADE_CHECK_EQ(CHARADE_ERR_INVALID_ARGUMENT,charade_animator_tween(&animator,0u,0.0,1.0,1.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_tween(&animator,7u,0.0,10.0,100.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_spring(&animator,8u,0.0,5.0,2.0,1.0));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_animator_tween(&animator,9u,0.0,1.0,1.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(2u,charade_animator_step(&animator,50.0));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_value(&animator,7u,&value));
    CHARADE_CHECK(close_enough(value,5.0,1e-12));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_tween(&animator,7u,5.0,15.0,100.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_cancel(&animator,8u));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_animator_value(&animator,8u,&value));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_spring(&animator,8u,1.0,2.0,2.0,1.0));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_cancel(&animator,999u));
    CHARADE_CHECK_EQ(1u,charade_animator_step(&animator,100.0));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_animator_value(&animator,7u,&value));
    CHARADE_CHECK(slots[0].done && !slots[0].active);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_tween(&animator,7u,0.0,1.0,0.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_value(&animator,7u,&value));
    CHARADE_CHECK(close_enough(value,1.0,1e-12));
    CHARADE_CHECK_EQ(1u,charade_animator_step(&animator,0.0));
    return 0;
}

static int test_animator_empty_and_null(void)
{
    charade_animator animator;
    double value;
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_init(&animator,NULL,0u));
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,charade_animator_tween(&animator,1u,0.0,1.0,1.0,CHARADE_EASE_LINEAR));
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_animator_value(&animator,1u,&value));
    CHARADE_CHECK_EQ(CHARADE_OK,charade_animator_cancel(&animator,1u));
    CHARADE_CHECK_EQ(0u,charade_animator_step(NULL,1.0));
    CHARADE_CHECK_EQ(0.0,charade_tween_value(NULL));
    CHARADE_CHECK_EQ(0.0,charade_spring_step(NULL,1.0));
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_lerp_and_every_easing_curve);
    CHARADE_RUN(test_tween_seek_step_and_validation);
    CHARADE_RUN(test_analytic_spring_regimes_and_partitioning);
    CHARADE_RUN(test_animator_capacity_retarget_completion_and_cancel);
    CHARADE_RUN(test_animator_empty_and_null);
    (void)printf("anim: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
