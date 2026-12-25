/* cfs0 app: the slots' LEDs, a blue and a red line each: their start-up, the patterns, the thread that shows the one
 * led_set asked for until the next, what an error of a slot looks like, and the shell command led_test. */
#include "app_l3up.h"
#include "cfs0.h"

#define GPIO_SWJ_NONJTRST_REMAP 0x00300100U
#define PIN_MODE_OUTPUT 0
#define BLUE 0
#define RED 1
#define PULSE_STEPS 10
#define PULSE_ROUNDS 10
#define BLINK_MS 500
#define FLASH_MS 200
#define FLASH_REST_MS 1000
#define SWAP_MS 1200
#define TEST_ROUNDS 10
#define FILAMENT_GONE 1

void led_pins_init(void)
{
    gpio_pin_remap_config(GPIO_SWJ_NONJTRST_REMAP, ENABLE);
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        rt_pin_mode(g_led_pins[slot].blue, PIN_MODE_OUTPUT);
        rt_pin_mode(g_led_pins[slot].red, PIN_MODE_OUTPUT);
        rt_pin_write(g_led_pins[slot].blue, 0);
        rt_pin_write(g_led_pins[slot].red, 0);
    }
    g_led.mode = 0;
    g_byte_20000524 = 0;
}

int led_init(void)
{
    led_pins_init();
    led_set(0, 0);
    return 0;
}

/* One line lit after the other, each for ms. */
void led_chase(uint8_t red, int32_t ms)
{
    slot_led_line(0, red, 1);
    slot_led_line(3, red, 0);
    rt_thread_mdelay(ms);
    slot_led_line(1, red, 1);
    slot_led_line(0, red, 0);
    rt_thread_mdelay(ms);
    slot_led_line(2, red, 1);
    slot_led_line(1, red, 0);
    rt_thread_mdelay(ms);
    slot_led_line(3, red, 1);
    slot_led_line(2, red, 0);
    rt_thread_mdelay(ms);
}

/* Fades by the time on and off in a period of 10 ms: down, then up again, so many periods a step. */
void led_pulse(uint8_t slot, uint8_t red, uint8_t rounds)
{
    int32_t on = PULSE_STEPS, off = 0;

    for (uint8_t step = 0; step < PULSE_STEPS; step++) {
        for (uint8_t i = 0; i < rounds; i++) {
            if (on) {
                slot_led_line(slot, red, 1);
                rt_thread_mdelay(on);
            }
            if (off) {
                slot_led_line(slot, red, 0);
                rt_thread_mdelay(off);
            }
        }
        if (on)
            on--;
        off++;
    }
    for (uint8_t step = 0; step < PULSE_STEPS; step++) {
        for (uint8_t i = 0; i < rounds; i++) {
            if (on) {
                slot_led_line(slot, red, 1);
                rt_thread_mdelay(on);
            }
            slot_led_line(slot, red, 0);
            rt_thread_mdelay(off);
        }
        on++;
        if (off)
            off--;
    }
}

void led_pulse_all(uint8_t red, uint8_t rounds)
{
    int32_t on = PULSE_STEPS, off = 0;

    for (uint8_t step = 0; step < PULSE_STEPS; step++) {
        for (uint8_t i = 0; i < rounds; i++) {
            led_line_all(red, 1);
            rt_thread_mdelay(on);
            if (off) {
                led_line_all(red, 0);
                rt_thread_mdelay(off);
            }
        }
        if (on)
            on--;
        off++;
    }
    for (uint8_t step = 0; step < PULSE_STEPS; step++) {
        for (uint8_t i = 0; i < rounds; i++) {
            if (on) {
                led_line_all(red, 1);
                rt_thread_mdelay(on);
            }
            led_line_all(red, 0);
            rt_thread_mdelay(off);
        }
        on++;
        if (off)
            off--;
    }
}

static void led_flash(uint8_t slot, uint8_t red, int32_t on_ms, int32_t off_ms)
{
    slot_led_line(slot, red, 1);
    rt_thread_mdelay(on_ms);
    slot_led_line(slot, red, 0);
    rt_thread_mdelay(off_ms);
}

static void led_slot_begin(uint8_t off_line)
{
    led_lines_others(g_led.arg);
    slot_led_line(g_led.arg, off_line, 0);
}

/* Each buffer event lights a line of its own. */
static void led_buffer_flash(void)
{
    switch (g_led.arg) {
    case 0:
        led_flash(1, RED, BLINK_MS, BLINK_MS);
        break;
    case 1:
        led_flash(2, BLUE, BLINK_MS, BLINK_MS);
        break;
    case 3:
        led_flash(3, RED, BLINK_MS, BLINK_MS);
        break;
    }
}

void led_thread(void *parameter)
{
    (void)parameter;
    for (;;) {
        g_led.showing = 1;
        switch (g_led.mode) {
        case LED_CHASE_RED:
            led_line_all(BLUE, 0);
            while (g_led.showing)
                led_chase(RED, BLINK_MS);
            break;
        case LED_CHASE_BLUE:
            led_line_all(RED, 0);
            while (g_led.showing) {
                led_chase(BLUE, BLINK_MS);
                for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
                    if (input_read(slot) == 0)
                        led_set(LED_INPUTS, slot);
            }
            break;
        case LED_INPUTS:
            while (g_led.showing) {
                led_lines_all();
                rt_thread_mdelay(BLINK_MS);
            }
            break;
        case LED_PULSE_BLUE:
            led_slot_begin(RED);
            while (g_led.showing) {
                led_pulse(g_led.arg, BLUE, PULSE_ROUNDS);
                led_lines_others(g_led.arg);
            }
            break;
        case LED_BLINK_RED:
            led_slot_begin(BLUE);
            while (g_led.showing) {
                slot_led_line(g_led.arg, RED, 1);
                rt_thread_mdelay(BLINK_MS);
                slot_led_line(g_led.arg, RED, 0);
                rt_thread_mdelay(BLINK_MS);
                led_lines_others(g_led.arg);
            }
            break;
        case LED_STEADY_RED:
            led_slot_begin(BLUE);
            while (g_led.showing) {
                slot_led_line(g_led.arg, RED, 1);
                rt_thread_mdelay(BLINK_MS);
                led_lines_others(g_led.arg);
            }
            break;
        case LED_FLASH_RED:
            led_slot_begin(BLUE);
            while (g_led.showing) {
                slot_led_line(g_led.arg, RED, 1);
                rt_thread_mdelay(FLASH_MS);
                slot_led_line(g_led.arg, RED, 0);
                rt_thread_mdelay(FLASH_MS);
                slot_led_line(g_led.arg, RED, 1);
                rt_thread_mdelay(FLASH_MS);
                slot_led_line(g_led.arg, RED, 0);
                rt_thread_mdelay(FLASH_REST_MS);
                led_lines_others(g_led.arg);
            }
            break;
        case LED_PULSE_RED:
            led_slot_begin(BLUE);
            while (g_led.showing) {
                led_pulse(g_led.arg, RED, PULSE_ROUNDS);
                led_lines_others(g_led.arg);
            }
            break;
        case LED_PULSE_ALL_RED:
            led_line_all(BLUE, 0);
            while (g_led.showing)
                led_pulse_all(RED, PULSE_ROUNDS);
            break;
        case LED_SWAP:
            led_lines_off();
            while (g_led.showing)
                led_swap_blink(SWAP_MS);
            break;
        case LED_BUFFER:
            led_lines_off();
            while (g_led.showing)
                led_buffer_flash();
            break;
        case LED_OFF:
            led_lines_off();
            break;
        case LED_ALL_BLUE:
            led_line_all(RED, 0);
            led_line_all(BLUE, 1);
            break;
        case LED_ALL_RED:
            led_line_all(BLUE, 0);
            led_line_all(RED, 1);
            break;
        }
    }
}

/* By the slot's own sensor and the hub's: in both, only in the slot, or not in the slot. */
void led_slot_inputs_show(uint8_t slot)
{
    uint8_t empty = (uint8_t)(input_read(slot) << 1 | hub_input_read(slot));

    if (empty == 0)
        led_set(LED_FLASH_RED, slot);
    else if (empty == 1)
        led_set(LED_BLINK_RED, slot);
    else
        led_set(LED_STEADY_RED, slot);
}

void slot_led_set(uint8_t slot, uint8_t error)
{
    rt_kprintf("motor_id = %d, led set err %x\n", slot, error);
    switch (error) {
    case 0:
        led_set(LED_PULSE_BLUE, slot);
        break;
    case ERR_NOT_AT_HUB:
    case ERR_NOT_PAST_HUB:
        led_set(LED_BLINK_RED, slot);
        break;
    case ERR_EXTRUDE_2:
        led_set(input_read(slot) == FILAMENT_GONE ? LED_STEADY_RED : LED_FLASH_RED, slot);
        break;
    case ERR_NO_FILAMENT:
    case ERR_SLOT_OUT:
    case ERR_FILAMENT:
        led_set(LED_PULSE_RED, slot);
        break;
    case ERR_FEED_TIME:
    case ERR_FEED_TOO_FAR:
    case ERR_FEED_STILL:
    case ERR_BUFFER_NOT_FULL:
    case ERR_EXTRUDER:
    case ERR_RETRUDE_1:
    case ERR_MOTOR_BLOCK:
    case ERR_PULL_BACK_TIME:
    case ERR_MOTOR_LOAD:
    case ERR_SPEED:
    case ERR_ENWIND:
        led_set(LED_FLASH_RED, slot);
        break;
    case ERR_HUB_NOT_CLEAR:
    case 0x20:
        led_slot_inputs_show(slot);
        break;
    case ERR_SLOT_EMPTY:
    case 0x53:
        led_set(LED_STEADY_RED, slot);
        break;
    case ERR_ALL_OUT:
        led_set(LED_PULSE_ALL_RED, 0);
        break;
    }
}

/* led_test COLOUR SLOT WHAT: the line off or on, or ten pulses or double flashes. */
int led_test(int argc, char **argv)
{
    int red, slot, what = (int)argv;

    /* Without its arguments stock prints what the registers held; the compiler may not build on that. */
    __asm__("" : "=r"(red), "=r"(slot));
    if (argc >= 4) {
        slot = (uint8_t)atoi(argv[2]);
        red = (uint8_t)atoi(argv[1]);
        what = (uint8_t)atoi(argv[3]);
    }
    rt_kprintf("led_test col=%d id=%d, open=%d\n", red, slot, what);
    switch (what) {
    case 0:
    case 1:
        rt_pin_write(red ? g_led_pins[slot].red : g_led_pins[slot].blue, (uint8_t)what);
        break;
    case 2:
        for (uint8_t i = 0; i < TEST_ROUNDS; i++)
            led_pulse((uint8_t)slot, (uint8_t)red, PULSE_ROUNDS);
        break;
    case 3:
        for (uint8_t i = 0; i < TEST_ROUNDS; i++) {
            led_flash((uint8_t)slot, (uint8_t)red, FLASH_MS, FLASH_MS);
            led_flash((uint8_t)slot, (uint8_t)red, FLASH_MS, FLASH_REST_MS);
        }
        break;
    }
    return 0;
}
