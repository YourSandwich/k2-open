/* cfs0 app: the MT6826 measuring wheel, a 15-bit angle unwrapped into turns (cfs_feed.decode.md, measuring wheel). */
#include "app.h"

float wheel_mm(void)
{
    return g_wheel.value * 0x1.9d79a6p-11f;
}

int32_t encoder_angle(struct encoder *e)
{
    int32_t raw;

    e->prev = e->pos;
    raw = e->raw;
    if (e->dir < 0)
        raw = (int32_t)((uint32_t)e->full - (uint32_t)raw);
    e->pos = raw;
    return raw;
}

int32_t encoder_unwrap(struct encoder *e)
{
    int32_t pos = e->pos;
    int32_t step = (int32_t)((uint32_t)pos - (uint32_t)e->prev);
    int32_t half = e->full >> 1;
    uint32_t turns = (uint32_t)e->turns;

    if (-half > step)
        e->turns = (int32_t)++turns;
    else if (step > half)
        e->turns = (int32_t)--turns;
    e->total = (int32_t)((e->single ? 0u : 1u) * (turns * (uint32_t)e->full) + (uint32_t)pos);
    return e->total;
}

void encoder_init(struct encoder *e)
{
    e->init = encoder_init;
    e->setup = encoder_setup;
    e->dir = 1;
    e->bits = 15;
    e->full = 32768;
    e->single = 0;
    e->simulated = 0;
    e->sim_step = -1.0f;
}
