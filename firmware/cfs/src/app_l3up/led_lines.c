/* cfs0 app: every slot's LED lines at once, and the LED status picked from the slots' material inputs. */
#include "app_l3up.h"

#define LED_MODE_NONE_PRESENT 1
#define LED_MODE_SLOT_PRESENT 2

void led_line_all(uint8_t led, uint8_t on)
{
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++)
        slot_led_line(slot, led, on);
}

void led_lines_off(void)
{
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        slot_led_line(slot, 0, 0);
        slot_led_line(slot, 1, 0);
    }
}

void led_idle_show(void)
{
    g_byte_20000524 = 0;
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        if (input_read(slot) == 0) {
            led_set(LED_MODE_SLOT_PRESENT, slot);
            return;
        }
    }
    led_set(LED_MODE_NONE_PRESENT, 0);
}
