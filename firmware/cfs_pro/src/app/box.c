/* CFS Pro main board: what the box remembers of itself, 0x0800c2b8-0x0800c59f of cfs6_236. GPLv3. */
#include "box.h"

struct box {
    uint8_t at_00;
    uint8_t preload_slot;
    uint8_t printing;
    uint8_t feed_slot;
    uint8_t at_04;
    uint8_t test;
    uint8_t power;
    uint8_t preload_enabled;
    uint8_t preload_wanted;
    uint8_t at_09;
    uint8_t loaded;
    uint8_t faults[SLOTS];
    uint32_t alone_ms;
    uint8_t online;
    uint8_t mode;
    uint8_t at_16[2];
    uint8_t abort;
    uint8_t error_slot;
    uint8_t error_code;
    uint8_t at_1b[5];
};

struct box_flags box_flags;
struct box box_memory;

void box_state_init(void)
{
    memset(&box_memory, 0, sizeof(box_memory));
    box_memory.mode = BOX_IDLE;
    box_memory.preload_enabled = 0xF;
    box_memory.preload_slot = NO_SLOT;
    memset(&box_flags, 0, sizeof(box_flags));
}

uint8_t box_mode_get(void)
{
    return box_memory.mode;
}

void box_mode_set(uint8_t mode)
{
    rt_enter_critical();
    box_memory.mode = mode;
    if (mode == BOX_IDLE) {
        box_memory.error_slot = 0;
        box_memory.error_code = 0;
    }
    rt_exit_critical();
}

void box_online_mark(void)
{
    box_memory.alone_ms = 0;
    if (box_memory.online == 0)
        box_memory.online = 1;
}

void box_online_wait(uint32_t ms)
{
    if (box_memory.online) {
        box_memory.alone_ms += ms;
        if (box_memory.alone_ms >= 60000)
            box_memory.online = 0;
    }
}

uint8_t box_online_get(void)
{
    return box_memory.online;
}

void box_abort_set(uint8_t on)
{
    rt_enter_critical();
    box_memory.abort = on;
    rt_exit_critical();
}

uint8_t box_abort_get(void)
{
    uint8_t on;

    rt_enter_critical();
    on = box_memory.abort;
    rt_exit_critical();
    return on;
}

void box_fault_set(uint8_t slots, uint8_t code)
{
    rt_enter_critical();
    for (int i = 0; i < SLOTS; i++) {
        if (slots >> i & 1)
            box_memory.faults[i] = code;
    }
    rt_exit_critical();
}

/* Copies the four codes; the result is the last one that is set. */
uint8_t box_fault_get(uint8_t *codes)
{
    uint8_t last = 0;

    rt_enter_critical();
    for (int i = 0; i < SLOTS; i++) {
        if (box_memory.faults[i])
            last = box_memory.faults[i];
        if (codes)
            codes[i] = box_memory.faults[i];
    }
    rt_exit_critical();
    return last;
}

void box_loaded_set(uint8_t slots)
{
    rt_enter_critical();
    box_memory.loaded = slots & 0xF;
    rt_exit_critical();
}

uint8_t box_loaded_get(void)
{
    return box_memory.loaded;
}

void box_preload_enable(uint8_t slots, uint8_t on)
{
    rt_enter_critical();
    if (on)
        box_memory.preload_enabled |= slots;
    else
        box_memory.preload_enabled &= ~slots;
    rt_exit_critical();
}

uint8_t box_preload_enabled(void)
{
    return box_memory.preload_enabled;
}

void box_preload_slot_set(uint8_t slot)
{
    rt_enter_critical();
    box_memory.preload_slot = slot;
    rt_exit_critical();
}

uint8_t box_preload_slot_get(void)
{
    return box_memory.preload_slot;
}

/* The first slot of a set. */
uint8_t box_slot(uint8_t slots)
{
    for (uint8_t i = 0; i < SLOTS; i++) {
        if (slots >> i & 1)
            return i;
    }
    return NO_SLOT;
}

void box_error_set(uint8_t slot, uint8_t code)
{
    rt_enter_critical();
    box_memory.error_slot = slot;
    box_memory.error_code = code;
    if (code)
        box_memory.mode = BOX_ERROR;
    rt_exit_critical();
}

uint8_t box_error_slot(void)
{
    uint8_t slot;

    rt_enter_critical();
    slot = box_memory.error_slot;
    rt_exit_critical();
    return slot;
}

uint8_t box_error_code(void)
{
    uint8_t code;

    rt_enter_critical();
    code = box_memory.error_code;
    rt_exit_critical();
    return code;
}

void box_feed_slot_set(uint8_t slot)
{
    rt_enter_critical();
    box_memory.feed_slot = slot;
    rt_exit_critical();
}

uint8_t box_feed_slot_get(void)
{
    uint8_t slot;

    rt_enter_critical();
    slot = box_memory.feed_slot;
    rt_exit_critical();
    return slot;
}

void box_chip_id(uint8_t *id)
{
    uint32_t low = *(uint32_t *)0x1FFFF7E8;
    uint32_t middle = *(uint32_t *)0x1FFFF7EC;
    uint32_t high = *(uint32_t *)0x1FFFF7F0;

    memcpy(&id[0], &low, 4);
    memcpy(&id[4], &middle, 4);
    memcpy(&id[8], &high, 4);
}

void box_test_set(uint8_t on)
{
    rt_enter_critical();
    box_memory.test = on;
    rt_exit_critical();
}

uint8_t box_test_get(void)
{
    return box_memory.test;
}

void box_power_set(uint8_t mode)
{
    rt_enter_critical();
    box_memory.power = mode;
    rt_exit_critical();
}

uint8_t box_power_get(void)
{
    return box_memory.power;
}

void box_preload_wanted_set(uint8_t slots)
{
    rt_enter_critical();
    box_memory.preload_wanted = slots;
    rt_exit_critical();
}

uint8_t box_preload_wanted_get(void)
{
    return box_memory.preload_wanted;
}

void box_printing_set(uint8_t on)
{
    rt_enter_critical();
    box_memory.printing = on;
    rt_exit_critical();
}

uint8_t box_printing_get(void)
{
    return box_memory.printing;
}
