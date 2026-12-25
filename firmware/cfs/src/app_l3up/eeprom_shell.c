/* cfs0 app: bl24cxx, the shell command that starts, checks, reads and writes the EEPROM, and that leaves its bus stuck
 * inside a read on purpose or frees it again. */
#include "app_l3up.h"

#define EEPROM_SCL 69
#define EEPROM_SDA 70
#define EEPROM_WRITE 0xa0
#define EEPROM_READ 0xa1
#define PIN_MODE_INPUT 1
#define PIN_MODE_OUTPUT_OD 4
#define UNSTICK_CLOCKS 10

/* Clocks until the EEPROM lets the data line go, then ends with a stop. */
static void bus_unstick(void)
{
    rt_pin_mode(EEPROM_SDA, PIN_MODE_INPUT);
    rt_pin_mode(EEPROM_SCL, PIN_MODE_OUTPUT_OD);
    rt_pin_write(EEPROM_SCL, 1);
    for (uint8_t i = 0; i < UNSTICK_CLOCKS; i++) {
        if (rt_pin_read(EEPROM_SDA)) {
            rt_pin_mode(EEPROM_SDA, PIN_MODE_OUTPUT_OD);
            eeprom_i2c_stop();
            return;
        }
        rt_pin_write(EEPROM_SCL, 0);
        rt_hw_us_delay(1);
        rt_pin_write(EEPROM_SCL, 1);
        rt_hw_us_delay(1);
    }
}

/* Reads until a zero bit holds the data line low and resets the chip there, which leaves the EEPROM in mid-read. */
static void bus_stick(uint16_t addr)
{
    eeprom_i2c_start();
    eeprom_i2c_write_byte(EEPROM_WRITE);
    eeprom_i2c_ack_wait();
    eeprom_i2c_write_byte((uint8_t)addr);
    eeprom_i2c_ack_wait();
    eeprom_i2c_start();
    eeprom_i2c_write_byte(EEPROM_READ);
    eeprom_i2c_ack_wait();
    rt_pin_mode(EEPROM_SDA, PIN_MODE_INPUT);
    for (uint32_t bit = 0; bit < 8; bit++) {
        rt_pin_write(EEPROM_SCL, 0);
        rt_hw_us_delay(1);
        rt_pin_write(EEPROM_SCL, 1);
        if (rt_pin_read(EEPROM_SDA) == 0) {
            rt_hw_cpu_reset();
            for (;;) {
            }
        }
        rt_hw_us_delay(1);
    }
    eeprom_i2c_nack();
    eeprom_i2c_stop();
}

static void usage_print(void)
{
    rt_kprintf("Usage: \n");
    rt_kprintf("bl24cxx init                            - init bl24cxx\n");
    rt_kprintf("bl24cxx capacity                        - bl24cxx get capacity\n");
    rt_kprintf("bl24cxx ready                           - bl24cxx is ready?\n");
    rt_kprintf("bl24cxx deadlock <address>              - bl24cxx deadlock\n");
    rt_kprintf("bl24cxx undeadlock                      - bl24cxx undeadlock\n");
    rt_kprintf("bl24cxx write <address> <write_byte>    - bl24cxx write one byte\n");
    rt_kprintf("bl24cxx read <address>                  - bl24cxx read one byte\n");
}

void bl24cxx(int argc, char **argv)
{
    if (argc <= 1) {
        usage_print();
    } else if (strcmp(argv[1], "init") == 0) {
        g_eeprom_shell_ready = 1;
        eeprom_bus_init();
    } else if (strcmp(argv[1], "ready") == 0) {
        rt_kprintf("bl24cxx_is_ready:%d\n", eeprom_bus_check());
    } else if (strcmp(argv[1], "undeadlock") == 0) {
        bus_unstick();
    } else if (g_eeprom_shell_ready == 0) {
        rt_kprintf("Please using 'bl24cxx init' first.\n");
    } else if (strcmp(argv[1], "deadlock") == 0) {
        if (argc >= 3)
            bus_stick((uint16_t)atoi(argv[2]));
    } else if (strcmp(argv[1], "capacity") == 0) {
        rt_kprintf("bl24cxx_get_capacity:%d\n", 2048);
    } else if (strcmp(argv[1], "write") == 0) {
        if (argc < 4) {
            usage_print();
            return;
        }
        uint16_t addr = (uint16_t)atoi(argv[2]);
        uint8_t byte = (uint8_t)atoi(argv[3]);
        eeprom_write(addr, &byte, 1);
        rt_kprintf("bl24cxx_write_bytes:address=%d, data=%d\n", addr, byte);
    } else if (strcmp(argv[1], "read") == 0 && argc >= 3) {
        uint16_t addr = (uint16_t)atoi(argv[2]);
        uint8_t byte = 0;
        eeprom_read(addr, &byte, 1);
        rt_kprintf("bl24cxx_read_bytes:address=%d, data=%d\n", addr, byte);
    } else {
        usage_print();
    }
}
