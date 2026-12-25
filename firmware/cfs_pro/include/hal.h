/* CFS Pro main board: the drivers under Creality's program (src/hal/). Names are ours where the image has none.
 * GPLv3. */
#ifndef CFS_PRO_HAL_H
#define CFS_PRO_HAL_H

#include <rtthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The console's lines: colour, milliseconds since the start, level and tag, the text, colour off. */
int SEGGER_RTT_printf(unsigned channel, const char *fmt, ...);
#define log_printf SEGGER_RTT_printf
#define LOG_LINE(colour, level, tag, fmt, ...)                                                                         \
    log_printf(0, "\033[" colour "m[%lu][" level "/" tag "] " fmt "\r\n%s", rt_tick_get_millisecond(),                \
               ##__VA_ARGS__, "\033[0m")
#define LOG_E(tag, fmt, ...) LOG_LINE("2;31", "E", tag, fmt, ##__VA_ARGS__)
#define LOG_W(tag, fmt, ...) LOG_LINE("2;33", "W", tag, fmt, ##__VA_ARGS__)
#define LOG_I(tag, fmt, ...) LOG_LINE("2;32", "I", tag, fmt, ##__VA_ARGS__)
#define LOG_D(tag, fmt, ...) LOG_LINE("2;0", "D", tag, fmt, ##__VA_ARGS__)

/* A console command: the linker script collects these entries (0x08022888), the console walks them. */
struct console_command {
    const char *name;
    const char *usage;
    int (*run)(int argc, char **argv);
};
#define CONSOLE_COMMAND(cmd, text)                                                                                     \
    static const char cmd##_name[] __attribute__((used, section(".rodata.name"))) = #cmd;                             \
    static const char cmd##_usage[] __attribute__((used, section(".rodata.name"))) = text;                            \
    static const struct console_command cmd##_command __attribute__((used, section(".console_commands"))) = {          \
        cmd##_name, cmd##_usage, (int (*)(int, char **))cmd}

/* gpio.c: a pin is port * 16 + number, port A is 0 */
enum pin_mode {
    PIN_ANALOG,
    PIN_INPUT,
    PIN_PULL_DOWN,
    PIN_PULL_UP,
    PIN_OPEN_DRAIN,
    PIN_OUTPUT,
    PIN_ALT_OPEN_DRAIN,
    PIN_ALT_OUTPUT
};
enum pin_edge { PIN_RISING = 1, PIN_FALLING, PIN_BOTH_EDGES };
void rt_pin_mode(uint8_t pin, uint8_t mode);
void rt_pin_write(uint8_t pin, uint8_t value);
void rt_pin_toggle(uint8_t pin);
uint8_t rt_pin_read(uint8_t pin);
void pin_irq_attach(uint8_t pin, void (*handler)(void *), void *arg);
void pin_irq_enable(uint8_t pin, uint16_t edge);
void pin_irq_disable(uint8_t pin);

/* pwm.c: timer 0 to 7, channel 0 to 3; periods and pulses in ns */
void pwm_deinit(uint8_t timer);
void pwm_init(uint8_t timer, uint16_t channel, uint32_t period);
void pwm_set(uint8_t timer, uint16_t channel, uint32_t period, uint32_t pulse);
void pwm_enable(uint8_t timer, uint16_t channel, uint8_t complementary, uint8_t on);

/* adc.c */
int adc_start(uint8_t adc, uint8_t channel);
uint32_t adc_read(uint8_t adc, uint8_t channel);
int adc_stop(uint8_t adc);
float adc_mcu_temperature(void);

/* i2c.c: a bus on two pins; a device's address stands shifted left by one */
#define I2C_IGNORE_NACK (1 << 5)
#define I2C_READ_WITHOUT_ACK (1 << 6)
struct soft_i2c {
    uint16_t delay_us;
    uint16_t stretch;
    uint16_t address;
    uint16_t flags;
    uint16_t sda;
    uint16_t scl;
};
int soft_i2c_write(struct soft_i2c *bus, const uint8_t *data, int size);
int soft_i2c_read(struct soft_i2c *bus, uint8_t *data, int size);

/* hwtimer.c */
enum hwtimer_mode { HWTIMER_ONCE = 1, HWTIMER_PERIODIC };
void hwtimer_init(uint32_t id);
void hwtimer_start(uint32_t id, uint32_t us, int mode);
void hwtimer_stop(uint32_t id);

/* heat.c: chamber 0 is the left one, 1 the right one */
#define HEAT_CHAMBERS 2
void heat_init(void);
void heat_ptc_start(uint8_t ch, uint8_t power);
void heat_ptc_stop(uint8_t ch);
void heat_fan_start(uint8_t ch, uint8_t power);
void heat_fan_stop(uint8_t ch);
void heat_dry_start(uint8_t ch);
void heat_dry_stop(uint8_t ch);
void heat_case_fan_off(void);
void heat_case_fan_on(void);
int16_t heat_ntc_get(uint8_t ch);
bool heat_ac_connected(void);
uint16_t heat_fan_rpm(uint8_t ch);
float heat_mcu_temperature(void);
void heat_ptc_timer_start(void);
void heat_ptc_timer_stop(void);

#endif
