/*
 * charade_anim.h -- allocation-free tweens, easing, and analytic springs
 * SPDX-License-Identifier: MIT
 * Include after charade.h. Define CHARADE_IMPLEMENTATION in the same single TU.
 * Link libm on platforms that require it.
 */
#ifndef CHARADE_ANIM_H_INCLUDED
#define CHARADE_ANIM_H_INCLUDED

#include "charade.h"
#include <math.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Stock easing curves. All accept and return normalized progress. */
typedef enum charade_easing {
    CHARADE_EASE_LINEAR = 0,
    CHARADE_EASE_QUAD_IN,
    CHARADE_EASE_QUAD_OUT,
    CHARADE_EASE_QUAD_IN_OUT,
    CHARADE_EASE_CUBIC_IN_OUT,
    CHARADE_EASE_SINE_IN_OUT,
    CHARADE_EASE_EXPO_IN_OUT,
    CHARADE_EASE_CIRC_IN_OUT,
    CHARADE_EASE_BACK_IN_OUT,
    CHARADE_EASE_ELASTIC_IN_OUT,
    CHARADE_EASE_BOUNCE_OUT
} charade_easing;

/** A finite-duration scalar interpolation. */
typedef struct charade_tween {
    double from, to;
    double duration_ms, elapsed_ms;
    uint8_t easing;
    bool done;
} charade_tween;

/** A damped harmonic oscillator with an exact, frame-rate-independent step. */
typedef struct charade_spring {
    double value, velocity, target;
    double frequency_hz, damping_ratio;
} charade_spring;

typedef enum charade_motion_kind {
    CHARADE_MOTION_NONE = 0,
    CHARADE_MOTION_TWEEN,
    CHARADE_MOTION_SPRING
} charade_motion_kind;

/** One animator slot. Replace an equal nonzero id to retarget it. */
typedef struct charade_motion {
    uint64_t id;
    uint8_t kind;
    bool active, done;
    union {
        charade_tween tween;
        charade_spring spring;
    } as;
} charade_motion;

/** Fixed-capacity animator; items remains caller-owned. */
typedef struct charade_animator {
    _Alignas(64) unsigned char alignment_cookie;
    charade_motion *items;
    size_t cap;
} charade_animator;

/** Linear interpolation without clamping t. */
double charade_lerp(double a, double b, double t);
/** Apply an easing curve; t is clamped to [0,1]. Invalid kinds use linear. */
double charade_ease_apply(charade_easing easing, double t);

/** Initialize a tween. Duration zero completes on the first value query. */
charade_status charade_tween_init(charade_tween *tween, double from, double to,
                              double duration_ms, charade_easing easing);
/** Advance by nonnegative milliseconds and return the current scalar value. */
double charade_tween_step(charade_tween *tween, double dt_ms);
/** Seek to an absolute time, clamped to the duration, and return the value. */
double charade_tween_seek(charade_tween *tween, double elapsed_ms);
/** Return the current value without advancing time. */
double charade_tween_value(const charade_tween *tween);

/** Initialize a spring at rest. frequency_hz must be positive; damping >= 0. */
charade_status charade_spring_init(charade_spring *spring, double value,
                               double frequency_hz, double damping_ratio);
/** Set a new target while preserving position and velocity. */
charade_status charade_spring_set_target(charade_spring *spring, double target);
/** Advance analytically by nonnegative milliseconds and return the position. */
double charade_spring_step(charade_spring *spring, double dt_ms);
/** Return true when position and velocity are inside the supplied tolerances. */
bool charade_spring_settled(const charade_spring *spring,
                          double position_epsilon, double velocity_epsilon);

/** Bind an animator to fixed storage and clear every slot. */
charade_status charade_animator_init(charade_animator *animator,
                                 charade_motion *items, size_t cap);
/** Start or replace a tween slot. */
charade_status charade_animator_tween(charade_animator *animator, uint64_t id,
                                  double from, double to, double duration_ms,
                                  charade_easing easing);
/** Start or replace a spring slot. */
charade_status charade_animator_spring(charade_animator *animator, uint64_t id,
                                   double value, double target,
                                   double frequency_hz, double damping_ratio);
/** Advance all active slots and return the number still active. */
size_t charade_animator_step(charade_animator *animator, double dt_ms);
/** Read a slot value. Returns CHARADE_AGAIN when id is absent or inactive. */
charade_status charade_animator_value(const charade_animator *animator, uint64_t id,
                                  double *value);
/** Cancel a slot; unknown ids are harmless. */
charade_status charade_animator_cancel(charade_animator *animator, uint64_t id);

#ifdef __cplusplus
}
#endif

#ifdef CHARADE_IMPLEMENTATION
#ifndef CHARADE_ANIM_IMPLEMENTED
#define CHARADE_ANIM_IMPLEMENTED

#include <string.h>

#define CHARADE__PI 3.14159265358979323846264338327950288

double charade_lerp(double a, double b, double t)
{
    return a + (b - a) * t;
}

static double charade__bounce(double t)
{
    const double n1 = 7.5625;
    const double d1 = 2.75;
    if (t < 1.0 / d1) return n1 * t * t;
    if (t < 2.0 / d1) {
        t -= 1.5 / d1;
        return n1 * t * t + 0.75;
    }
    if (t < 2.5 / d1) {
        t -= 2.25 / d1;
        return n1 * t * t + 0.9375;
    }
    t -= 2.625 / d1;
    return n1 * t * t + 0.984375;
}

double charade_ease_apply(charade_easing easing, double t)
{
    if (isnan(t)) return 0.0;
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    switch (easing) {
    case CHARADE_EASE_LINEAR: return t;
    case CHARADE_EASE_QUAD_IN: return t * t;
    case CHARADE_EASE_QUAD_OUT: return 1.0 - (1.0 - t) * (1.0 - t);
    case CHARADE_EASE_QUAD_IN_OUT:
        return t < 0.5 ? 2.0 * t * t : 1.0 - 2.0 * (1.0 - t) * (1.0 - t);
    case CHARADE_EASE_CUBIC_IN_OUT:
        return t < 0.5 ? 4.0 * t * t * t : 1.0 - 4.0 * (1.0 - t) * (1.0 - t) * (1.0 - t);
    case CHARADE_EASE_SINE_IN_OUT: return 0.5 - 0.5 * cos(CHARADE__PI * t);
    case CHARADE_EASE_EXPO_IN_OUT:
        if (t < 0.5) return 0.5 * pow(2.0, 20.0 * t - 10.0);
        return 1.0 - 0.5 * pow(2.0, 10.0 - 20.0 * t);
    case CHARADE_EASE_CIRC_IN_OUT:
        if (t < 0.5) return 0.5 * (1.0 - sqrt(1.0 - 4.0 * t * t));
        t = 2.0 - 2.0 * t;
        return 0.5 * (1.0 + sqrt(1.0 - t * t));
    case CHARADE_EASE_BACK_IN_OUT: {
        const double c = 1.70158 * 1.525;
        if (t < 0.5) {
            double u = 2.0 * t;
            return 0.5 * u * u * ((c + 1.0) * u - c);
        }
        t = 2.0 * t - 2.0;
        return 0.5 * (t * t * ((c + 1.0) * t + c) + 2.0);
    }
    case CHARADE_EASE_ELASTIC_IN_OUT: {
        const double c = 2.0 * CHARADE__PI / 4.5;
        if (t < 0.5) return -0.5 * pow(2.0, 20.0 * t - 10.0) * sin((20.0 * t - 11.125) * c);
        return 0.5 * pow(2.0, -20.0 * t + 10.0) * sin((20.0 * t - 11.125) * c) + 1.0;
    }
    case CHARADE_EASE_BOUNCE_OUT: return charade__bounce(t);
    default: return t;
    }
}

charade_status charade_tween_init(charade_tween *tween, double from, double to,
                              double duration_ms, charade_easing easing)
{
    if (tween == NULL) return CHARADE_ERR_NULL;
    if (!isfinite(from) || !isfinite(to) || !isfinite(duration_ms) || duration_ms < 0.0 ||
        (unsigned)easing > (unsigned)CHARADE_EASE_BOUNCE_OUT) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(tween,0,sizeof(*tween));
    tween->from = from;
    tween->to = to;
    tween->duration_ms = duration_ms;
    tween->easing = (uint8_t)easing;
    return CHARADE_OK;
}

double charade_tween_value(const charade_tween *tween)
{
    double t;
    if (tween == NULL) return 0.0;
    if (tween->duration_ms <= 0.0) return tween->to;
    t = tween->elapsed_ms / tween->duration_ms;
    return charade_lerp(tween->from,tween->to,charade_ease_apply((charade_easing)tween->easing,t));
}

double charade_tween_seek(charade_tween *tween, double elapsed_ms)
{
    if (tween == NULL) return 0.0;
    if (isnan(elapsed_ms) || elapsed_ms <= 0.0) elapsed_ms = 0.0;
    if (!isfinite(elapsed_ms) || elapsed_ms >= tween->duration_ms) {
        elapsed_ms = tween->duration_ms;
        tween->done = true;
    }
    tween->elapsed_ms = elapsed_ms;
    if (tween->duration_ms == 0.0) tween->done = true;
    return charade_tween_value(tween);
}

double charade_tween_step(charade_tween *tween, double dt_ms)
{
    if (tween == NULL) return 0.0;
    if (isnan(dt_ms) || dt_ms < 0.0) dt_ms = 0.0;
    if (isfinite(dt_ms)) return charade_tween_seek(tween,tween->elapsed_ms + dt_ms);
    return charade_tween_seek(tween,dt_ms);
}

charade_status charade_spring_init(charade_spring *spring, double value,
                               double frequency_hz, double damping_ratio)
{
    if (spring == NULL) return CHARADE_ERR_NULL;
    if (!isfinite(value) || !isfinite(frequency_hz) || !isfinite(damping_ratio) ||
        frequency_hz <= 0.0 || damping_ratio < 0.0) return CHARADE_ERR_INVALID_ARGUMENT;
    memset(spring,0,sizeof(*spring));
    spring->value = value;
    spring->target = value;
    spring->frequency_hz = frequency_hz;
    spring->damping_ratio = damping_ratio;
    return CHARADE_OK;
}

charade_status charade_spring_set_target(charade_spring *spring, double target)
{
    if (spring == NULL) return CHARADE_ERR_NULL;
    if (!isfinite(target)) return CHARADE_ERR_INVALID_ARGUMENT;
    spring->target = target;
    return CHARADE_OK;
}

double charade_spring_step(charade_spring *spring, double dt_ms)
{
    double t, w, a, x, v;
    if (spring == NULL) return 0.0;
    if (isnan(dt_ms) || dt_ms <= 0.0) return spring->value;
    if (!isfinite(dt_ms)) {
        spring->value = spring->target;
        spring->velocity = 0.0;
        return spring->value;
    }
    t = dt_ms * 0.001;
    w = 2.0 * CHARADE__PI * spring->frequency_hz;
    a = spring->damping_ratio * w;
    x = spring->value - spring->target;
    v = spring->velocity;
    if (spring->damping_ratio < 1.0) {
        double wd = w * sqrt(1.0 - spring->damping_ratio * spring->damping_ratio);
        double e = exp(-a * t);
        double b = (v + a * x) / wd;
        double cs = cos(wd * t), sn = sin(wd * t);
        spring->value = spring->target + e * (x * cs + b * sn);
        spring->velocity = e * ((b * wd - a * x) * cs - (x * wd + a * b) * sn);
    } else if (spring->damping_ratio == 1.0) {
        double e = exp(-a * t);
        double b = v + a * x;
        spring->value = spring->target + e * (x + b * t);
        spring->velocity = e * (b - a * (x + b * t));
    } else {
        double wd = sqrt(a * a - w * w);
        double r1 = -a + wd, r2 = -a - wd;
        double c1 = (v - r2 * x) / (r1 - r2);
        double c2 = x - c1;
        double e1 = exp(r1 * t), e2 = exp(r2 * t);
        spring->value = spring->target + c1 * e1 + c2 * e2;
        spring->velocity = c1 * r1 * e1 + c2 * r2 * e2;
    }
    return spring->value;
}

bool charade_spring_settled(const charade_spring *spring,
                          double position_epsilon, double velocity_epsilon)
{
    if (spring == NULL || position_epsilon < 0.0 || velocity_epsilon < 0.0) return false;
    return fabs(spring->value - spring->target) <= position_epsilon &&
           fabs(spring->velocity) <= velocity_epsilon;
}

charade_status charade_animator_init(charade_animator *animator,
                                 charade_motion *items, size_t cap)
{
    if (animator == NULL || (items == NULL && cap != 0u)) return CHARADE_ERR_NULL;
    animator->items = items;
    animator->cap = cap;
    if (cap != 0u) memset(items,0,cap * sizeof(*items));
    return CHARADE_OK;
}

static charade_motion *charade__motion_slot(charade_animator *animator, uint64_t id)
{
    size_t i, free_slot = animator->cap;
    for (i = 0u; i < animator->cap; ++i) {
        if (animator->items[i].active && animator->items[i].id == id) return &animator->items[i];
        if (!animator->items[i].active && free_slot == animator->cap) free_slot = i;
    }
    return free_slot == animator->cap ? NULL : &animator->items[free_slot];
}

charade_status charade_animator_tween(charade_animator *animator, uint64_t id,
                                  double from, double to, double duration_ms,
                                  charade_easing easing)
{
    charade_motion *slot;
    charade_tween tween;
    charade_status status;
    if (animator == NULL) return CHARADE_ERR_NULL;
    if (id == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    status = charade_tween_init(&tween,from,to,duration_ms,easing);
    if (status != CHARADE_OK) return status;
    slot = charade__motion_slot(animator,id);
    if (slot == NULL) return CHARADE_ERR_CAPACITY;
    memset(slot,0,sizeof(*slot));
    slot->id = id;
    slot->kind = CHARADE_MOTION_TWEEN;
    slot->active = true;
    slot->as.tween = tween;
    return CHARADE_OK;
}

charade_status charade_animator_spring(charade_animator *animator, uint64_t id,
                                   double value, double target,
                                   double frequency_hz, double damping_ratio)
{
    charade_motion *slot;
    charade_spring spring;
    charade_status status;
    if (animator == NULL) return CHARADE_ERR_NULL;
    if (id == 0u) return CHARADE_ERR_INVALID_ARGUMENT;
    status = charade_spring_init(&spring,value,frequency_hz,damping_ratio);
    if (status != CHARADE_OK) return status;
    status = charade_spring_set_target(&spring,target);
    if (status != CHARADE_OK) return status;
    slot = charade__motion_slot(animator,id);
    if (slot == NULL) return CHARADE_ERR_CAPACITY;
    memset(slot,0,sizeof(*slot));
    slot->id = id;
    slot->kind = CHARADE_MOTION_SPRING;
    slot->active = true;
    slot->as.spring = spring;
    return CHARADE_OK;
}

size_t charade_animator_step(charade_animator *animator, double dt_ms)
{
    size_t i, active = 0u;
    if (animator == NULL) return 0u;
    for (i = 0u; i < animator->cap; ++i) {
        charade_motion *slot = &animator->items[i];
        if (!slot->active) continue;
        if (slot->kind == CHARADE_MOTION_TWEEN) {
            (void)charade_tween_step(&slot->as.tween,dt_ms);
            slot->done = slot->as.tween.done;
            if (slot->done) slot->active = false;
        } else if (slot->kind == CHARADE_MOTION_SPRING) {
            (void)charade_spring_step(&slot->as.spring,dt_ms);
            slot->done = charade_spring_settled(&slot->as.spring,0.0001,0.0001);
            if (slot->done) {
                slot->as.spring.value = slot->as.spring.target;
                slot->as.spring.velocity = 0.0;
                slot->active = false;
            }
        } else {
            slot->active = false;
        }
        if (slot->active) ++active;
    }
    return active;
}

charade_status charade_animator_value(const charade_animator *animator, uint64_t id,
                                  double *value)
{
    size_t i;
    if (animator == NULL || value == NULL) return CHARADE_ERR_NULL;
    for (i = 0u; i < animator->cap; ++i) {
        const charade_motion *slot = &animator->items[i];
        if (slot->active && slot->id == id) {
            *value = slot->kind == CHARADE_MOTION_TWEEN ? charade_tween_value(&slot->as.tween)
                                                       : slot->as.spring.value;
            return CHARADE_OK;
        }
    }
    return CHARADE_AGAIN;
}

charade_status charade_animator_cancel(charade_animator *animator, uint64_t id)
{
    size_t i;
    if (animator == NULL) return CHARADE_ERR_NULL;
    for (i = 0u; i < animator->cap; ++i) {
        if (animator->items[i].active && animator->items[i].id == id) {
            animator->items[i].active = false;
            animator->items[i].done = true;
            return CHARADE_OK;
        }
    }
    return CHARADE_OK;
}

#endif
#endif
#endif
