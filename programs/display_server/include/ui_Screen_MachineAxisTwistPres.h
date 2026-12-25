/* How much the strain gauge of the nozzle wavers at rest: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINEAXISTWISTPRES_H
#define UI_SCREEN_MACHINEAXISTWISTPRES_H

#include "lvgl/lvgl.h"

void ui_machine_axiswist_pres_init(lv_obj_t *parent);    /* 0x8bfdc */
void MachineAxisTwistPresShowState(char state);          /* 0x8d9fc */
void MachineAxisTwistPresShowPressure(const char *json); /* 0x8de38 */

#endif
