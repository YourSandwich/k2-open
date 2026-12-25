/* The list of prints: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINEPRINTRECORDSTEST_H
#define UI_SCREEN_MACHINEPRINTRECORDSTEST_H

#include "lvgl/lvgl.h"

#include "lvgl_horizontal_screen_interface.h"

void ui_machine_print_records_init(lv_obj_t *parent);        /* 0xab060: its log line calls it ui_rfid_test_init */
void MachinePrintRecordsTestShowCount(unsigned short count); /* 0xac898 */
void MachinePrintRecordsTestShowFiles(PrintedFile *files, int count); /* 0xacf64 */

#endif
