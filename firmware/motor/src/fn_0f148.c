/* mot_023 0xf148, sys+0xa60: installs the Sys methods, registers the commands, brings up comm, the MCU, the encoder,
 * the driver board, the motor and the controller (each result into status and reported), then the timing constants,
 * the start position and direction, and the interrupts. Returns 1. GPLv3. */
#include "ctrl.h"
#include "drv.h"
#include "enc.h"
#include "logger.h"
#include "mcu.h"
#include "sys.h"

uint8_t sys_init(Sys *self)
{
    uint32_t uid[3] = {0};
    int32_t pos;
    uint16_t dir_level;
    int i;

    self->cmd_register = sys_cmd_register;
    self->task = sys_task;
    self->enc_elec_angle = sys_enc_elec_angle;
    self->mech_angle = sys_mech_angle;
    self->elec_angle = sys_elec_angle;
    self->speed = sys_speed;
    self->pwm_update = sys_pwm_update;
    self->enable_poll = sys_enable_poll;
    self->stall_check = sys_stall_check;
    self->stall_handler = sys_stall_record;
    self->protect_check = sys_protect_check;
    self->err_check = sys_err_check;
    self->protect_poll = sys_protect_poll;
    self->protect_record = sys_protect_record;
    self->trace = sys_trace;
    self->elec_offset_calibrate = sys_elec_offset_calibrate;
    self->frame_poll = sys_frame_poll;
    self->parse_frame = sys_parse_frame;
    self->clear_flags = sys_clear_flags;
    self->reboot = sys_reboot;
    self->foc_cycle = sys_foc_cycle;
    self->control_switch = sys_control_switch;
    self->rebuild = sys_rebuild;
    self->phase_order_detect = sys_phase_order_detect;
    self->enc_calibrate = sys_enc_calibrate;
    self->enc_reg_check = sys_enc_reg_check;
    self->adc_cal = sys_adc_cal;
    self->help_list = sys_help_list;
    self->help_show = sys_help_show;
    self->cmd_set = sys_cmd_set;
    self->rl_measure = sys_rl_measure;
    self->motor_ident = sys_motor_ident;
    self->version_print = sys_version_print;
    self->zazen_poll = sys_zazen_poll;
    self->zazen_apply = sys_zazen_apply;
    self->reply_send = sys_reply_send;
    self->control_step = sys_control_step;
    self->exti_step = sys_exti_step;
    self->dir_sample = sys_dir_sample;
    self->params_load = sys_params_load;
    self->calib_valid = sys_calib_valid;
    sys_cmd_register(self);
    self->status.bit.comm_ok = self->comm.init(&self->comm);
    self->mcu->clock_reset(self->mcu);
    self->mcu->clock_init(self->mcu);
    self->mcu->setup(self->mcu);
    self->mcu->pin_low(self->drv->io[DRV_IO_PIN_138].num);
    self->mcu->delay_ms(self->mcu, self->system_startup_delay_ms);
    self->mcu->chip_uid(uid);
    self->id_1e[0] = uid[0];
    self->id_1e[1] = uid[0] >> 8;
    self->id_1e[2] = uid[0] >> 16;
    self->id_1e[3] = uid[0] >> 24;
    self->id_1e[4] = uid[1];
    self->id_1e[5] = uid[1] >> 8;
    self->id_1e[6] = uid[1] >> 16;
    self->id_1e[7] = uid[1] >> 24;
    self->params_load(self);
    self->status.bit.mcu_ok = self->mcu->setup(self->mcu);
    self->comm.report(self->status.bit.mcu_ok, self->comm.text_on, "---mcu->Init : [ok]\r\n",
                      "---mcu->Init : [failed]\r\n");
    self->status.bit.encoder_ok = self->enc->init(self->enc);
    self->comm.report(self->status.bit.encoder_ok, self->comm.text_on, "---encoder->Init : [ok]\r\n",
                      "---encoder->Init : [failed]\r\n");
    self->status.bit.driver_ok = self->drv->init(self->drv);
    self->comm.report(self->status.bit.driver_ok, self->comm.text_on, "---driver_board->Init : [ok]\r\n",
                      "---driver_board->Init : [failed]\r\n");
    self->status.bit.motor_ok = self->motor->init(self->motor);
    self->comm.report(self->status.bit.motor_ok, self->comm.text_on, "---stepper_motor->Init : [ok]\r\n",
                      "---stepper_motor->Init : [failed]\r\n");
    self->status.bit.controller_ok = self->ctrl->setup(self->ctrl);
    self->comm.report(self->status.bit.controller_ok, self->comm.text_on, "---controller->Init : [ok]\r\n",
                      "---controller->Init : [failed]\r\n");
    self->protect.init(&self->protect);
    self->svpwm.init(&self->svpwm);
    self->pulse.init(&self->pulse);
    self->logger->latch(self->logger);

    self->counts_per_elec = (float)self->enc->counts_per_turn / (float)self->motor->pole_pairs;
    self->zazen_trigger_count = self->zazen_trigger_time_s / self->zazen_period_s;
    self->rad_per_count = 6.2831855f / (float)self->enc->counts_per_turn;
    self->elec_rad_per_count = 6.2831855f / self->counts_per_elec;
    self->speed_per_count = 6.2831855f / ((float)self->enc->counts_per_turn * self->ctrl->ts_30);
    self->mcu->pin_low(self->drv->io[DRV_IO_LED].num);
    self->mcu->pin_low(self->drv->io[DRV_IO_PIN_128].num);
    self->mcu->pin_low(self->drv->io[DRV_IO_STALL].num);
    self->mcu->pin_high(self->drv->io[DRV_IO_PIN_088].num);
    self->mcu->pin_low(self->drv->io[DRV_IO_PIN_138].num);

    pos = self->enc->update(self->enc);
    self->pos = pos;
    self->pos_prev = pos;
    for (i = 0; i < 10; i++) {
        self->pos_hist[i] = pos;
    }
    self->u32_80 = 0;
    self->angle_mech = self->mech_angle(self);
    self->pulse.set_angle(&self->pulse, self->angle_mech);
    if (self->motion_dir > 0.0f) {
        self->pulse_angle = (float)self->pulse.pos * self->pulse.rad_per_count;
    } else {
        self->pulse_angle = 6.2831855f - (float)self->pulse.pos * self->pulse.rad_per_count;
    }
    self->ctrl->leso.reset(&self->ctrl->leso, self->angle_mech, 0.0f, 0.0f);
    self->mcu->timers_on(1);
    self->status.bit.init_done = 1;
    self->enc_reg_checked = 0;
    self->mcu->delay_ms(self->mcu, 1000);
    dir_level = self->mcu->pin_read(self->drv->io[DRV_IO_DIR].num);
    self->pulse.correct_neg = dir_level;
    self->bus_addr = self->comm.bus_addr;
    self->pulse.dir = dir_level != 0 ? 1 : -1;
    self->mcu->tim1_update_irq_on();
    self->mcu->dir_irq_init(self->mcu);
    return 1;
}
