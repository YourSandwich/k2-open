/* cfs0 app: the BL24C16 EEPROM's software I2C steps eeprom.c builds its accesses from: stop, NACK, ACK, one byte
 * out and start, on SCL 69 and SDA 70. */
#include "app_l3up.h"

#define EEPROM_SCL 69
#define EEPROM_SDA 70
#define PIN_MODE_OUTPUT_OD 4

void eeprom_i2c_stop(void)
{
    rt_pin_mode(EEPROM_SDA, PIN_MODE_OUTPUT_OD);
    rt_pin_write(EEPROM_SCL, 0);
    rt_pin_write(EEPROM_SDA, 0);
    rt_hw_us_delay(1);
    rt_pin_write(EEPROM_SCL, 1);
    rt_pin_write(EEPROM_SDA, 1);
    rt_hw_us_delay(1);
}

void eeprom_i2c_nack(void)
{
    rt_pin_write(EEPROM_SCL, 0);
    rt_pin_mode(EEPROM_SDA, PIN_MODE_OUTPUT_OD);
    rt_pin_write(EEPROM_SDA, 1);
    rt_hw_us_delay(1);
    rt_pin_write(EEPROM_SCL, 1);
    rt_hw_us_delay(1);
    rt_pin_write(EEPROM_SCL, 0);
}

void eeprom_i2c_ack(void)
{
    rt_pin_write(EEPROM_SCL, 0);
    rt_pin_mode(EEPROM_SDA, PIN_MODE_OUTPUT_OD);
    rt_pin_write(EEPROM_SDA, 0);
    rt_hw_us_delay(1);
    rt_pin_write(EEPROM_SCL, 1);
    rt_hw_us_delay(1);
    rt_pin_write(EEPROM_SCL, 0);
}

void eeprom_i2c_write_byte(uint8_t byte)
{
    rt_pin_mode(EEPROM_SDA, PIN_MODE_OUTPUT_OD);
    rt_pin_write(EEPROM_SCL, 0);
    for (int bit = 0; bit < 8; bit++) {
        rt_pin_write(EEPROM_SDA, (byte & 0x80) != 0);
        byte = (uint8_t)(byte << 1);
        rt_pin_write(EEPROM_SCL, 1);
        rt_hw_us_delay(1);
        rt_pin_write(EEPROM_SCL, 0);
        rt_hw_us_delay(1);
    }
}

void eeprom_i2c_start(void)
{
    rt_pin_mode(EEPROM_SDA, PIN_MODE_OUTPUT_OD);
    rt_pin_write(EEPROM_SDA, 1);
    rt_pin_write(EEPROM_SCL, 1);
    rt_hw_us_delay(1);
    rt_pin_write(EEPROM_SDA, 0);
    rt_hw_us_delay(1);
    rt_pin_write(EEPROM_SCL, 0);
}
