/* cfs0 app: the box's start (its speeds, flags, inputs and timers), and the 100 ms timer that watches the motors: a
 * block or an overload while a slot is armed turns the feeder back for a moment to free a tooth ("reverse detooth");
 * a block of 10 s stops all and is kept in the EEPROM (cfs_feed.decode.md, "Motor-block latch"). */
#include "app_l3up.h"

#define BLOCK_TIMER_MS 100
#define DETOOTH_AFTER_MS 1000u
#define BLOCK_STOP_MS 10000u
#define DETOOTH_REST_MS 11100
#define MOTOR_BLOCK_ADDR 0x80
#define RT_OBJECT_CLASS_TIMER 10
#define RT_TIMER_ONE_SHOT_SOFT 4
#define RT_TIMER_PERIODIC_SOFT 6

#define LOG_W(...)                                                                                                     \
    do {                                                                                                               \
        rt_kprintf("\033[33m[W/system] ");                                                                             \
        rt_kprintf(__VA_ARGS__);                                                                                       \
        rt_kprintf("\033[0m\n");                                                                                       \
    } while (0)

/* Turns back the slot whose filament is in the hub, unless its feeder runs; 1 when it did. */
static int detooth_loaded_slot(void)
{
    uint8_t slot = hub_low_slot();

    if (slot >= CFS_SLOTS)
        return 0;
    LOG_W("is_reverse_detooth");
    g_detooth.at_01 = 1;
    if (!feeder_stopped(slot))
        return 0;
    detooth_reverse(slot);
    return 1;
}

static void block_detooth(uint32_t ms)
{
    LOG_W("reverse detooth timeout, %dms", ms);
    if (g_detooth.at_01)
        return;
    LOG_W("is_reverse_detooth");
    g_detooth.at_01 = 1;
    if (hub_stalled()) {
        LOG_W("MS3791_is_blocked");
        detooth_loaded_slot();
    }
    rt_timer_start(&g_detooth_timer);
}

static void block_stop(uint8_t blocked)
{
    g_cmd_flags.at_03 = blocked;
    uint8_t feeder_3 = feeder_steady(3);
    uint8_t feeder_2 = feeder_steady(2);
    uint8_t feeder_1 = feeder_steady(1);
    uint8_t feeder_0 = feeder_steady(0);
    rt_kprintf("motor blocked, MS3791=%d, at8236_0=%d, at8236_1=%d, at8236_2=%d, at8236_3=%d\n", hub_stalled(),
               feeder_0, feeder_1, feeder_2, feeder_3);
    g_motor_info.blocked = blocked;
    eeprom_write(MOTOR_BLOCK_ADDR, (const uint8_t *)&g_motor_info, sizeof g_motor_info);
    motor_info_print(&g_motor_info);
    motors_stop(0, 1);
}

void motor_block_timer(void *parameter)
{
    (void)parameter;
    uint8_t blocked = hub_stalled();

    for (int i = CFS_SLOTS - 1; i >= 0; i--)
        blocked = (uint8_t)(blocked << 1) | feeder_steady((uint8_t)i);
    g_cmd_flags.motor_block = blocked;
    if (blocked) {
        g_block_rounds++;
        g_cmd_flags.at_05 = blocked;
        uint32_t ms = g_block_rounds * BLOCK_TIMER_MS;
        if (g_detooth.armed && ms > DETOOTH_AFTER_MS && g_box.state != BOX_PRINT)
            block_detooth(ms);
        if (ms > BLOCK_STOP_MS)
            block_stop(blocked);
    } else {
        g_block_rounds = 0;
    }
    if (!hub_overloaded())
        return;
    if (g_detooth.armed) {
        LOG_W("MS3791 is overload");
        if (g_detooth.at_01 == 0) {
            if (detooth_loaded_slot())
                hub_load_reset();
            rt_timer_start(&g_detooth_timer);
            return;
        }
        g_cmd_flags.at_06 = 1;
    } else {
        g_cmd_flags.at_06 = 1;
        LOG_W("MS3791 is overload\n");
    }
    motors_stop(0, 1);
    hub_load_reset();
}

static void timer_remake(struct timer *timer, const char *name, void (*timeout)(void *parameter), int32_t ms,
                         uint8_t flag)
{
    if (rt_object_get_type(timer) == RT_OBJECT_CLASS_TIMER)
        rt_timer_detach(timer);
    rt_timer_init(timer, name, timeout, NULL, rt_tick_from_millisecond(ms), flag);
}

void box_init(void)
{
    g_speeds.feeder_forward = 255;
    g_speeds.hub_forward = 100;
    g_speeds.hub_feed = 200;
    g_speeds.hub_press = 150;
    g_speeds.hub_fetch = 155;
    g_speeds.feeder_back = 255;
    g_speeds.hub_back = 80;
    g_box.state = BOX_IDLE;
    g_box.connected = 0;
    g_box.testing = 0;
    g_box.test_mode = 0;
    g_box.tighten = 0;
    cmd_flags_init();
    g_init_flags.aht10 = 0;
    firmware_version_print();
    for (int i = 0; i < CFS_SLOTS; i++) {
        g_slot_inputs[i] = (uint8_t)input_read((uint8_t)i);
        g_hub_inputs[i] = hub_input_read((uint8_t)i);
        g_slots_present |= (uint8_t)((1 - g_slot_inputs[i]) << i);
    }
    timer_remake(&g_block_timer, "motor_blocked_detect_timer", motor_block_timer, BLOCK_TIMER_MS,
                 RT_TIMER_PERIODIC_SOFT);
    rt_timer_start(&g_block_timer);
    timer_remake(&g_detooth_timer, "feeder_reverse_detooth_reenable_timer", detooth_at_01_clear, DETOOTH_REST_MS,
                 RT_TIMER_ONE_SHOT_SOFT);
}

void reverse_detooth_arm(void)
{
    g_detooth.armed = 1;
}

void reverse_detooth_set(int argc, char **argv)
{
    if (argc != 2) {
        rt_kprintf("reverse_detooth_set [en] \n");
        return;
    }
    rt_kprintf("origin reverse_detooth_en = %d\n", g_detooth.armed);
    g_detooth.armed = (uint8_t)atoi(argv[1]);
    rt_kprintf("new reverse_detooth_en = %d\n", g_detooth.armed);
}
