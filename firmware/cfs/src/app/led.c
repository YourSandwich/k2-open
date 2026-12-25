/* cfs0 app: the slot LEDs' request (0x20000520) beside the box's copy of the mode (box +4). */
#include "app.h"

void led_set(uint8_t mode, uint8_t arg)
{
    if (mode) {
        g_box.led_mode = mode;
        g_led.arg = arg;
    }
    g_led.mode = mode;
    g_led.showing = 0;
}
