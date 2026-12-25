/* mot_023 0xb288 (mot_022 0xb2c6), sys's constructor (sys+0x9d0, called by main): clears sys, wires and constructs
 * its objects, takes sys_timing_update's body inline, sets the defaults of sys and its parts, then sys_params_apply.
 * GPLv3. */
#include <string.h>
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "logger.h"
#include "rvops.h"
#include "store.h"
#include "sys.h"

extern Ctrl ctrl;
extern Drv drv;
extern Enc enc;
extern Logger logger;
extern Mcu mcu;
extern Motor motor;
extern Store store;

void sys_construct(Sys *self)
{
    float pwm;

    memset(self, 0, sizeof *self);
    self->construct = sys_construct;
    self->init = sys_init;
    self->drv = &drv;
    self->enc = &enc;
    self->mcu = &mcu;
    self->ctrl = &ctrl;
    self->store = &store;
    self->fw_version = 0x01090751;
    self->build_date = "2026-01-09 18:10:12";
    self->logger = &logger;
    self->pwm_period_s = 3.5e-05f;
    self->boot_key = 0x4286;
    self->system_startup_delay_ms = 100;
    self->stall_cur_A = 0.7f;
    self->stall_mode = 2;
    self->i16_5c = -1;
    self->task_period_s = 0.00014f;
#if MOT_VARIANT == 22
    self->stall_pos_err_rad = 0.015f;
#else
    self->stall_pos_err_rad = 0.012f;
#endif
    self->eo_points = 200;
    self->eo_samples = 10;
    self->u16_4a = 10;
#if MOT_VARIANT == 22
    self->phase_order_invert = 1;
#endif
    self->elec_angle_calibration_standar_deg = 15.0f;
    self->use_default_param = 0;
    self->singleturn_control_mode = 1;
    self->flash_key_write_retries_num = 5;
    self->emergency_pin_mode = 1;
    self->motor = &motor;
#if MOT_VARIANT == 22
    self->f_138 = 0.01572f;
#else
    self->f_138 = 0.016375f;
#endif
    self->eo_sample_ms = 1;
#if MOT_VARIANT == 22
    self->ud_cal_set = 0.06f;
#else
    self->ud_cal_set = 0.15f;
#endif
    self->motion_dir = 1.0f;
#if MOT_VARIANT == 22
    self->encoder_calibtate_official_ud_cal_set = 0.06f;
#else
    self->encoder_calibtate_official_ud_cal_set = 0.15f;
#endif
    self->u32_60 = 0x1900;
    self->u32_64 = 40;
    self->motor->construct(self->motor);
    self->enc->construct(self->enc);
    self->mcu->construct(self->mcu);
    self->ctrl->construct(self->ctrl);
    self->drv->construct(self->drv);
    self->store->construct(self->store);
    self->logger->construct(self->logger);

    pwm = self->pwm_period_s;
    if (pwm < self->task_period_s) {
        self->task_steps = (uint16_t)fcvt_wu_s(self->task_period_s / pwm);
        self->task_period_s = self->task_steps * pwm;
    } else {
        self->task_steps = 1;
        self->task_period_s = pwm;
    }
    self->period_140_s = pwm;
    self->period_144_s = pwm;
    self->ctrl->ts = pwm;
    self->ctrl->ts_cur = pwm;

    self->drv->mcu = self->mcu;
    self->enc->mcu = self->mcu;
    self->ctrl->motor = self->motor;
    self->pulse.mcu = self->mcu;
    self->store->mcu = self->mcu;

    self->protect.init = alarm_init;
    self->protect.build_date = "2025-5-7 10:23:57";
#if MOT_VARIANT == 22
    self->protect.mask_14 = 0xffffc17f;
    self->protect.continuous_overcurrent_A = 2.5f;
#else
    self->protect.mask_14 = 0xffffc1ff;
    self->protect.continuous_overcurrent_A = 4.0f;
#endif
    self->protect.mask_18 = 0xffffffff;
    self->protect.limit_turns_60 = 0.5f;
    self->protect.peak_overcurrent_A = 999.0f;
    self->protect.limit_turns_64 = 0.1f;
    self->protect.version = 0x103;
    self->protect.report_en = 1;
    self->protect.report_mode = 0;
#if MOT_VARIANT == 22
    self->protect.continuous_overcurrent_time_s = 6.0f;
#else
    self->protect.continuous_overcurrent_time_s = 1.0f;
#endif
    self->protect.limit_80 = 999.0f;
    self->protect.limit_84 = -999.0f;
#if MOT_VARIANT == 22
    self->protect.pos_tracking_error_maximum_rad = 999.0f;
    self->protect.pos_tracking_error_time_s = 1.0f;
#else
    self->protect.pos_tracking_error_maximum_rad = 0.3f;
    self->protect.pos_tracking_error_time_s = 0.01f;
#endif
    self->protect.continuous_overcurrent_clear_time_s = 0.5f;
    self->protect.power_voltage_min = 20.0f;
    self->protect.speed_over_limit_time_s = 0.1f;
    self->protect.mcu_temp_max = 115.0f;
#if MOT_VARIANT == 22
    self->protect.speed_over_limit_rad_s = 104.71976f;
#else
    self->protect.speed_over_limit_rad_s = 314.15927f;
#endif
    self->protect.limit_88 = 0.1f;

#if MOT_VARIANT != 22
    memset(&self->prot_rec, 0, sizeof self->prot_rec);
#endif
    float f_1b8_init[5] = { 0.06f, 0.15f, 0.13f, 0.3f, 0.4f };
    self->svpwm.init = svpwm_init;
    self->svpwm.direct_mode = 1;
    self->svpwm.mode = 1;
    self->pulse.init = pulse_init;
    self->pulse.period = 65000;
    self->pulse.microsteps = 16;
    self->pulse.correct_en = 0;
    self->pulse.correct_calls = 10;
    self->pulse.correct_base = 10;
    self->comm.init = bytes_init;
    self->comm.build_date = "2025-5-7 10:35:58";
    self->comm.text_on = 1;
    self->comm.bus_addr = 0x80;
    self->comm.rx_buf = rs485_rx;
    self->svpwm.bias_cfg = 0.02f;
#if MOT_VARIANT == 22
    self->svpwm.ratio = 1e8f;
#else
    self->svpwm.ratio = 1e9f;
#endif
    self->comm.f_208 = 0.02f;
    self->comm.u16_000 = 0xeeff;
    self->svpwm.u32_10 = 0;
    self->svpwm.bias_en = 0;
    self->comm.version = 0x103;
    memcpy(self->f_1b8, f_1b8_init, sizeof f_1b8_init);
#if MOT_VARIANT == 22
    self->rl_settle_max = 0.0005f;
#else
    self->rl_settle_max = 0.005f;
#endif
    self->rl_R_max = 100.0f;
    self->rl_L_min = 1e-06f;
#if MOT_VARIANT == 22
    self->rl_n = 300;
#else
    self->rl_n = 500;
#endif
    self->rl_R_min = 0.1f;
    self->rl_L_max = 1.0f;
    self->zazen_trigger_time_s = 1.0f;
    self->f_210 = 1.0f;
#if MOT_VARIANT == 22
    self->zazen_gain_spd_ki = 0.5f;
#else
    self->zazen_gain_spd_ki = 1.0f;
#endif
    self->zazen_gain_cur_kp = 1.0f;
    self->zazen_gain_cur_ki = 1.0f;
    self->rl_win = 20;
    self->rl_rest = 5000;
    self->ident_auto = 1;
    self->ident_r_diff_max_pct = 30.0f;
    self->zazen_en = 1;
#if MOT_VARIANT == 22
    self->zazen_gain_spd_kp = 0.5f;
#else
    self->zazen_gain_spd_kp = 0.7f;
#endif
    sys_params_apply(self);
}
