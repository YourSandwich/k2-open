/* A piecewise-linear table object of the motor app (our name; fields at stock's offsets, named by their use in
 * 0x8e30 and 0x8ebe). GPLv3. */
#ifndef PWL_H
#define PWL_H

#include <stdint.h>

typedef struct Pwl Pwl;

struct Pwl {
    uint16_t en;
    uint16_t n;
    float *x_tab;
    float *y_tab;
    float *b_tab;
    float *k_tab;
    float alpha;
    float delta;
    float scale;
    float ratio;
    float out;
    void (*init)(Pwl *self);
    float (*eval)(Pwl *self, float x);
};

float pwl_eval(Pwl *self, float x);
void pwl_init(Pwl *self);

#endif
