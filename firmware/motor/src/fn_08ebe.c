/* mot_023 0x8ebe: Pwl's init: installs pwl_eval, allocates its tables anew, samples fal on x = 0, delta, delta*ratio,
 * ... and fits each segment's slope and intercept; the first segment takes fal's slope at 0, delta^(alpha-1).
 * GPLv3. */
#include <math.h>
#include <stdlib.h>
#include "fastmath.h"
#include "pwl.h"

void pwl_init(Pwl *self)
{
    uint32_t i;

    self->eval = pwl_eval;
    if (self->x_tab) {
        free(self->x_tab);
    }
    self->x_tab = malloc((self->n + 1) * sizeof(float));
    if (self->y_tab) {
        free(self->y_tab);
    }
    self->y_tab = malloc((self->n + 1) * sizeof(float));
    if (self->k_tab) {
        free(self->k_tab);
    }
    self->k_tab = malloc(self->n * sizeof(float));
    if (self->b_tab) {
        free(self->b_tab);
    }
    self->b_tab = malloc(self->n * sizeof(float));
    self->x_tab[0] = 0.0f;
    self->y_tab[0] = 0.0f;
    self->x_tab[1] = self->delta;
    self->y_tab[1] = fal(self->x_tab[1], self->alpha, self->delta);
    self->k_tab[0] = powf(self->delta, self->alpha - 1.0f);
    self->b_tab[0] = 0.0f;
    for (i = 2; i < self->n + 1; i++) {
        self->x_tab[i] = self->x_tab[i - 1] * self->ratio;
        self->y_tab[i] = fal(self->x_tab[i], self->alpha, self->delta);
    }
    for (i = 1; i < self->n; i++) {
        self->k_tab[i] = (self->y_tab[i + 1] - self->y_tab[i]) / (self->x_tab[i + 1] - self->x_tab[i]);
        self->b_tab[i] = self->y_tab[i] - self->k_tab[i] * self->x_tab[i];
    }
}
