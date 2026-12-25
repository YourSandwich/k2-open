/* Clean the nozzle: heat, push a piece of filament in, pull it out cold: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINECLEANNOZZLE_H
#define UI_SCREEN_MACHINECLEANNOZZLE_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

void ui_machine_clean_nozzle_init(lv_obj_t *parent);      /* 0x9bf00 */
void MachineCleanNozzleShowTemp(int current, int target); /* 0x9ed28: goes on at 200 and at 80 degrees */
void MachineCleanNozzleSetExtruderState(int state);       /* 0x9ee84: 2 while it moves */
void MachineCleanNozzleShowFilament(bool empty);          /* 0x9f598 */

/* nobody calls these */
void EnableBack(unsigned char on); /* 0x9f0d4 */
void EnablePullOut(int on);        /* 0x9f22c */

#endif
