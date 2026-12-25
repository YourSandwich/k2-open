/* cfs0 app: tests of motors and switches, most of them running for good once the stored mode has started them
 * (mode_start): the hub or every feeder to and fro, with filament and without, a feed that follows the buffer, and the
 * buffer's and the slots' switches counted or shown on the LEDs and the display. */
#include "app_l3up.h"

#define FULL_SPEED 0xff
#define WATCH_MS 20
#define SHUTTLE_MS 10000
#define FEED_MS 3000
#define FEED_REST_MS 7000
#define FEED_BACK_MS 10000
#define FOLLOW_MS 10
#define TRIGGER_READS 10
#define LED_SWITCH_MS 100
#define BUFFER_EMPTY 0
#define BUFFER_LIMIT_1 1
#define BUFFER_LIMIT_2 2
#define BUFFER_BOTH_LIMITS 3
#define HUB_IN_A_ROW 5
#define HUB_WAIT_MS 10
#define HUB_START_MM 10.0f
#define HUB_FED_MM 1e-4f
#define HUB_FED_MS 20
#define HUB_STOOD 5
#define IN_OUT_START_MS 300
#define IN_OUT_FEED_MS 3000
#define IN_OUT_BACK_MS 1500
#define TRIGGER_SLOT_READS 20
#define TRIGGER_SLOT_MS 2
#define AGING_WATCH_MS 10
#define HUB_AGING_WAIT_MS 2000
#define HUB_AGING_REST_MS 1500
#define HUB_AGING_DONE_MS 3000
#define OUT_BACK_POLLS 10000u
#define OUT_BACK_MS 20
#define OUT_BACK_SHORT_MM 30.0f
#define FEEDERS_HUB_MS 6000
#define FEEDERS_HUB_REST_MS 100
#define TO_BUFFER_MS 20

/* With filament of one slot alone in the hub, the hub follows the buffer. */
void hub_watch_thread(void)
{
    for (;;) {
        uint8_t slots = 0;

        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            if (hub_input_read(slot) == 0)
                slots++;
        int one = slots == 1;
        if (!one && hub_rps_abs())
            hub_stop();
        switch (buffer_status()) {
        case BUFFER_EMPTY:
            hub_stop();
            break;
        case BUFFER_LIMIT_1:
            if (one)
                hub_forward(FULL_SPEED);
            break;
        case BUFFER_LIMIT_2:
            if (one)
                hub_reverse(FULL_SPEED);
            break;
        }
        rt_thread_mdelay(WATCH_MS);
    }
}

void hub_shuttle_forever(void)
{
    for (;;) {
        hub_forward(FULL_SPEED);
        rt_thread_mdelay(SHUTTLE_MS);
        hub_reverse(FULL_SPEED);
        rt_thread_mdelay(SHUTTLE_MS);
    }
}

void slot_outputs_cycle_thread(void)
{
    for (;;) {
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            slot_output_set(slot, 0, FULL_SPEED);
        rt_thread_mdelay(FEED_MS);
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            feeder_run((int8_t)slot, 0);
        rt_thread_mdelay(FEED_REST_MS);
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            slot_output_set(slot, 1, FULL_SPEED);
        rt_thread_mdelay(FEED_BACK_MS);
    }
}

static uint8_t first_slot_with_filament(void)
{
    uint8_t slot = 0;

    while (slot < CFS_SLOTS && input_read(slot))
        slot++;
    return slot;
}

/* The first slot with filament fed as the buffer asks, by its feeder and the hub or by the feeder alone. */
void buffer_follow_test(int feeders_only)
{
    for (;;) {
        rt_thread_mdelay(FOLLOW_MS);
        uint8_t slot = first_slot_with_filament();
        if (slot == CFS_SLOTS)
            continue;
        if (hub_input_read(slot))
            feed_top_to_hub(slot);
        switch (buffer_status()) {
        case BUFFER_EMPTY:
            if (feeders_only != 1)
                hub_reverse(FULL_SPEED);
            slot_output_set(slot, 1, FULL_SPEED);
            break;
        case BUFFER_LIMIT_1:
            if (feeders_only == 1) {
                slot_output_set(slot, 0, FULL_SPEED);
            } else {
                slot_output_restore(slot);
                hub_forward(FULL_SPEED);
            }
            break;
        case BUFFER_LIMIT_2:
            if (feeders_only != 1)
                hub_stop();
            slot_output_restore(slot);
            break;
        }
    }
}

void trigger_level_show_loop(void)
{
    uint8_t level = 0;

    for (;;) {
        if (test_slot_low_trigger(0, 0, TRIGGER_READS))
            level = 1;
        if (test_slot_high_trigger(0, 0, TRIGGER_READS))
            level = 0;
        lcd_slot_level_show(level);
        rt_thread_mdelay(1);
    }
}

void buffer_led_test(void)
{
    int shown = 0xff;

    g_box.state = BOX_RELOAD;
    for (;;) {
        int status = buffer_status();
        if (status != shown) {
            if (status == BUFFER_LIMIT_2)
                led_set(LED_SWAP, BUFFER_LIMIT_2);
            else
                led_set(LED_BUFFER, status == BUFFER_EMPTY || status == BUFFER_LIMIT_1 ? (uint8_t)status : 3);
            shown = status;
        }
        rt_thread_mdelay(LED_SWITCH_MS);
    }
}

/* The first slot whose filament is in the hub, five looks at each. */
static uint8_t hub_slot_wait(void)
{
    uint8_t slot;

    do {
        slot = 0;
        while (slot < CFS_SLOTS && !test_hub_low_trigger(slot, 0, HUB_IN_A_ROW)) {
            rt_thread_mdelay(HUB_WAIT_MS);
            slot++;
        }
    } while (slot == CFS_SLOTS);
    return slot;
}

/* The wheel turning before the filament is gone from the hub. */
static int hub_feed_started(uint8_t slot)
{
    while (float_bits(__builtin_fabsf(wheel_mm())) < float_bits(HUB_START_MM)) {
        if (test_hub_high_trigger(slot, 0, HUB_IN_A_ROW))
            return 0;
        rt_thread_mdelay(HUB_WAIT_MS);
    }
    return 1;
}

static float hub_fed_wait(float length)
{
    float at = wheel_mm();

    while (float_bits(at + length) >= float_bits(HUB_FED_MM)) {
        rt_thread_mdelay(HUB_FED_MS);
        at = wheel_mm();
    }
    return at;
}

/* Filament put into the hub by hand goes length out and back again, until the wheel stood still for five of the ways
 * back. */
void hub_feed_back_test(float length)
{
    uint8_t stood = 0;

    for (;;) {
        uint8_t slot = hub_slot_wait();
        rt_kprintf("current channel = %d\n", slot);
        wheel_zero();
        hub_forward(FULL_SPEED);
        if (!hub_feed_started(slot)) {
            rt_kprintf("T%d pull out, restart\n", slot);
            hub_stop();
            continue;
        }
        float end = hub_fed_wait(length);
        rt_kprintf("T%d feed finish, start pull back\n", slot);
        hub_reverse(FULL_SPEED);
        while (!test_hub_high_trigger(slot, 0, HUB_IN_A_ROW))
            ;
        rt_thread_mdelay(HUB_FED_MS);
        if (wheel_mm() == end && ++stood >= HUB_STOOD) {
            rt_kprintf("T%d pull back finish, wait for pull out\n", slot);
            return;
        }
        hub_stop();
        while (!test_hub_high_trigger(slot, 0, HUB_IN_A_ROW))
            rt_thread_mdelay(HUB_WAIT_MS);
        rt_kprintf("finish test\n");
    }
}

/* Every slot with filament in for 3 s and out for 1.5 s. */
void feeders_in_out_test(void)
{
    engine_halt();
    for (;;) {
        uint8_t fed[CFS_SLOTS] = {0};

        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
            if (input_read(slot))
                continue;
            fed[slot] = 1;
            slot_output_set(slot, 0, FULL_SPEED);
            rt_thread_mdelay(IN_OUT_START_MS);
        }
        rt_thread_mdelay(IN_OUT_FEED_MS);
        feeders_stop();
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
            if (fed[slot])
                slot_output_set(slot, 1, FULL_SPEED);
        rt_thread_mdelay(IN_OUT_BACK_MS);
        feeders_stop();
    }
}

/* Counts each slot's sensor going low and high again (print_top_PE_aging). */
void slot_trigger_thread(uint8_t first, uint8_t last)
{
    uint8_t low[CFS_SLOTS] = {0};

    for (;;) {
        for (uint8_t slot = first; slot <= last; slot++) {
            if (low[slot] && test_slot_high_trigger(slot, 0, TRIGGER_SLOT_READS)) {
                low[slot] = 0;
                g_slot_trigger_counts[slot]++;
                PRINT_AS_SET("slot%d trigger success:%d\n", slot + 1, g_slot_trigger_counts[slot]);
            }
            if (test_slot_low_trigger(slot, 0, TRIGGER_SLOT_READS))
                low[slot] = 1;
        }
        rt_thread_mdelay(TRIGGER_SLOT_MS);
    }
}

static void buffer_tally_print(uint32_t to_full, uint32_t to_free)
{
    rt_kprintf("free_count:%d, full_count:%d, to full: %dms, to free: %dms\n", g_test_state.buffer_free,
               g_test_state.buffer_full, to_full, to_free);
}

/* The buffer moved by a machine: each change of its switches counted and timed from the first one. A limit that comes
 * twice without the other counts as the other's miss. Ends when both read low, which only a loose cable does. */
void buffer_aging_test(void)
{
    uint32_t start = 0, full_at = 0, free_at = 0, to_full = 0, to_free = 0;
    int full_seen = 0, free_seen = 0;
    int last = buffer_status(), before = last;

    for (;;) {
        rt_thread_mdelay(AGING_WATCH_MS);
        int status = buffer_status();
        if (status == last)
            continue;
        if (!free_seen && !full_seen)
            start = rt_tick_get();
        if (status == BUFFER_LIMIT_1) {
            g_test_state.buffer_full++;
            if (before != BUFFER_LIMIT_2 && full_seen) {
                to_full = rt_tick_get() - full_at - start;
                full_at = rt_tick_get() - start;
            } else {
                full_at = rt_tick_get() - start;
                to_full = full_at - free_at;
            }
            buffer_tally_print(to_full, to_free);
            full_seen = 1;
        } else if (status == BUFFER_LIMIT_2) {
            g_test_state.buffer_free++;
            if (before != BUFFER_LIMIT_1 && free_seen) {
                to_free = rt_tick_get() - free_at - start;
                free_at = rt_tick_get() - start;
            } else {
                free_at = rt_tick_get() - start;
                to_free = free_at - full_at;
            }
            int ahead = g_test_state.buffer_free - g_test_state.buffer_full;
            int missed = g_test_state.full_missed - g_test_state.empty_missed;
            if (missed > ahead)
                g_test_state.empty_missed++;
            else if (missed < ahead)
                g_test_state.full_missed++;
            rt_kprintf("error_full:%d, error_empty:%d\n", g_test_state.full_missed, g_test_state.empty_missed);
            buffer_tally_print(to_full, to_free);
            free_seen = 1;
        } else if (status == BUFFER_BOTH_LIMITS) {
            rt_kprintf("buffer error,please check connect and board\n");
            return;
        }
        before = last;
        last = status;
    }
}

/* So many rounds of the hub with a weight on the buffer: up and down at full speed, then on slowly to the end. */
void bldc_aging_test(uint32_t rounds)
{
    uint32_t count = 0, begin, up_back = 0, down_out = 0;

    while (buffer_status() == BUFFER_BOTH_LIMITS) {
        rt_kprintf("buffer component error !\n");
        rt_thread_mdelay(HUB_AGING_WAIT_MS);
    }
    int status = buffer_status();
    int down_first = status != BUFFER_EMPTY && status != BUFFER_LIMIT_1;
    do {
        if (!down_first) {
            begin = rt_tick_get();
            hub_ramp_down(0);
            rt_kprintf("dir = out, up; time = %d ms, count = %d\n", rt_tick_get() - begin, count);
            begin = rt_tick_get();
            hub_run_until_idle(1, up_back);
            up_back = rt_tick_get() - begin;
            rt_kprintf("dir = back, up; time = %d ms, count = %d\n", up_back, count);
            rt_thread_mdelay(HUB_AGING_REST_MS);
            begin = rt_tick_get();
            hub_ramp_down(1);
            rt_kprintf("dir = out, down; time = %d ms, count = %d\n", rt_tick_get() - begin, count);
        }
        down_first = 0;
        begin = rt_tick_get();
        hub_run_until_idle(0, down_out);
        down_out = rt_tick_get() - begin;
        rt_kprintf("dir = out, down; time = %d ms\n", down_out);
        rt_thread_mdelay(HUB_AGING_REST_MS);
        count++;
        rt_kprintf("============================\n");
        rt_kprintf("BLDC gravity aging mode count = %d\n", count);
        rt_kprintf("============================\n");
    } while (count < rounds);
    for (;;) {
        rt_kprintf("BLDC_aging_test finished, count = %d\n", count);
        rt_thread_mdelay(HUB_AGING_DONE_MS);
    }
}

/* Filament that stands in the hub, whichever slot's, out past its sensor and back to 30 mm short of where
 * filament_back_until_still found its end. With none there for 10000 looks the hub pulls back first. */
void filament_out_back_thread(void)
{
    float at = 0.0f, before;
    int pulled = 0;

    for (;;) {
        int8_t slot = -1;
        uint32_t polls = 0;
        uint8_t empty;

        do {
            slot++;
            polls++;
            if (slot >= CFS_SLOTS)
                slot = 0;
            empty = hub_input_read((uint8_t)slot);
            rt_thread_mdelay(1);
            if (polls >= OUT_BACK_POLLS) {
                polls = 0;
                pulled = 1;
                hub_reverse(FULL_SPEED);
            }
        } while (empty);
        if (pulled) {
            do {
                before = at;
                rt_thread_mdelay(OUT_BACK_MS);
                at = wheel_mm();
            } while (before != at);
            hub_stop();
        }
        rt_kprintf("filament in channel%d\n", (uint8_t)slot);
        hub_forward(FULL_SPEED);
        do {
            empty = hub_input_read((uint8_t)slot);
            rt_thread_mdelay(1);
        } while (!empty);
        rt_kprintf("out ok\n");
        wheel_zero();
        hub_reverse(FULL_SPEED);
        do {
            rt_thread_mdelay(OUT_BACK_MS);
            at = wheel_mm();
        } while (at + OUT_BACK_SHORT_MM <= g_test_state.pos);
        rt_kprintf("back ok\n");
        hub_stop();
    }
}

/* Slot after slot 6 s in with the hub and 6 s back. */
void feeders_hub_aging_test(void)
{
    g_box.testing = 0;
    for (;;) {
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
            slot_output_set(slot, 0, FULL_SPEED);
            hub_forward(FULL_SPEED);
            rt_thread_mdelay(FEEDERS_HUB_MS);
            hub_stop();
            feeders_stop_0();
            rt_thread_mdelay(FEEDERS_HUB_REST_MS);
            slot_output_set(slot, 1, FULL_SPEED);
            hub_reverse(FULL_SPEED);
            rt_thread_mdelay(FEEDERS_HUB_MS);
            hub_stop();
            feeders_stop();
        }
    }
}

static uint8_t slot_fed_to_hub(void)
{
    for (;;) {
        uint8_t slot = fila_first_ready();
        if (slot < CFS_SLOTS && !other_slots_pull_back(slot) && !feed_top_to_hub(slot))
            return slot;
        rt_thread_mdelay(TO_BUFFER_MS);
    }
}

/* The first ready slot's filament to the hub, then the buffer keeps itself full (command 4). */
void feed_to_buffer_test(void)
{
    engine_reset();
    g_slot_sel.to_uart = 1;
    g_slot_sel.index = slot_fed_to_hub();
    buffer_command(0);
    g_slot_sel.to_uart = 1;
    for (;;)
        rt_thread_mdelay(TO_BUFFER_MS);
}
