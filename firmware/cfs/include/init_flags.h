/* What each driver's start-up found (cfs0): 0 is good. hardware_init_info names the first six and the bus sends them;
 * a header of its own because des_fm15.h and app_l3up.h, which both use it, exclude each other. GPLv3. */
#ifndef CFS0_INIT_FLAGS_H
#define CFS0_INIT_FLAGS_H

#include <stdint.h>

#define INIT_FLAGS_SENT 6

struct init_flags {
    uint8_t eeprom;
    uint8_t aht10;
    uint8_t wheel;
    uint8_t buffer;
    uint8_t rfid[2];
    uint8_t lcd;
    uint8_t feeder_pwm;
    uint8_t feeder_pwm_2;
    uint8_t feeder_adc[4];
    uint8_t hub_pwm;
};

_Static_assert(sizeof(struct init_flags) == 14, "struct init_flags follows the image");

extern struct init_flags g_init_flags;

#endif
