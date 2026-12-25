/* cfs0 app: what the preload engine reports per slot: its hub input, tag record or a state word, percent and unread
 * filament; the preload watch that turns a slot's debounced filament pin into an insert or a pullout, and the engine's
 * init, which seeds the debouncers, frees the insert queue and starts the watch as the periodic timer "presd". */
#include "app_l3up.h"

#define PERCENT_REPORT_CMD 3
#define PRETENSION_TIMEOUT_MS 10000
#define MATERIAL_DEBOUNCE_LIMIT 6
#define HUB_DEBOUNCE_LIMIT 0x80
#define RT_OBJECT_CLASS_TIMER 10
#define RT_TIMER_PERIODIC_SOFT 6
#define PRESD_PERIOD_MS 20

uint8_t hub_input_read(uint8_t i)
{
    return (uint8_t)rt_pin_read(g_input_pins[INPUT_HUB_FIRST + i]);
}

uint8_t hub_pin_low(uint8_t slot)
{
    return hub_input_read(slot) == 0;
}

uint8_t engine_percent_get(uint8_t slot)
{
    if (engine_material(slot))
        return g_engine.percent[slot];
    return 0;
}

uint8_t engine_fila_unread(uint8_t slot)
{
    if (engine_material(slot))
        return fila_unread(slot);
    return 0;
}

int slot_tag_text(uint8_t *out, uint8_t slot)
{
    if (engine_busy() && g_engine.slot == slot) {
        __aeabi_memcpy(out, "busy", 4);
        return 4;
    }
    const struct tag_text *text = engine_tag_text(slot);
    if (text != NULL) {
        __aeabi_memcpy(out, text, sizeof *text);
        return sizeof *text;
    }
    if (slot_level_wait(slot, 0)) {
        __aeabi_memcpy(out, "none", 4);
        return 4;
    }
    __aeabi_memcpy(out, "unknown", 7);
    return 7;
}

void slot_percent_report(uint8_t mask)
{
    uint8_t percent[CFS_SLOTS];

    for (int i = 0; i < CFS_SLOTS; i++) {
        percent[i] = PERCENT_UNKNOWN;
        if (!(mask & (1u << i)))
            continue;
        if (engine_busy() && g_engine.slot == i)
            continue;
        if (slot_level_wait((uint8_t)i, 0))
            percent[i] = 0;
        else if (engine_tag_text((uint8_t)i) != NULL)
            percent[i] = engine_percent_get((uint8_t)i);
        else
            percent[i] = PERCENT_UNKNOWN;
    }
    reply_frame_send(PERCENT_REPORT_CMD, 0, percent, CFS_SLOTS);
}

uint8_t slot_wait_bits(uint8_t slot)
{
    unsigned first = (unsigned)slot_level_wait(slot, 0);
    if (first == 1)
        first = (unsigned)slot_level_wait(slot, 0);
    unsigned second = (unsigned)hub_level_wait(slot, 0);
    if (second == 1)
        second = (unsigned)hub_level_wait(slot, 0);
    return (uint8_t)(second | first << 1);
}

int hub_any_pin_held_low(void)
{
    for (uint8_t i = 0; i < CFS_SLOTS; i++)
        if (hub_pin_low(i) && hub_pin_low_50ms(i))
            return 1;
    return 0;
}

int pretension_forward_wait(uint8_t slot)
{
    uint32_t deadline = rt_tick_get() + rt_tick_from_millisecond(PRETENSION_TIMEOUT_MS);
    struct debounce *debounce = &g_engine.hub_debounce[slot];

    while (debounce_step(debounce, hub_pin_low(slot)) != 0) {
        rt_thread_mdelay(1);
        if ((int32_t)(rt_tick_get() - deadline) >= 0)
            return 1;
    }
    return 0;
}

int pretension_reverse_wait(uint8_t slot)
{
    uint32_t deadline = rt_tick_get() + rt_tick_from_millisecond(PRETENSION_TIMEOUT_MS);
    struct debounce *debounce = &g_engine.hub_debounce[slot];

    while (debounce_step(debounce, hub_pin_low(slot)) == 0) {
        rt_thread_mdelay(1);
        if ((int32_t)(rt_tick_get() - deadline) >= 0)
            return 1;
    }
    return 0;
}

void preload_slot_watch(void *param)
{
    (void)param; /* the presd timer's parameter, NULL */
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        if (debounce_step(&g_engine.material_debounce[slot], slot_has_filament(slot)) == g_engine.material[slot])
            continue;
        uint8_t present = g_engine.material[slot] == 0;
        g_engine.material[slot] = present;
        if (!present) {
            rt_kprintf("\033[32m[I/preloading] ");
            rt_kprintf("slot%d pullout filament", slot);
            rt_kprintf("\033[0m\n");
            slot_pulled_out(slot);
            insert_queue_remove(slot);
            continue;
        }
        rt_kprintf("\033[32m[I/preloading] ");
        rt_kprintf("slot%d insert filament", slot);
        rt_kprintf("\033[0m\n");
        slot_inserted(slot);
        if (!box_idle_untightened())
            return;
        insert_queue_remove(slot);
        for (uint8_t i = 0; i < CFS_SLOTS; i++)
            if (g_engine.insert_queue[i] == SLOT_NONE) {
                g_engine.insert_queue[i] = slot;
                return;
            }
        return;
    }
}

void insert_queue_clear(void)
{
    __aeabi_memset(g_engine.insert_queue, sizeof g_engine.insert_queue, SLOT_NONE);
}

void engine_init(void)
{
    struct timer *timer = &g_engine.timer;

    __aeabi_memclr4(&g_engine, sizeof g_engine);
    g_engine.state = STATE_IDLE;
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        uint8_t present = slot_has_filament(slot);
        g_engine.material[slot] = present;
        debounce_init(&g_engine.material_debounce[slot], present, MATERIAL_DEBOUNCE_LIMIT);
        debounce_init(&g_engine.hub_debounce[slot], hub_pin_low(slot), HUB_DEBOUNCE_LIMIT);
    }
    wheel_init();
    insert_queue_clear();
    if (rt_object_get_type(timer) == RT_OBJECT_CLASS_TIMER)
        rt_timer_detach(timer);
    rt_timer_init(timer, "presd", preload_slot_watch, NULL, rt_tick_from_millisecond(PRESD_PERIOD_MS), RT_TIMER_PERIODIC_SOFT);
    rt_timer_start(timer);
}
