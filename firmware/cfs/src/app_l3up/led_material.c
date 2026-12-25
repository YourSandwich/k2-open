/* cfs0 app: the slots' LED lines from their material inputs: every slot but one, and all four with the LED status
 * when none reads present. */
#include "app_l3up.h"

#define LED_BLUE 0
#define LED_RED 1
#define LED_MODE_NONE_PRESENT 1

void led_lines_others(uint8_t skip)
{
    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        if (slot == skip)
            continue;
        slot_led_line(slot, LED_BLUE, input_read(slot) == 0);
        slot_led_line(slot, LED_RED, 0);
    }
}

void led_lines_all(void)
{
    uint8_t empty = 0;

    for (uint8_t slot = 0; slot < CFS_SLOTS; slot++) {
        slot_led_line(slot, LED_RED, 0);
        if (input_read(slot) != 0) {
            slot_led_line(slot, LED_BLUE, 0);
            empty++;
        } else {
            slot_led_line(slot, LED_BLUE, 1);
        }
    }
    if (empty == CFS_SLOTS)
        led_set(LED_MODE_NONE_PRESENT, 0);
}
