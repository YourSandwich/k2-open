/* cfs0 app: the preload engine's, the control block's and the box's small accessors (feed decode, preload engine). */
#include "app.h"

uint8_t engine_busy(void)
{
    return g_engine.state != STATE_IDLE;
}

void preload_mode_run(void)
{
    g_control.mode = 1;
}

void engine_halt(void)
{
    g_engine.state = STATE_HALTED;
}

void engine_reset(void)
{
    g_engine.state = STATE_IDLE;
    g_control.mode = 1;
}

uint8_t engine_in_pretension(void)
{
    return g_engine.state == STATE_PRETENSION;
}

uint8_t box_idle_untightened(void)
{
    if ((g_box.state == 0 || g_box.state == 1) && g_box.tighten == 0)
        return 1;
    return 0;
}

uint8_t engine_material(uint8_t slot)
{
    return g_engine.material[slot];
}

void engine_percent_set(uint8_t slot, uint8_t percent)
{
    if (percent == 0)
        percent = 1;
    g_engine.percent[slot] = percent;
}

void engine_tag_high_set(uint8_t slot, const struct tag_high *high)
{
    if (high)
        g_engine.high[slot] = *high;
}

void insert_queue_remove(uint8_t slot)
{
    uint8_t i;

    for (i = 0; i < 4; i++) {
        if (g_engine.insert_queue[i] == SLOT_NONE)
            return;
        if (g_engine.insert_queue[i] == slot) {
            for (; i < 3; i++)
                g_engine.insert_queue[i] = g_engine.insert_queue[i + 1];
            g_engine.insert_queue[i] = SLOT_NONE;
            return;
        }
    }
}

uint8_t slot_actions_take(uint8_t *out, uint8_t *bits)
{
    uint8_t changed = 0;

    for (uint8_t s = 0; s < 4; s++) {
        switch (g_control.action[s]) {
        case 0:
            out[s] = 0;
            break;
        case 1:
            if (!(*bits & 1u << s)) {
                *bits |= 1u << s;
                out[s] = 1;
                changed = 1;
            }
            break;
        case 2:
            if (*bits & 1u << s) {
                *bits &= ~(1u << s);
                out[s] = 2;
                changed = 1;
            }
            break;
        case 3:
            *bits |= 1u << s;
            out[s] = 3;
            changed = 1;
            break;
        default:
            break;
        }
        g_control.action[s] = 0;
    }
    return changed;
}
