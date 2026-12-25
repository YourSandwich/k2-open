/* The motor app's command handlers (mot_023 0xf690-0x10d6a), entered from the command table with the text shell's
 * words or the frame's rx bytes as arg (the dispatcher 0xd596). GPLv3. */
#ifndef CMD_H
#define CMD_H

#include "sys.h"

void cmd_help(Sys *self, void *arg);
void cmd_reboot(Sys *self, void *arg);
void cmd_encoder_calibrate(Sys *self, void *arg);
void cmd_encoder_calibrate_official(Sys *self, void *arg);
void cmd_elec_offset_calibrate(Sys *self, void *arg);
void cmd_control(Sys *self, void *arg);
void cmd_sys_param(Sys *self, void *arg);
void cmd_flash_param(Sys *self, void *arg);
void cmd_get(Sys *self, void *arg);
void cmd_boot(Sys *self, void *arg);
void cmd_protection(Sys *self, void *arg);
void cmd_rs485_addr(Sys *self, void *arg);
void cmd_version(Sys *self, void *arg);
void cmd_emergency_pin_mode(Sys *self, void *arg);
void cmd_dev_uuid(Sys *self, void *arg);
void cmd_err_detail_data(Sys *self, void *arg);
void cmd_cut_detail_data(Sys *self, void *arg);
void cmd_pos_data(Sys *self, void *arg);
void cmd_spd_data(Sys *self, void *arg);

/* Byte i of the object at p: stock reads multi-byte values byte by byte (index 0 is the low byte on this core). */
static inline uint8_t byte_at(const void *p, unsigned i)
{
    return ((const uint8_t *)p)[i];
}

/* Command 05's toggle states: the frame's at gp-0x7b0, the text shell's at gp-0x7ae. */
extern uint16_t control_toggle_frame;
extern uint16_t control_toggle_shell;

#endif
