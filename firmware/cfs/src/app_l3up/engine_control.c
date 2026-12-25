/* cfs0 app: the preload engine's forced start and preload close on the control block (cfs_feed.decode.md), and the
 * check of a slot's tag record's first byte. */
#include "app_l3up.h"

#define PRELOAD_CLOSE 0

void preload_mode_force(uint8_t slot, uint8_t mode)
{
    if (!engine_busy()) {
        g_engine.state = STATE_START;
        g_control.forced_slot = slot;
    }
    g_control.saved_mode = g_control.mode;
    g_control.mode = mode;
}

void preload_close(void)
{
    if (!engine_busy())
        g_engine.state = STATE_IDLE;
    g_control.mode = PRELOAD_CLOSE;
}

uint8_t tag_month_known(uint8_t slot)
{
    char c = g_engine.tag[slot].month[0];
    uint8_t known = (c >= '1' && c <= '9') || (c >= 'a' && c <= 'c') || (c >= 'A' && c <= 'C');

    return engine_material(slot) ? known : 0;
}
