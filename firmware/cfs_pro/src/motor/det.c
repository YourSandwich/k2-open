/* CFS Pro main board: where filament is: a switch at each feeder and an analog sensor at each hole of the hub,
 * 0x0800ec44-0x0800eefb of cfs6_236. GPLv3. */
#include "app.h"
#include "pins.h"

#define TRIES 50
#define HUB_FILAMENT 3164

void det_init(void)
{
    for (uint8_t i = 0; i < SLOTS; i++) {
        rt_pin_mode(feed_pins[i], PIN_INPUT);
        rt_pin_mode(hub_pins[i], PIN_INPUT);
    }
}

uint8_t feed_det_read(void)
{
    uint8_t mask = 0;

    for (int i = 0; i < SLOTS; i++) {
        if (rt_pin_read(feed_pins[i]) == 0)
            mask |= 1 << i;
    }
    return mask;
}

/* One bit a slot. */
uint8_t feed_det_get(void)
{
    uint8_t last;
    uint8_t mask = feed_det_read();
    uint16_t tries = TRIES;

    do {
        rt_thread_mdelay(10);
        last = mask;
        mask = feed_det_read();
    } while (last != mask && --tries);
    return mask;
}

uint32_t hub_det_adc(uint8_t ch)
{
    uint8_t channel = hub_channels[ch];
    uint32_t value;

    rt_enter_critical();
    adc_start(0, channel);
    value = adc_read(0, channel);
    adc_stop(0);
    rt_exit_critical();
    return value;
}

uint8_t hub_det_has(uint8_t ch)
{
    if (ch >= SLOTS)
        return 0;
    return hub_det_adc(ch) > HUB_FILAMENT;
}

uint8_t hub_det_read(void)
{
    uint8_t mask = 0;

    for (int i = 0; i < SLOTS; i++) {
        if (hub_det_adc(i) > HUB_FILAMENT)
            mask |= 1 << i;
    }
    return mask;
}

uint8_t hub_det_get(void)
{
    uint8_t last;
    uint8_t mask = hub_det_read();
    uint16_t tries = TRIES;

    do {
        rt_thread_mdelay(10);
        last = mask;
        mask = hub_det_read();
    } while (last != mask && --tries);
    return mask;
}

static int det(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0) {
            det_init();
            log_printf(0, "detect init\n");
            return 0;
        }
        if (strcmp(argv[1], "feed") == 0) {
            uint8_t mask = feed_det_get();

            for (int i = 0; i < SLOTS; i++)
                log_printf(0, "CH%d %s \n", i + 1, mask >> i & 1 ? "has" : "not");
            log_printf(0, "\n");
            return 0;
        }
        if (strcmp(argv[1], "gear") == 0) {
            log_printf(0, "gear det disabled (CONFIG_HAS_GEAR_DET=n)\n");
            return 0;
        }
        if (strcmp(argv[1], "hub") == 0) {
            uint8_t mask = hub_det_get();

            for (int i = 0; i < SLOTS; i++)
                log_printf(0, "CH%d %s \n", i + 1, mask >> i & 1 ? "has" : "not");
            log_printf(0, "\n");
            return 0;
        }
        if (strcmp(argv[1], "hub_adc") == 0) {
            for (int i = 0; i < SLOTS; i++) {
                float volts = hub_det_adc(i) * 3.3f / 4096;

                log_printf(0, "CH%d volt = %d.%02dV ", i + 1, (uint32_t)volts, (uint32_t)(volts * 100) % 100);
            }
            log_printf(0, "\n");
        }
        return 0;
    }
    log_printf(0, "Usage: \n");
    log_printf(0, "det <init>  --init\n");
    log_printf(0, "det <feed>   --feed detect\n");
    log_printf(0, "det <gear>   --gear detect\n");
    log_printf(0, "det <hub>   --hub detect\n");
    log_printf(0, "det <hub_adc>   --get adc voltage\n");
    return 0;
}
CONSOLE_COMMAND(det, "det [init/feed/gear/hub/hub_adc]");
