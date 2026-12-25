/* The motor app's space-vector PWM object for the two-phase motor's four legs (our name; fields at stock's offsets,
 * named by their use in 0x885e-0x8e30). GPLv3. */
#ifndef SVPWM_H
#define SVPWM_H

#include <stdint.h>

typedef struct Svpwm Svpwm;

struct Svpwm {
    uint16_t direct_mode;
    uint16_t mode;
    uint16_t bias_en;
    uint16_t sa;
    uint16_t sb;
    uint16_t sx;
    uint16_t sy;
    uint16_t sector;
    uint32_t u32_10;
    float bias_cfg;
    float ratio;
    float in_a;
    float in_b;
    float duty[4];
    float bias;
    float lo_a;
    float r_a;
    float lo_b;
    float r_b;
    float x;
    float y;
    float b;
    float a;
    float t1;
    float t2;
    float t0;
    float ta;
    float tb;
    float tc;
    float leg[4];
    void (*init)(Svpwm *self);
    void (*limit)(Svpwm *self);
    void (*modulate)(Svpwm *self);
    void (*direct)(Svpwm *self);
};

void svpwm_nop(Svpwm *self);
void svpwm_update(Svpwm *self);
void svpwm_direct(Svpwm *self);
void svpwm_direct_inv(Svpwm *self);
void svpwm_direct_ratio(Svpwm *self);
void svpwm_limit(Svpwm *self);
void svpwm_nop2(Svpwm *self);
void svpwm_init(Svpwm *self);

#endif
