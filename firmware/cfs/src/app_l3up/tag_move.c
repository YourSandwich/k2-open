/* cfs0 app: the per-channel test's movements: a slot pulled back until its tag comes to the reader, leaves it, or for a
 * time. The test they are handed goes unread: callers in this file would not pass it on, so they stand in another. */
#include "app_l3up.h"

#define SLOT_BACK 1
#define SLOT_FORWARD 0
#define MOVE_SPEED 100
#define BRAKE_SPEED 0xff
#define BRAKE_MS 20
#define SEEN_AGAIN_MS 10

const struct test_readers g_test_readers = {.reader = {0, 0, 1, 1}, .antenna = {0, 1, 0, 1}};

int tag_at_reader(uint8_t slot)
{
    return rfid_tag_find(g_test_readers.reader[slot], g_test_readers.antenna[slot]) == 0;
}

/* Pulls the slot back until its tag is there, or no longer there; 1 when it came to that in time. */
int slot_back_until_tag(struct ch_test *test, int there, uint8_t slot, int32_t ms)
{
    (void)test;
    slot_output_set(slot, SLOT_BACK, MOVE_SPEED);
    uint32_t end = rt_tick_get();
    end += rt_tick_from_millisecond(ms);
    while ((int32_t)(rt_tick_get() - end) < 0) {
        if (tag_at_reader(slot) != there)
            continue;
        slot_output_set(slot, SLOT_FORWARD, BRAKE_SPEED);
        rt_thread_mdelay(BRAKE_MS);
        slot_output_restore(slot);
        return 1;
    }
    slot_output_restore(slot);
    return 0;
}

/* 1 when no tag is left before the reader. */
int slot_back_past_tag(struct ch_test *test, uint8_t slot, int32_t ms)
{
    (void)test;
    slot_output_set(slot, SLOT_BACK, MOVE_SPEED);
    rt_thread_mdelay(ms);
    slot_output_restore(slot);
    return !tag_at_reader(slot);
}

/* As slot_back_until_tag, with the slot at rest for a second look and no braking. */
int try_to_move_2(struct ch_test *test, int there, uint8_t slot, int32_t ms)
{
    (void)test;
    slot_output_set(slot, SLOT_BACK, MOVE_SPEED);
    uint32_t end = rt_tick_get();
    end += rt_tick_from_millisecond(ms);
    uint32_t begin = rt_tick_get();
    while ((int32_t)(rt_tick_get() - end) < 0) {
        if (tag_at_reader(slot) != there)
            continue;
        slot_output_restore(slot);
        rt_thread_mdelay(SEEN_AGAIN_MS);
        if (tag_at_reader(slot) == there) {
            rt_kprintf("%s use tick=%d\n", __func__, rt_tick_get() - begin);
            return 1;
        }
        slot_output_set(slot, SLOT_BACK, MOVE_SPEED);
    }
    slot_output_restore(slot);
    return 0;
}
