/* mot_023 0x7c70: one STEP-count update: the counter's change, unwrapped by half its period, an optional one-off
 * correction, added to the 64-bit total and to the position kept modulo `modulus` with whole turns counted. Returns
 * the object's float output unchanged. GPLv3. */
#include "pulse.h"

float pulse_update(Pulse *self)
{
    int32_t half, c, n;

    if (self->hold == 0) {
        self->raw_last = self->raw;
        self->raw = self->mcu->step_count();
        self->delta = self->raw - self->raw_last;
        half = self->period >> 1;
        if (self->delta < -half) {
            self->delta += self->period;
        } else if (self->delta > half) {
            self->delta -= self->period;
        }
        if (self->correct_en) {
            if (self->correct_state == 2) {
                c = self->correct_ref - self->raw;
                self->correct_state = 1;
                if (self->correct_neg) {
                    c = c - self->correct_base;
                } else {
                    c = self->correct_base + c;
                }
                self->correct = c;
                self->delta += c;
                self->correct_count = 0;
            } else if (self->correct_state == 1) {
                self->correct_count++;
                if (self->correct_count >= self->correct_calls) {
                    self->delta -= self->correct;
                    self->correct_state = 0;
                }
            }
        }
        self->total += self->delta;
        self->pos += self->delta;
        if (self->wrap_en) {
            if (self->pos >= self->modulus) {
                self->turns += self->pos / self->modulus;
                self->pos = (uint32_t)self->pos % (uint32_t)self->modulus;
            } else if (self->pos < 0) {
                n = -self->pos / self->modulus + 1;
                self->turns -= n;
                self->pos += self->modulus * n;
            }
        }
    }
    self->total_seen = self->total;
    return self->out;
}
