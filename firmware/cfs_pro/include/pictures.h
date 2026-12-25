/* CFS Pro main board: Creality's digits and pictures, 0x0801f2ae-0x080229bc of cfs6_236. They are not in this
 * repository: the link takes them from the user's image. One bit a pixel, or RGB565 with the high byte first. */
#ifndef CFS_PRO_PICTURES_H
#define CFS_PRO_PICTURES_H

#include <stdint.h>

extern const uint8_t bits_large_digits[10][24 * 41 / 8];
extern const uint8_t bits_large_e[24 * 41 / 8];
extern const uint8_t bits_colon[8 * 14 / 8];
extern const uint8_t bits_small_digits[10][24 * 30 / 8];
extern const uint8_t bits_swirl[40 * 36 / 8];
extern const uint8_t bits_hot[56 * 50 / 8];
extern const uint8_t bits_lamp[16 * 14 / 8];
extern const uint8_t picture_percent[22 * 53 * 2];
extern const uint8_t picture_celsius[22 * 31 * 2];
extern const uint8_t picture_wet[18 * 23 * 2];
extern const uint8_t picture_dry[18 * 23 * 2];
extern const uint8_t picture_medium[18 * 23 * 2];
extern const uint8_t picture_thermometer[17 * 32 * 2];

#endif
