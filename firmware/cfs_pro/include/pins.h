/* CFS Pro main board: which pin and which converter channel each motor, switch, sensor and heater has (pins.c). A pin
 * is port * 16 + number, port A is 0. GPLv3. */
#ifndef CFS_PRO_PINS_H
#define CFS_PRO_PINS_H

#include <stdint.h>

struct bdc_board {
    uint8_t forward;
    uint8_t backward;
    uint8_t fault;
    uint8_t adc_channel;
};

struct heat_pins {
    char name[8];
    uint8_t ptc;
    uint8_t dry_fan;
    uint8_t fan_power;
    uint8_t fan_fg;
    uint8_t fan_timer;
    uint8_t fan_channel;
    uint8_t ntc;
    uint8_t ntc_adc;
};

struct sensor_pins {
    uint8_t sda;
    uint8_t scl;
};

extern const struct bdc_board bdc_board[4];
extern const uint8_t feed_pins[4];
extern const struct heat_pins heat_pins[2];
extern const uint8_t hub_channels[4];
extern const uint8_t hub_pins[4];
extern const struct sensor_pins sensor_pins[4];

#endif
