/* The motor app's driver-board object, stock's `drv` (0x20000968, sys+0x8): fields and methods at stock's offsets,
 * named after the parameter table where it names them (notes/boards/mot_023.md, "Parameters"). GPLv3. */
#ifndef DRV_H
#define DRV_H

#include <stdint.h>
#include "mcu.h"

typedef struct Drv Drv;

/* The entries of the board's pin table (Pin: number and mode code) the code names. */
enum {
    DRV_IO_LED = 0,
    DRV_IO_PIN_088 = 5,
    DRV_IO_PIN_108 = 21,
    DRV_IO_DIR = 22,
    DRV_IO_EN = 23,
    DRV_IO_STALL = 24,
    DRV_IO_PIN_128 = 25,
    DRV_IO_PIN_138 = 27,
};

struct Drv {
    Mcu *mcu;
    uint16_t enabled;
    int16_t current_sign;
    int16_t adc_cal_skip;
    int16_t adc_cal_n;
    uint16_t ia_offset;
    uint16_t ib_offset;
    int16_t ia_raw;
    int16_t ib_raw;
    uint32_t blink_calls;
    uint32_t blink_count;
    float power_supply_V;
    float R_of_current_sample_ohm;
    float adc_vref;
    float vbus_ratio;
    float amp_gain;
    float blink_period_s;
    float R_add;
    float f_38;
    float f_3c;
    float f_40;
    float f_44;
    float vbus_V;
    float mcu_temp;
    float duty[4];
    Pin io[32];
    void (*construct)(Drv *self);
    void (*blink)(Drv *self);
    void (*apply_duties)(Drv *self);
    void (*pin_128_high)(Drv *self);
    void (*pin_128_low)(Drv *self);
    uint8_t (*init)(Drv *self);
    uint8_t unread_178[0x17c - 0x178];
    float (*adc_to_amps)(Drv *self, int16_t raw);
    float (*current_a)(Drv *self);
    float (*current_b)(Drv *self);
    float (*read_vbus)(Drv *self);
    float (*read_mcu_temp)(Drv *self);
};

void drv_blink(Drv *self);
float drv_adc_to_amps(Drv *self, int16_t raw);
float drv_current_a(Drv *self);
float drv_current_b(Drv *self);
void drv_pin_128_high(Drv *self);
void drv_pin_128_low(Drv *self);
float drv_read_vbus(Drv *self);
float drv_read_mcu_temp(Drv *self);
void drv_apply_duties(Drv *self);
uint8_t drv_init(Drv *self);
void drv_construct(Drv *self);

#endif
