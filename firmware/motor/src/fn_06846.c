/* mot_023 0x6846, Store +0x10cc (called by sys_construct): clears the store, installs itself, store_init and
 * store_reg, sets the area (1 KB at 0x08022c00) and registers the parameter table: id, kind, variable, size, C type
 * and name. GPLv3. */
#include <string.h>
#include "ctrl.h"
#include "drv.h"
#include "store.h"
#include "sys.h"

void store_construct(Store *self)
{
    memset(self, 0, sizeof(Store));
    self->construct = store_construct;
    self->init = store_init;
    self->reg = store_reg;
    self->flash_param_version = 0x24b;
    self->date = "2025-10-29 17:50:50";
    self->base = 0x08022c00;
    self->size = 0x400;
    self->u16_06 = 0x5b25;
    self->reg(self, 0, 0, &sys.store->flash_param_version, 2, "uint16_t", "flash_param_version");
    self->reg(self, 1, 0, (void *)&sys.boot_key, 2, "uint16_t", "boot_key");
    self->reg(self, 2, 0, (void *)&sys.flash_key_write_retries_num, 2, "uint16_t", "flash_key_write_retries_num");
    self->reg(self, 3, 0, (void *)&sys.system_startup_delay_ms, 2, "uint16_t", "system_startup_delay_ms");
    self->reg(self, 4, 1, (void *)&sys.pwm_period_s, 4, "float", "pwm_period_s");
    self->reg(self, 5, 1, (void *)&sys.task_period_s, 4, "float", "task_period_s");
    self->reg(self, 6, 0, (void *)&sys.use_default_param, 2, "uint16_t", "use_default_param");
    self->reg(self, 7, 0, (void *)&sys.singleturn_control_mode, 2, "uint16_t", "singleturn_control_mode");
    self->reg(self, 8, 0, (void *)&sys.elec_angle_calibration_standar_deg, 4, "float",
              "elec_angle_calibration_standar_deg");
    self->reg(self, 9, 0, (void *)&sys.elec_offset, 4, "float", "elec_offset");
    self->reg(self, 10, 0, (void *)&sys.phase_order_invert, 2, "int16_t", "phase_order_invert");
    self->reg(self, 11, 0, (void *)&sys.emergency_pin_mode, 2, "uint16_t", "emergency_pin_mode");
    self->reg(self, 12, 0, (void *)&sys.stall_mode, 2, "uint16_t", "stall_mode");
    self->reg(self, 13, 0, (void *)&sys.stall_cur_A, 4, "float", "stall_cur_A");
    self->reg(self, 14, 0, (void *)&sys.stall_pos_err_rad, 4, "float", "stall_pos_err_rad");
    self->reg(self, 20, 0, (void *)&sys.ud_cal_set, 4, "float", "ud_cal_set");
    self->reg(self, 21, 0, (void *)&sys.motion_dir, 4, "float", "motion_dir");
    self->reg(self, 23, 0, (void *)&sys.encoder_calibtate_official_ud_cal_set, 4, "float",
              "encoder_calibtate_official_ud_cal_set");
    self->reg(self, 25, 0, (void *)&sys.elec_offset_err_deg, 4, "float", "elec_offset_err_deg");
    self->reg(self, 26, 0, &sys.drv->power_supply_V, 4, "float", "driver_board_power_supply_V");
    self->reg(self, 28, 0, &sys.drv->amp_gain, 4, "float", "driver_board_amp_gain");
    self->reg(self, 30, 0, &sys.drv->R_of_current_sample_ohm, 4, "float", "driver_board_R_of_current_sample_ohm");
    self->reg(self, 41, 0, &sys.motor->R, 4, "float", "motor_R");
    self->reg(self, 42, 0, &sys.motor->L, 4, "float", "motor_L");
    self->reg(self, 43, 0, &sys.motor->Ke, 4, "float", "motor_Ke");
    self->reg(self, 63, 1, &sys.mcu->input_pulse_counter_trigger_mode, 2, "uint16_t",
              "mcu_input_pulse_counter_trigger_mode");
    self->reg(self, 64, 1, &sys.mcu->input_pulse_counter_filter_level, 2, "uint16_t",
              "mcu_input_pulse_counter_filter_level");
    self->reg(self, 66, 0, &sys.ctrl->en_ffd_idiq, 2, "uint16_t", "en_ffd_idiq");
    self->reg(self, 67, 0, &sys.ctrl->en_ffd_uduq, 2, "uint16_t", "en_ffd_uduq");
    self->reg(self, 70, 0, &sys.ctrl->pos.kp, 4, "float", "pos.kp");
    self->reg(self, 86, 0, &sys.ctrl->spd.kp, 4, "float", "spd.kp");
    self->reg(self, 87, 0, &sys.ctrl->spd.ki, 4, "float", "spd.ki");
    self->reg(self, 89, 0, &sys.ctrl->spd.kc, 4, "float", "spd.kc");
    self->reg(self, 94, 0, &sys.ctrl->spd.fal.en, 2, "uint16_t", "spd.fal.en");
    self->reg(self, 95, 0, &sys.ctrl->spd.fal.alpha, 4, "float", "spd.fal.a");
    self->reg(self, 97, 0, &sys.ctrl->spd.fal.scale, 4, "float", "spd.fal.zoom");
    self->reg(self, 102, 0, &sys.ctrl->cur.kp, 4, "float", "cur.kp");
    self->reg(self, 103, 0, &sys.ctrl->cur.ki, 4, "float", "cur.ki");
    self->reg(self, 105, 0, &sys.ctrl->cur.kc, 4, "float", "cur.kc");
    self->reg(self, 110, 0, &sys.ctrl->cur.fal.en, 2, "uint16_t", "cur.fal.en");
    self->reg(self, 111, 0, &sys.ctrl->cur.fal.alpha, 4, "float", "cur.fal.a");
    self->reg(self, 113, 0, &sys.ctrl->cur.fal.scale, 4, "float", "cur.fal.zoom");
    self->reg(self, 116, 0, &sys.ctrl->leso.b0k, 4, "float", "leso.b0k");
    self->reg(self, 117, 0, &sys.ctrl->leso.b0, 4, "float", "leso.b0");
    self->reg(self, 118, 0, &sys.ctrl->leso.z3k, 4, "float", "leso.z3k");
    self->reg(self, 119, 0, &sys.ctrl->leso.wp, 4, "float", "leso.wp");
    self->reg(self, 120, 0, &sys.ctrl->leso.ws, 4, "float", "leso.ws");
    self->reg(self, 121, 0, &sys.ctrl->leso.wd, 4, "float", "leso.wd");
    self->reg(self, 122, 0, &sys.ctrl->fwc.en, 2, "uint16_t", "fwc.en");
    self->reg(self, 123, 0, &sys.ctrl->fwc.I_max, 4, "float", "fwc.I_max");
    self->reg(self, 125, 0, &sys.ctrl->fwc.phi_e, 4, "float", "fwc.phi_e");
    self->reg(self, 127, 0, &sys.ctrl->fwc.wm_base, 4, "float", "fwc.wm_base");
    self->reg(self, 128, 0, &sys.ctrl->iaib_filter[0].en, 2, "uint16_t", "iaib_filter.en");
    self->reg(self, 130, 0, &sys.ctrl->iaib_filter[0].fc, 4, "float", "iaib_filter.fc");
    self->reg(self, 168, 0, &sys.store->flashmg_checksum_restore_en, 2, "uint16_t", "flashmg_checksum_restore_en");
    self->reg(self, 173, 0, (void *)&sys.protect.report_en, 2, "uint16_t", "protect_en");
    self->reg(self, 179, 0, (void *)&sys.protect.peak_overcurrent_A, 4, "float", "protect_peak_overcurrent_A");
    self->reg(self, 180, 0, (void *)&sys.protect.continuous_overcurrent_A, 4, "float",
              "protect_continuous_overcurrent_A");
    self->reg(self, 181, 0, (void *)&sys.protect.continuous_overcurrent_time_s, 4, "float",
              "protect_continuous_overcurrent_time_s");
    self->reg(self, 227, 0, (void *)&sys.protect.continuous_overcurrent_clear_time_s, 4, "float",
              "protect_continuous_overcurrent_clear_time_s");
    self->reg(self, 182, 0, (void *)&sys.protect.speed_over_limit_rad_s, 4, "float",
              "protect_speed_over_limit_rad_s");
    self->reg(self, 183, 0, (void *)&sys.protect.speed_over_limit_time_s, 4, "float",
              "protect_speed_over_limit_time_s");
    self->reg(self, 187, 0, (void *)&sys.protect.pos_tracking_error_maximum_rad, 4, "float",
              "protect_pos_tracking_error_maximum_rad");
    self->reg(self, 188, 0, (void *)&sys.protect.pos_tracking_error_time_s, 4, "float",
              "protect_pos_tracking_error_time_s");
    self->reg(self, 189, 0, (void *)&sys.protect.power_voltage_min, 4, "float", "protect_power_voltage_min");
    self->reg(self, 190, 0, (void *)&sys.protect.mcu_temp_max, 4, "float", "protect_mcu_temp_max");
    self->reg(self, 191, 0, (void *)&sys.protect.err_code_backup, 4, "uint32_t", "protect_err_code_backup");
    self->reg(self, 192, 0, (void *)&sys.protect.warning_code_backup, 4, "uint32_t", "protect_warning_code_backup");
    self->reg(self, 200, 0, (void *)&sys.pulse.microsteps, 2, "uint16_t", "step_subdivision");
    self->reg(self, 217, 0, (void *)&sys.zazen_en, 2, "uint16_t", "zazen_en");
    self->reg(self, 218, 0, (void *)&sys.zazen_trigger_time_s, 4, "float", "zazen_trigger_time_s");
    self->reg(self, 220, 0, (void *)&sys.zazen_gain_spd_kp, 4, "float", "zazen_gain_spd_kp");
    self->reg(self, 221, 0, (void *)&sys.zazen_gain_spd_ki, 4, "float", "zazen_gain_spd_ki");
    self->reg(self, 222, 0, (void *)&sys.zazen_gain_cur_kp, 4, "float", "zazen_gain_cur_kp");
    self->reg(self, 223, 0, (void *)&sys.zazen_gain_cur_ki, 4, "float", "zazen_gain_cur_ki");
    self->reg(self, 224, 0, &self->flash_key, 2, "uint16_t", "flash_key");
    self->reg(self, STORE_SUM_ID, 0, &sys.store->flash_checksum, 2, "uint16_t", "flash_checksum");
}
