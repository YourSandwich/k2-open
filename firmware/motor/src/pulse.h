/* The motor app's STEP-input counter object (our name; fields at stock's offsets, named by their use in 0x7c70-0x7e16).
 * GPLv3. */
#ifndef PULSE_H
#define PULSE_H

#include <stdint.h>
#include "mcu.h"

typedef struct Pulse Pulse;

struct Pulse {
    Mcu *mcu;
    int16_t dir;
    uint16_t period;
    uint16_t microsteps;
    uint16_t correct_en;
    uint16_t correct_calls;
    uint16_t correct_base;
    uint16_t wrap_en;
    uint16_t correct_neg;
    uint16_t dir_prev;
    uint16_t hold;
    uint16_t hold_prev;
    uint16_t correct_state;
    uint16_t correct_count;
    uint8_t unread_1e[0x20 - 0x1e];
    int32_t raw;
    int32_t raw_last;
    int32_t delta;
    int32_t pos;
    int32_t turns;
    int32_t correct_ref;
    int32_t correct;
    int32_t modulus;
    float rad_per_count;
    float out;
    int64_t total_seen;
    int64_t total;
    void (*init)(Pulse *self);
    void (*rescale)(Pulse *self);
    void (*set_angle)(Pulse *self, float angle);
    float (*update)(Pulse *self);
};

float pulse_update(Pulse *self);
void pulse_rescale(Pulse *self);
void pulse_set_angle(Pulse *self, float angle);
void pulse_init(Pulse *self);

#endif
