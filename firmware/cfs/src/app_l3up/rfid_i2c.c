/* cfs0 app: the two RFID readers' software I2C on the pins in g_rfid_pins: their set-up, and the start, stop and bytes
 * of each register access rfid.c makes. */
#include "app_l3up.h"

#define RFID_READERS 2
#define PIN_MODE_OUTPUT 0
#define PIN_MODE_INPUT 1
#define READ_REST_US 10
/* The APB2 enable register's bit 3 in cfs0.h's RCU_REGIDX_BIT form; the app does not include the SPL header. */
#define RFID_PINS_CLOCK ((0x18u << 6) | 3u)

void rfid_i2c_init(uint8_t reader)
{
    rcu_periph_clock_enable(RFID_PINS_CLOCK);
    rt_pin_mode(g_rfid_pins[reader].scl, PIN_MODE_OUTPUT);
    rt_pin_mode(g_rfid_pins[reader].sda, PIN_MODE_OUTPUT);
    rt_pin_write(g_rfid_pins[reader].scl, 1);
    rt_pin_write(g_rfid_pins[reader].sda, 1);
}

void rfid_i2c_start(uint8_t reader)
{
    if (reader >= RFID_READERS)
        return;
    rt_hw_us_delay(1);
    rt_pin_write(g_rfid_pins[reader].sda, 0);
    rt_hw_us_delay(1);
    rt_pin_write(g_rfid_pins[reader].scl, 0);
    rt_hw_us_delay(1);
}

void rfid_i2c_stop(uint8_t reader)
{
    if (reader >= RFID_READERS)
        return;
    rt_pin_write(g_rfid_pins[reader].sda, 0);
    rt_hw_us_delay(1);
    rt_pin_write(g_rfid_pins[reader].scl, 1);
    rt_hw_us_delay(1);
    rt_pin_write(g_rfid_pins[reader].sda, 1);
}

void rfid_sda_out(uint8_t reader)
{
    rt_pin_mode(g_rfid_pins[reader].sda, PIN_MODE_OUTPUT);
}

void rfid_sda_in(uint8_t reader)
{
    rt_pin_mode(g_rfid_pins[reader].sda, PIN_MODE_INPUT);
}

void rfid_i2c_write_byte(uint8_t reader, uint8_t byte, uint8_t *nack)
{
    const struct rfid_i2c_pins *pins = &g_rfid_pins[reader];

    rfid_sda_out(reader);
    for (uint8_t bit = 0; bit < 8; bit++) {
        rt_pin_write(pins->sda, (byte & 0x80) != 0);
        rt_pin_write(pins->scl, 1);
        rt_hw_us_delay(1);
        rt_pin_write(pins->scl, 0);
        rt_pin_write(pins->sda, 0);
        byte = (uint8_t)(byte << 1);
        rt_hw_us_delay(1);
    }
    rfid_sda_in(reader);
    rt_pin_write(pins->scl, 1);
    rt_hw_us_delay(1);
    *nack = (uint8_t)rt_pin_read(pins->sda);
    rt_pin_write(pins->scl, 0);
    rfid_sda_out(reader);
    rt_pin_write(pins->sda, 0);
}

/* Stock puts the acknowledge level on the clock instead of the data line (notes/issues/cfs_firmware.md). */
void rfid_i2c_read_byte(uint8_t reader, uint8_t *out, int more)
{
    const struct rfid_i2c_pins *pins = &g_rfid_pins[reader];
    uint8_t byte = 0;

    rfid_sda_in(reader);
    for (uint8_t bit = 0; bit < 8; bit++) {
        byte = (uint8_t)(byte << 1);
        rt_pin_write(pins->scl, 1);
        rt_hw_us_delay(1);
        byte |= (uint8_t)rt_pin_read(pins->sda);
        rt_pin_write(pins->scl, 0);
        rt_hw_us_delay(READ_REST_US);
    }
    *out = byte;
    rt_pin_write(pins->scl, more != 0);
    rfid_sda_out(reader);
    rt_pin_write(pins->scl, 1);
    rt_hw_us_delay(1);
    rt_pin_write(pins->scl, 0);
}
