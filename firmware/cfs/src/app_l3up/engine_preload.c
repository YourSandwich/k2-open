/* cfs0 app: the preload engine's tag per slot, its text and high part, the pretension's three tries, and
 * preload_slot_watch's insert, pullout and finish steps on the control block (cfs_feed.decode.md, "4. Preload engine"). */
#include "app_l3up.h"

#define SLOT_OUTPUT_SAVE 0xff
#define PRETENSION_TRIES 3
#define ACTION_NONE 0
#define ACTION_INSERT 1
#define ACTION_PULLOUT 2
#define ACTION_LOADED 3

void engine_tag_text_set(uint8_t slot, const struct tag_text *text)
{
    if (text)
        __aeabi_memcpy(&g_engine.tag[slot], text, sizeof *text);
}

static int slot_tag_shown(uint8_t slot)
{
    return engine_material(slot) && tag_month_known(slot) && !engine_fila_unread(slot);
}

const struct tag_text *engine_tag_text(uint8_t slot)
{
    return slot_tag_shown(slot) ? &g_engine.tag[slot] : NULL;
}

const struct tag_high *engine_tag_high(uint8_t slot)
{
    return slot_tag_shown(slot) ? &g_engine.high[slot] : NULL;
}

void pretension_run(uint8_t slot)
{
    for (uint8_t n = 0; n < PRETENSION_TRIES; n++) {
        if (slot_output_set(slot, 0, SLOT_OUTPUT_SAVE) != 0)
            return;
        if (pretension_reverse_wait(slot)) {
            rt_kprintf("\033[31m[E/preloading] ");
            rt_kprintf("pretension hub insert fil detect timeout");
            rt_kprintf("\033[0m\n");
        }
        slot_output_restore(slot);
        if (slot_output_set(slot, 1, SLOT_OUTPUT_SAVE) != 0)
            return;
        if (pretension_forward_wait(slot)) {
            rt_kprintf("\033[31m[E/preloading] ");
            rt_kprintf("pretension hub pullout fil detect timeout");
            rt_kprintf("\033[0m\n");
        }
        slot_output_restore(slot);
    }
}

void slot_inserted(uint8_t slot)
{
    g_control.inserted[slot] = 1;
    if (g_control.forced[slot]) {
        g_control.action[slot] = ACTION_NONE;
        return;
    }
    g_control.action[slot] = ACTION_INSERT;
    g_control.report = 1;
    rt_kprintf("\033[0m[D/preloading] ");
    rt_kprintf("%d realtime insert", slot);
    rt_kprintf("\033[0m\n");
}

void slot_pulled_out(uint8_t slot)
{
    g_control.inserted[slot] = 0;
    g_control.action[slot] = ACTION_PULLOUT;
    g_control.report = 1;
    rt_kprintf("\033[0m[D/preloading] ");
    rt_kprintf("%d realtime pullout", slot);
    rt_kprintf("\033[0m\n");
}

void slot_preload_done(uint8_t slot)
{
    if (g_control.forced[slot]) {
        g_control.action[slot] = ACTION_NONE;
        g_control.forced[slot] = 0;
        return;
    }
    g_control.action[slot] = g_control.inserted[slot] == 1 ? ACTION_LOADED : ACTION_PULLOUT;
    g_control.report = 1;
    rt_kprintf("\033[0m[D/preloading] ");
    rt_kprintf("%d finish action", slot);
    rt_kprintf("\033[0m\n");
}
