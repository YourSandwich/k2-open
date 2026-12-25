/* ADRC's fhan tracking differentiator object of the motor app (our name; fields at stock's offsets, named after Han's
 * fhan(x1, x2, r, h) by their use in 0x8ffe-0x918e). GPLv3. */
#ifndef FHAN_H
#define FHAN_H

#include <stdint.h>

typedef struct Fhan Fhan;

struct Fhan {
    uint16_t en;
    uint8_t unread_02[0x04 - 0x02];
    float h;
    float f;
    float x1;
    float x2;
    float out;
    float r;
    float w;
    float d;
    float d0;
    float a0;
    float y;
    uint8_t unread_30[0x38 - 0x30];
    float a;
    float d2;
    float r8;
    float k;
    float d_half;
    void (*init)(Fhan *self);
    float (*step)(Fhan *self);
    void (*rescale)(Fhan *self);
};

void fhan_rescale(Fhan *self);
float fhan_step(Fhan *self);
void fhan_init(Fhan *self);

#endif
