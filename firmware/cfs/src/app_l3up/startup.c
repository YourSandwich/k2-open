/* cfs0 app: main, which RT-Thread's main thread runs: the drivers' start, the serial number, the six threads and the
 * stored mode (cfs0_153.md section 4); the secure chip's check, the firmware's version line
 * and the shell command that prints what the start-up found. */
#include "app_l3up.h"

/* The board ties one of these to high when it carries the FM15L013. */
#define SECURE_CHIP_PIN_1 58
#define SECURE_CHIP_PIN_2 59
#define PIN_INPUT_PULLDOWN 3
#define THREAD_TICKS 10
#define DB_KEY_MODE 6

void secure_chip_detect(void)
{
    rt_pin_mode(SECURE_CHIP_PIN_1, PIN_INPUT_PULLDOWN);
    rt_pin_mode(SECURE_CHIP_PIN_2, PIN_INPUT_PULLDOWN);
    if (rt_pin_read(SECURE_CHIP_PIN_1) || rt_pin_read(SECURE_CHIP_PIN_2)) {
        rt_kprintf("hardware version: secure encryption chip fm15l013\n");
        g_secure_chip = 1;
    } else {
        rt_kprintf("hardware version: No secure encryption chip\n");
        g_secure_chip = 0;
    }
}

void firmware_version_print(void)
{
    rt_kprintf("MF003 V%d.%d.%d build %s %s\n", 1, 5, 3, "Sep  2 2026", "09:24:00");
}

int main(void)
{
    box_init();
    db_key_check();
    slot_outputs_reset();
    table_200001ec_init();
    if (aht10_init() != 0)
        g_init_flags.aht10 = 1;
    rt_kprintf("main init\n");
    secure_chip_detect();
    if (g_secure_chip)
        fm15_detect();
    else
        rfid_readers_reset();
    eeprom_bus_init();
    __aeabi_memclr4(g_serial, SERIAL_BYTES);
    eeprom_read(0, (uint8_t *)g_serial, SERIAL_BYTES);
    rt_kprintf("sn_information=%s\n", g_serial);

    rt_thread_init(&g_heartbeat_thread, "heartbeat", heartbeat_thread, NULL, g_heartbeat_stack,
                   sizeof g_heartbeat_stack, 11, THREAD_TICKS);
    rt_thread_startup(&g_heartbeat_thread);
    rt_thread_init(&g_preload_thread, "preload", preload_thread, NULL, g_preload_stack, sizeof g_preload_stack, 8,
                   THREAD_TICKS);
    rt_thread_startup(&g_preload_thread);
    rt_thread_init(&g_rs485_thread, "rs485", rs485_thread, NULL, g_rs485_stack, sizeof g_rs485_stack, 8, THREAD_TICKS);
    rt_thread_startup(&g_rs485_thread);
    rt_thread_init(&g_lcd_thread, "lcd", lcd_thread, NULL, g_lcd_stack, sizeof g_lcd_stack, 11, THREAD_TICKS);
    rt_thread_startup(&g_lcd_thread);
    rt_thread_init(&g_led_thread, "led", led_thread, NULL, g_led_stack, sizeof g_led_stack, 11, THREAD_TICKS);
    rt_thread_startup(&g_led_thread);
    rt_thread_init(&g_print_check_thread, "print_check", print_check_thread, NULL, g_print_check_stack,
                   sizeof g_print_check_stack, 12, THREAD_TICKS);
    rt_thread_startup(&g_print_check_thread);

    const uint8_t *stored = database_get_value(DB_KEY_MODE);
    uint8_t mode = *stored;
    rt_kprintf("current mode = %d\n", mode);
    mode_start(mode);
    preload_mode_run();
    for (;;)
        rt_thread_mdelay(1000);
}

int hardware_init_info(void)
{
    rt_kprintf("eeprom_init_flag: %d\n", g_init_flags.eeprom);
    rt_kprintf("AHTxx_init_flag: %d\n", g_init_flags.aht10);
    rt_kprintf("odometer_magnetic_init_flag: %d\n", g_init_flags.wheel);
    rt_kprintf("Buffer_init_flag: %d\n", g_init_flags.buffer);
    rt_kprintf("rfid_init_flag[0]: %d; rfid_init_flag[1]: %d\n", g_init_flags.rfid[0], g_init_flags.rfid[1]);
    return 0;
}
