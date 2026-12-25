/* cfs0 app: the input pins' mode and reads, a slot's hub input waited for or held low, the buffer limit bits, the
 * pull-back of every slot but one from the hub, and the shell command mbd_test. */
#include "app_l3up.h"

#define SLOT_WAIT_TRIES 20
#define HUB_LOW_MS 50
#define HUB_HIGH_READS 2

void input_pins_mode(uint8_t mode)
{
    for (uint8_t i = 0; i < INPUT_PINS; i++)
        rt_pin_mode(g_input_pins[i], mode);
}

int input_read(uint8_t line)
{
    return (uint8_t)rt_pin_read(g_input_pins[line]);
}

int hub_level_wait(uint8_t slot, int level)
{
    uint8_t tries = SLOT_WAIT_TRIES;

    while (tries-- != 0) {
        if (hub_input_read(slot) == level)
            return 0;
        rt_thread_mdelay(1);
    }
    return 1;
}

uint8_t hub_pin_low_50ms(uint8_t slot)
{
    uint8_t high = 0;
    uint32_t deadline = rt_tick_get();

    deadline += rt_tick_from_millisecond(HUB_LOW_MS);
    do {
        if (hub_input_read(slot))
            high++;
        else
            high = 0;
        if ((int32_t)(rt_tick_get() - deadline) >= 0)
            return 1;
        rt_thread_mdelay(1);
    } while (high < HUB_HIGH_READS);
    return 0;
}

/* The buffer limits as two bits, set while a pin reads low: BUF_LIMIT_2 (read first) bit 1, BUF_LIMIT_1 bit 0. */
int buffer_status(void)
{
    int empty = 1 - rt_pin_read(BUF_LIMIT_2_PIN);

    return (uint8_t)((1 - rt_pin_read(BUF_LIMIT_1_PIN)) | empty << 1);
}

/* Pulls every slot but skip back whose hub input is low (0, no filament left there); the first failure's code, and
 * its slot in g_slot_sel.fed. */
int other_slots_pull_back(int skip)
{
    for (int i = 0; i < CFS_SLOTS; i++) {
        if (i == skip || hub_input_read((uint8_t)i))
            continue;
        int error = cmd_parse_back_stage2((uint8_t)i);
        if (error) {
            g_slot_sel.fed = (uint8_t)i;
            return error;
        }
        led_idle_show();
    }
    return 0;
}

int mbd_test(int argc, char **argv)
{
    (void)argc;
    rt_kprintf("status = %d\n", input_read((uint8_t)atoi(argv[1])));
    return 0;
}
