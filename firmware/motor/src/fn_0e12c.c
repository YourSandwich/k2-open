/* mot_023 0xe12c, sys+0xa40: sets the working gains of the position, speed and both current loops: their own gains,
 * or those times the zazen gains when on. GPLv3. */
#include "ctrl.h"
#include "sys.h"

void sys_zazen_apply(Sys *self, uint16_t on)
{
    Ctrl *c = self->ctrl;

    if (on) {
        c->pos.kp_w = self->f_210 * c->pos.kp;
        c->spd.kp_w = self->zazen_gain_spd_kp * c->spd.kp;
        c->spd.ki_w = self->zazen_gain_spd_ki * c->spd.ki;
        c->cur.kp_w = self->zazen_gain_cur_kp * c->cur.kp;
        c->cur.ki_w = self->zazen_gain_cur_ki * c->cur.ki;
        c->cur_q.kp_w = self->zazen_gain_cur_kp * c->cur_q.kp;
        c->cur_q.ki_w = self->zazen_gain_cur_ki * c->cur_q.ki;
    } else {
        c->pos.kp_w = c->pos.kp;
        c->spd.kp_w = c->spd.kp;
        c->spd.ki_w = c->spd.ki;
        c->cur.kp_w = c->cur.kp;
        c->cur.ki_w = c->cur.ki;
        c->cur_q.kp_w = c->cur_q.kp;
        c->cur_q.ki_w = c->cur_q.ki;
    }
}
