/* mot_023 0x6392 (mot_022 0x63de), Ctrl +0x954 (called by sys_construct): clears the control object, installs itself
 * and ctrl_setup, and sets the defaults of the loops, the observer, the filters and the differentiators and their init
 * methods, mot_022's own under MOT_VARIANT 22. GPLv3. */
#include <string.h>
#include "ctrl.h"

void ctrl_construct(Ctrl *self)
{
    memset(self, 0, sizeof(Ctrl));
    self->construct = ctrl_construct;
    self->setup = ctrl_setup;
    self->enabled = 0;
    self->spd_ffd_en = 1;
    self->en_ffd_idiq = 1;
    self->en_ffd_uduq = 1;
    self->spd_ffd_max = 999.0f;
#if MOT_VARIANT == 22
    self->iq_ffd_max = 2.5f;
#else
    self->iq_ffd_max = 5.5f;
#endif
    self->u_ffd_max = 999.0f;
    self->theta_en = 4;
    self->mode = 1;
    self->pos_src_sel = 1;
    self->spd_src_sel = 3;

    self->pos.en = 1;
    self->pos.bypass = 0;
#if MOT_VARIANT == 22
    self->pos.kp = 150.0f;
#else
    self->pos.kp = 300.0f;
#endif
    self->pos.ref_max = 999999.0f;
#if MOT_VARIANT == 22
    self->pos.out_max = 104.71976f;
#else
    self->pos.out_max = 314.15927f;
#endif
    self->pos.run = 1;
    self->pos.d_filter.fc = 1000.0f;
    self->pos.d_filter.init = filter_init;
    self->pos.fal.en = 0;
    self->pos.fal.n = 5;
    self->pos.fal.alpha = 1.0f;
    self->pos.fal.delta = 1.0f;
    self->pos.fal.scale = 0.01f;
    self->pos.fal.ratio = 3.0f;
    self->pos.fal.init = pwl_init;
    self->pos.init = pid_init;

    self->spd.en = 1;
    self->spd.bypass = 0;
#if MOT_VARIANT == 22
    self->spd.kp = 0.15f;
    self->spd.ki = 35.0f;
    self->spd.kc = 0.3f;
    self->spd.ref_max = 104.71976f;
    self->spd.i_max = 2.6f;
    self->spd.out_max = 2.6f;
#else
    self->spd.kp = 0.028f;
    self->spd.ki = 6.0f;
    self->spd.kc = 0.5f;
    self->spd.ref_max = 314.15927f;
    self->spd.i_max = 5.5f;
    self->spd.out_max = 5.5f;
#endif
    self->spd.run = 1;
    self->spd.d_filter.fc = 1000.0f;
    self->spd.d_filter.init = filter_init;
#if MOT_VARIANT == 22
    self->spd.fal.en = 1;
#else
    self->spd.fal.en = 0;
#endif
    self->spd.fal.n = 6;
#if MOT_VARIANT == 22
    self->spd.fal.alpha = 0.8f;
#else
    self->spd.fal.alpha = 1.0f;
#endif
    self->spd.fal.delta = 1.0f;
    self->spd.fal.scale = 0.1f;
    self->spd.fal.ratio = 4.0f;
    self->spd.fal.init = pwl_init;
    self->spd.init = pid_init;

    self->cur.en = 1;
    self->cur.bypass = 0;
#if MOT_VARIANT == 22
    self->cur.kp = 0.6f;
#else
    self->cur.kp = 2.5f;
#endif
    self->cur.ki = 200.0f;
#if MOT_VARIANT == 22
    self->cur.kc = 0.3f;
    self->cur.ref_max = 2.6f;
#else
    self->cur.kc = 0.5f;
    self->cur.ref_max = 5.5f;
#endif
    self->cur.i_max = 1.0f;
    self->cur.out_max = 1.0f;
    self->cur.run = 1;
    self->cur.d_filter.fc = 1000.0f;
    self->cur.d_filter.init = filter_init;
    self->cur.fal.en = 0;
    self->cur.fal.n = 5;
#if MOT_VARIANT == 22
    self->cur.fal.alpha = 1.2f;
#else
    self->cur.fal.alpha = 1.3f;
#endif
    self->cur.fal.delta = 1.0f;
    self->cur.fal.scale = 0.25f;
    self->cur.fal.ratio = 3.0f;
    self->cur.fal.init = pwl_init;
    self->cur.init = pid_init;

    self->leso.en = 1;
    self->leso.b0k = 1.0f;
    self->leso.wp = 4000.0f;
    self->leso.ws = 4000.0f;
    self->leso.wd = 400.0f;
    self->leso.delay = 1.0f;
    self->leso.fal1.en = 0;
    self->leso.fal1.n = 5;
    self->leso.fal1.alpha = 1.0f;
    self->leso.fal1.delta = 1.0f;
    self->leso.fal1.scale = 0.01f;
    self->leso.fal1.ratio = 3.0f;
    self->leso.fal1.init = pwl_init;
    self->leso.fal2.en = 0;
    self->leso.fal2.n = 5;
    self->leso.fal2.alpha = 1.0f;
    self->leso.fal2.delta = 1.0f;
    self->leso.fal2.scale = 0.001f;
    self->leso.fal2.ratio = 3.0f;
    self->leso.fal2.init = pwl_init;
    self->leso.td.kv = 1.0f;
    self->leso.td.h_mult = 1.0f;
    self->leso.td.fhan.en = 1;
    self->leso.td.fhan.f = 1000.0f;
    self->leso.td.fhan.init = fhan_init;
    self->leso.td.init = td_init;
    self->leso.init = leso_init;

    self->dq.init = dq_init;

#if MOT_VARIANT == 22
    self->fwc.en = 0;
#else
    self->fwc.en = 1;
#endif
    self->fwc.spd_src = 1;
#if MOT_VARIANT == 22
    self->fwc.wm_base = 100.0f;
    self->fwc.I_max = 2.5f;
#else
    self->fwc.wm_base = 120.0f;
    self->fwc.I_max = 5.5f;
#endif
    self->fwc.init = fwc_init;

    self->aux_filter.fc = 1000.0f;
    self->aux_filter.init = filter_init;
#if MOT_VARIANT == 22
    self->iaib_filter[0].en = 1;
#endif
    self->iaib_filter[0].fc = 6000.0f;
    self->iaib_filter[0].init = filter_init;

#if MOT_VARIANT == 22
    self->spd_out_filter.en = 1;
#endif
    self->spd_out_filter.freq = 10000.0f;
    self->spd_out_filter.k = 0.33333334f;
    self->spd_out_filter.zeta_b = 0.3f;
    self->spd_out_filter.zeta_a = 0.5f;
    self->spd_out_filter.init = biquad_init;
    self->z3_filter.en = 1;
    self->z3_filter.freq = 2000.0f;
    self->z3_filter.k = 0.5f;
    self->z3_filter.zeta_b = 0.2f;
    self->z3_filter.zeta_a = 0.5f;
    self->z3_filter.init = biquad_init;

    self->td.en = 1;
    self->td.kv = 1.0f;
    self->td.h_mult = 20.0f;
    self->td.fhan.en = 1;
    self->td.fhan.f = 1000.0f;
    self->td.fhan.init = fhan_init;
    self->td.init = td_init;

    self->spd_filter[0].freq = 10000.0f;
    self->spd_filter[0].freq_d = 30.0f;
    self->spd_filter[0].ratio = 0.5f;
    self->spd_filter[0].init = notch_init;
    self->spd_filter[1].freq = 120.0f;
    self->spd_filter[1].freq_d = 20.0f;
    self->spd_filter[1].ratio = 0.5f;
    self->spd_filter[1].init = notch_init;
    self->spd_filter[2].freq = 30.0f;
    self->spd_filter[2].freq_d = 10.0f;
    self->spd_filter[2].ratio = 0.5f;
    self->spd_filter[2].init = notch_init;
}
