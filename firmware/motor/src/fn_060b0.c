/* mot_023 0x60b0, sys+0x9d4: fills the command table through cmd_set: index, frame code, flag (answers a
 * broadcast frame), name, two texts (stock leaves both empty) and the handler. GPLv3. */
#include "cmd.h"
#include "sys.h"

void sys_cmd_register(Sys *self)
{
    self->cmd_set(self, 0, 0, 0, "help", "", "", cmd_help);
    self->cmd_set(self, 1, 1, 1, "reboot", "", "", cmd_reboot);
    self->cmd_set(self, 2, 2, 0, "encoder_calibrate", "", "", cmd_encoder_calibrate);
    self->cmd_set(self, 3, 3, 0, "encoder_calibrate_official", "", "", cmd_encoder_calibrate_official);
    self->cmd_set(self, 4, 4, 0, "elec_offset_calibrate", "", "", cmd_elec_offset_calibrate);
    self->cmd_set(self, 5, 5, 0, "control", "", "", cmd_control);
    self->cmd_set(self, 6, 6, 0, "sys_param", "", "", cmd_sys_param);
    self->cmd_set(self, 7, 7, 0, "flash_param", "", "", cmd_flash_param);
    self->cmd_set(self, 8, 8, 0, "get", "", "", cmd_get);
    self->cmd_set(self, 9, 11, 1, "boot", "", "", cmd_boot);
    self->cmd_set(self, 10, 12, 0, "protection", "", "", cmd_protection);
    self->cmd_set(self, 11, 14, 1, "rs485_addr", "", "", cmd_rs485_addr);
    self->cmd_set(self, 12, 18, 0, "dev_uuid", "", "", cmd_dev_uuid);
    self->cmd_set(self, 13, 15, 0, "version", "", "", cmd_version);
    self->cmd_set(self, 14, 19, 0, "err_detail_data", "", "", cmd_err_detail_data);
    self->cmd_set(self, 15, 20, 0, "cut_detail_data", "", "", cmd_cut_detail_data);
    self->cmd_set(self, 16, 21, 0, "pos_data", "", "", cmd_pos_data);
    self->cmd_set(self, 17, 22, 0, "spd_data", "", "", cmd_spd_data);
    self->cmd_set(self, 18, 17, 0, "emergency_pin_mode", "", "", cmd_emergency_pin_mode);
}
