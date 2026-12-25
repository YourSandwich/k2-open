/* cfs0 app: the aging tests: round after round each slot's filament goes to the hub, on until the buffer is full (or
 * for a time, with the feeder alone) and back, the display naming slot, step and round, until one step fails. Then the
 * wait for a hand that ends the test: four empty slots, then the buffer held full, which stores the channel test. */
#include "app_l3up.h"

#define IN_A_ROW 5
#define WAIT_MS 10
#define TRIGGER_RESET 1
#define ERROR_CLIMATE 6
#define ERROR_BUFFER 7
#define FEED_SPEED 155
#define FEED_SAVE 0xff
#define HUB_POLLS 500
#define HUB_IN_A_ROW 10
#define TURN_POLLS 250
#define TURN_POLL_MS 20
#define TURN_MM (-20.0f)
#define TURN_REST_MS 100
#define PUSH_SPEED 200
#define PUSH_MS 8000
#define PUSH_TRIES 4
#define PUSH_MM 280.0f
#define FEEDER_PUSH_MS 4000
#define PUSH_REST_MS 500
#define BACK_SPEED 80
#define BACK_SAVE 0xff
#define BACK_POLLS 2000
#define BACK_MOVED_MM 0.01f
#define BACK_STILL_FIRST 3
#define BACK_STILL_POLLS 150
#define HUB_BLOCK_BIT 0x10
#define CLEAR_NOW_POLLS 50
#define CLEAR_POLLS 300
#define FEEDER_ROUND_REST_MS 6000
#define SWITCH_IN_A_ROW 10
#define SWITCH_SLOTS 4
#define SWITCH_HELD_MS 3000
#define SWITCH_SAVE_MS 100
#define DB_KEY_MODE 6
#define BUFFER_LIMIT_1 1

enum { BACK_FAILED, BACK_CLEAR, BACK_STILL };

void aging_ok_print(void)
{
    PRINT_AS_SET("times:%d,T%d test_fixture %d ok\n", g_aging.round, g_aging.slot, g_aging.step);
}

static void step_next(void)
{
    g_aging.step++;
    lcd_right_level_show(g_aging.step);
}

static void mm_print(const char *format, float mm)
{
    rt_kprintf(format, (int)mm, hundredths_abs(mm));
}

static void volts_print(const char *format, float volts)
{
    PRINT_AS_SET(format, g_aging.slot, (int)volts, hundredths(volts));
}

static void motors_blocked(uint8_t blocked)
{
    g_aging.error = bit_pair(g_aging.slot, blocked);
    motors_stop(g_aging.slot, 1);
}

static int step_failed(const char *format)
{
    lcd_error_code_show();
    rt_kprintf(format, g_aging.round, g_aging.failed_step, g_aging.slot);
    return 0;
}

static void slot_filled_wait(void)
{
    while (!aging_slot_low_trigger(g_aging.slot, 0, IN_A_ROW)) {
        lcd_error_code_show();
        rt_thread_mdelay(WAIT_MS);
    }
}

/* The other slots' filament back in the box, this slot's in the hub. */
static int feed_to_hub_step(void)
{
    if (other_slots_pull_back(g_aging.slot)) {
        motors_blocked(g_cmd_flags.motor_block);
        return step_failed("times:%d, %d error, pull back other filaments timeout!\n");
    }
    aging_ok_print();
    led_set(LED_SWAP, 0);
    step_next();
    rt_kprintf("T%d out start\n", g_aging.slot);
    slot_off_hub_forward(g_aging.slot, FEED_SAVE, FEED_SPEED);
    if (hub_input_wait(g_aging.slot, HUB_POLLS, 0, HUB_IN_A_ROW)) {
        motors_blocked(g_cmd_flags.motor_block);
        return step_failed("times:%d, %d error,T%d out timeout!\n");
    }
    aging_ok_print();
    volts_print("feed: ch = %d, motor max voltage = %d.%02d v\n", feeder_voltage_max());
    step_next();
    return 1;
}

/* The wheel turned past the hub; now is its last reading. */
static int wheel_turned_step(float *now)
{
    float from = wheel_mm();
    int polls = 0;

    mm_print("last_odom = %d.%02dmm\n", from);
    do {
        *now = wheel_mm();
        if ((uint32_t)float_bits(*now - from) >= (uint32_t)float_bits(TURN_MM))
            break;
        rt_thread_mdelay(TURN_POLL_MS);
    } while (++polls < TURN_POLLS);
    if (polls == TURN_POLLS) {
        motors_blocked(g_cmd_flags.motor_block);
        mm_print("odom - last_odom = %d.%02dmm\n", *now - from);
        return step_failed("times:%d, %d error,T%d AT8236 and MS3791 push filament timeout\n");
    }
    motors_stop(g_aging.slot, 0);
    rt_thread_mdelay(TURN_REST_MS);
    aging_ok_print();
    step_next();
    return 1;
}

/* The buffer full within four times 8 s, and by then far enough on the wheel. */
static int buffer_full_wait(float from)
{
    for (uint8_t i = 0; i < PUSH_TRIES; i++) {
        if (buffer_wait(1, PUSH_MS) == 0) {
            if (float_bits(__builtin_fabsf(from - wheel_mm())) >= float_bits(PUSH_MM))
                return 1;
            g_aging.error = ERROR_BUFFER;
            motors_stop(g_aging.slot, 1);
            return 0;
        }
        g_aging.error = bit_pair(g_aging.slot, g_cmd_flags.motor_block);
        if (g_aging.error)
            break;
    }
    motors_blocked(g_cmd_flags.motor_block);
    return 0;
}

static int hub_push_step(void)
{
    hub_forward(PUSH_SPEED);
    float from = wheel_mm();
    mm_print("last_odom = %d.%02dmm\n", from);
    if (!buffer_full_wait(from)) {
        mm_print("odom - last_odom = %d.%02dmm\n", wheel_mm() - from);
        return step_failed("times:%d, %d error,T%d MS3791 push filament timeout or buffer timeout\n");
    }
    float now = wheel_mm();
    hub_stop();
    mm_print("odom - last_odom = %d.%02dmm\n", now - from);
    return 1;
}

/* Stock prints the way from here back to a reading from before the push. */
static void feeder_push_step(float before)
{
    hub_forward(FEED_SPEED);
    float from = wheel_mm();
    mm_print("last_odom = %d.%02dmm\n", from);
    rt_thread_mdelay(FEEDER_PUSH_MS);
    hub_stop();
    mm_print("odom - last_odom = %d.%02dmm\n", before - from);
}

/* Until the hub's sensor is clear or the wheel has stood still for 3 s. */
static int back_until_still(void)
{
    uint8_t still = 0;
    uint32_t blocked = 0, turning = 0;
    int polls = 0;
    float prev = 0.0f, moved;

    do {
        if (aging_hub_high_trigger(g_aging.slot, 0, IN_A_ROW)) {
            feeder_voltages_clear();
            return BACK_CLEAR;
        }
        float now = wheel_mm();
        moved = now - prev;
        if (float_bits(moved) >= float_bits(BACK_MOVED_MM)) {
            still = 0;
        } else {
            still++;
            if (g_cmd_flags.at_03) {
                motors_blocked(g_cmd_flags.at_03);
                lcd_error_code_show();
                rt_kprintf("times:%d, %d error,T%d pull_back_hub motor block, state=%02x\n", g_aging.round,
                           g_aging.failed_step, g_aging.slot, g_cmd_flags.at_03);
                return BACK_FAILED;
            }
            if (g_cmd_flags.motor_block & HUB_BLOCK_BIT) {
                blocked++;
                turning = 0;
            } else {
                blocked = 0;
                turning++;
            }
            if (still == BACK_STILL_FIRST) {
                if (blocked == 0) {
                    feeder_voltages_clear();
                    PRINT_AS_SET("perhaps pull back odometer\n");
                }
            } else if (still >= BACK_STILL_POLLS && turning >= BACK_STILL_POLLS) {
                break;
            }
        }
        prev = now;
        rt_thread_mdelay(TURN_POLL_MS);
    } while (++polls < BACK_POLLS);
    if (polls == BACK_POLLS) {
        g_aging.error = bit_pair(g_aging.slot, g_cmd_flags.motor_block);
        mm_print("odom - last_odom = %d.%02dmm\n", moved);
        step_failed("times:%d, %d error,T%d pull_back_hub timeout\n");
        motors_stop(g_aging.slot, 1);
        return BACK_FAILED;
    }
    PRINT_AS_SET("already pull back odometer\n");
    aging_ok_print();
    step_next();
    return BACK_STILL;
}

static int hub_clear_failed(uint32_t polls)
{
    return hub_input_wait(g_aging.slot, polls, 1, HUB_IN_A_ROW);
}

static int back_step(void)
{
    slot_on_hub_reverse(g_aging.slot, BACK_SPEED, BACK_SAVE);
    int back = back_until_still();
    if (back == BACK_FAILED)
        return 0;
    if (back == BACK_STILL && (hub_input_read(g_aging.slot) == 0 || hub_clear_failed(CLEAR_NOW_POLLS)) &&
        hub_clear_failed(CLEAR_POLLS)) {
        motors_blocked(g_cmd_flags.motor_block);
        return step_failed("times:%d, %d error,T%d back timeout!\n");
    }
    rt_thread_mdelay(TURN_REST_MS);
    float volts = feeder_voltage_max();
    motors_stop(g_aging.slot, 1);
    volts_print("back: ch = %d, motor max voltage = %d.%02d v\n", volts);
    aging_ok_print();
    step_next();
    return 1;
}

static int slot_round(int feeder_alone)
{
    float turned;

    g_aging.failed_step = 0;
    g_aging.step = 0;
    g_aging.error = 0;
    lcd_slot_level_show((uint8_t)(g_aging.slot + 1));
    step_next();
    slot_filled_wait();
    g_aging.failed_step = 0;
    lcd_right_level_show(g_aging.step);
    aging_ok_print();
    step_next();
    if (!feed_to_hub_step() || !wheel_turned_step(&turned))
        return 0;
    if (feeder_alone)
        feeder_push_step(turned);
    else if (!hub_push_step())
        return 0;
    aging_ok_print();
    step_next();
    rt_thread_mdelay(PUSH_REST_MS);
    if (!back_step())
        return 0;
    while (aging_slot_high_trigger(g_aging.slot, 0, IN_A_ROW)) {
        lcd_error_code_show();
        rt_thread_mdelay(WAIT_MS);
    }
    aging_ok_print();
    g_aging.slot++;
    return 1;
}

static int aging_failed(uint8_t rounds, uint8_t first, uint8_t last, int feeder_alone)
{
    if (g_init_flags.aht10) {
        g_aging.error = ERROR_CLIMATE;
        return 1;
    }
    g_aging.slot = first;
    lcd_right_level_show(g_aging.step);
    lcd_slot_level_show((uint8_t)(g_aging.slot + 1));
    lcd_left_level_show(g_aging.round > rounds ? rounds : g_aging.round);
    while (g_aging.round < rounds + 1) {
        g_aging.hundreds = g_aging.round / 100;
        lcd_left_level_show(g_aging.round);
        g_aging.slot = first;
        while (g_aging.slot < last + 1)
            if (!slot_round(feeder_alone))
                return 1;
        g_aging.failed_step = 0;
        g_aging.step = 0;
        lcd_right_level_show(0);
        if (feeder_alone)
            rt_thread_mdelay(FEEDER_ROUND_REST_MS);
        g_aging.round++;
    }
    return 0;
}

int box_aging(uint8_t rounds, uint8_t first, uint8_t last)
{
    if (aging_failed(rounds, first, last, 0))
        return 1;
    rt_kprintf("box aging finish all channel\n");
    return 0;
}

int feeder_aging(uint8_t rounds, uint8_t first, uint8_t last)
{
    if (aging_failed(rounds, first, last, 1))
        return 1;
    rt_kprintf("feeder aging finish all channel\n");
    return 0;
}

/* Four looks at an empty slot in a row, then the buffer at its first limit for 3 s. */
void mode_switch_thread(void)
{
    uint8_t empty[CFS_SLOTS] = {0};
    uint8_t in_a_row = 0;
    uint32_t held = 0;

    aging_slot_high_trigger(0, TRIGGER_RESET, SWITCH_IN_A_ROW);
    aging_slot_low_trigger(0, TRIGGER_RESET, SWITCH_IN_A_ROW);
    aging_hub_high_trigger(0, TRIGGER_RESET, SWITCH_IN_A_ROW);
    aging_hub_low_trigger(0, TRIGGER_RESET, SWITCH_IN_A_ROW);
    rt_thread_mdelay(1);
    do {
        for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
            if (aging_slot_high_trigger(slot, 0, SWITCH_IN_A_ROW))
                empty[slot] = 1;
            if (aging_slot_low_trigger(slot, 0, SWITCH_IN_A_ROW))
                empty[slot] = 0;
            if (!empty[slot])
                in_a_row = 0;
            else if (in_a_row < SWITCH_SLOTS)
                in_a_row++;
        }
        rt_thread_mdelay(1);
    } while (in_a_row < SWITCH_SLOTS);
    for (;;) {
        if (buffer_status() != BUFFER_LIMIT_1) {
            held = 0;
        } else if (++held >= SWITCH_HELD_MS) {
            uint8_t mode = MODE_CHANNELS;
            database_set_value(DB_KEY_MODE, &mode, sizeof mode);
            database_save();
            rt_thread_mdelay(SWITCH_SAVE_MS);
            rt_hw_cpu_reset();
        }
        rt_thread_mdelay(1);
    }
}

/* From the start again after each failure, once a hand has seen it. */
void box_aging_run(uint8_t rounds, uint8_t first, uint8_t last)
{
    aging_init();
    while (box_aging(rounds, first, last))
        lcd_error_blink_until_limit();
    mode_switch_thread();
}

int box_aging_mode_test(int argc, char **argv)
{
    if (argc != 4) {
        rt_kprintf("box_aging_mode_test [first_channel] [end_channel] [times]\n");
        return 0;
    }
    uint8_t first = (uint8_t)atoi(argv[1]);
    uint8_t last = (uint8_t)atoi(argv[2]);
    if (first >= CFS_SLOTS || last >= CFS_SLOTS) {
        rt_kprintf("channel ranges from 0 to 3\n");
        return 1;
    }
    uint8_t rounds = (uint8_t)atoi(argv[3]);
    box_halt();
    box_aging_run(rounds, first, last);
    return 0;
}
