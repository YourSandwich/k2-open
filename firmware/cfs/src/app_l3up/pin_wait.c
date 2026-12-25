/* cfs0 app: reads and waits on input_read and buffer_status: a slot's material present, the input pins' pull-up init,
 * the slot level wait, a slot held high, the buffer status wait against its targets. */
#include "app_l3up.h"

#define PIN_MODE_INPUT_PULLUP 2
#define SLOT_WAIT_TRIES 20
#define SLOT_HIGH_MS 50
#define SLOT_HIGH_READS 2
#define BUFFER_MATCHES 10

uint8_t slot_has_filament(uint8_t slot)
{
    return input_read(slot) == 0;
}

int input_pins_init(void)
{
    input_pins_mode(PIN_MODE_INPUT_PULLUP);
    return 0;
}

int slot_level_wait(uint8_t slot, int level)
{
    uint8_t tries = SLOT_WAIT_TRIES;

    while (tries-- != 0) {
        if (input_read(slot) == level)
            return 0;
        rt_thread_mdelay(1);
    }
    return 1;
}

uint8_t slot_pin_low_50ms(uint8_t slot)
{
    uint8_t high = 0;
    uint32_t deadline = rt_tick_get();

    deadline += rt_tick_from_millisecond(SLOT_HIGH_MS);
    do {
        if (input_read(slot))
            high++;
        else
            high = 0;
        if ((int32_t)(rt_tick_get() - deadline) >= 0)
            return 1;
        rt_thread_mdelay(1);
    } while (high < SLOT_HIGH_READS);
    return 0;
}

int buffer_wait(uint8_t index, uint32_t ms)
{
    uint8_t matches = BUFFER_MATCHES;

    while (ms-- != 0) {
        int status = buffer_status();

        if (g_buffer_targets[index] == status) {
            if (--matches == 0)
                return 0;
        } else {
            matches = BUFFER_MATCHES;
        }
        rt_thread_mdelay(1);
    }
    return 1;
}
