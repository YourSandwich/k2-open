/* cfs0 app: the BL24C16 EEPROM's ACK wait after a byte out: SDA read with SCL high, 1 us apart, until it reads low
 * or the tries run out, which ends the access with a stop. */
#include "app_l3up.h"

#define EEPROM_SCL 69
#define EEPROM_SDA 70
#define PIN_MODE_INPUT 1
#define EEPROM_ACK_TRIES 250

int eeprom_i2c_ack_wait(void)
{
    uint16_t tries = 0;

    rt_pin_mode(EEPROM_SDA, PIN_MODE_INPUT);
    rt_pin_write(EEPROM_SCL, 1);
    for (;;) {
        rt_hw_us_delay(1);
        if (rt_pin_read(EEPROM_SDA) == 0)
            break;
        if (++tries > EEPROM_ACK_TRIES) {
            eeprom_i2c_stop();
            return 1;
        }
    }
    rt_pin_write(EEPROM_SCL, 0);
    return 0;
}
