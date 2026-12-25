/* CFS Pro main board: the pins of its parts, 0x08022667-0x080226aa of cfs6_236. GPLv3. */
#include "pins.h"

const struct bdc_board bdc_board[4] = {{60, 61, 17, 9}, {62, 63, 16, 8}, {40, 41, 37, 15}, {38, 39, 36, 14}};
const uint8_t feed_pins[4] = {32, 33, 34, 35};
const struct heat_pins heat_pins[2] = {
    {"A", 72, 30, 74, 76, 0, 1, 6, 6},
    {"B", 73, 31, 77, 79, 0, 3, 7, 7},
};
const uint8_t hub_channels[4] = {1, 2, 3, 4};
const uint8_t hub_pins[4] = {1, 2, 3, 4};
const struct sensor_pins sensor_pins[4] = {{20, 19}, {59, 58}, {27, 26}, {70, 69}};
