/* cfs0 app: single output pins: lcd_blink_test's PB0 step, a slot's LED line. */
#include "app_l3up.h"

#define PIN_PB0 16

void output_b0_set(uint8_t on)
{
    rt_pin_write(PIN_PB0, on == 1);
}

void slot_led_line(uint8_t slot, uint8_t red, uint8_t on)
{
    rt_pin_write(red ? g_led_pins[slot].red : g_led_pins[slot].blue, on == 1);
}
