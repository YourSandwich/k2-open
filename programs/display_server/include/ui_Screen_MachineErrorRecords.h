/* The list of faults: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_MachineErrorRecords.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINEERRORRECORDS_H
#define UI_SCREEN_MACHINEERRORRECORDS_H

#include "lvgl/lvgl.h"

void ui_machine_error_records_init(lv_obj_t *parent); /* 0xa29b0: its log line calls it ui_rfid_test_init */
void ErrorRecordsShowLastState(unsigned int state);   /* 0xa3b50: nobody calls it */

#endif
