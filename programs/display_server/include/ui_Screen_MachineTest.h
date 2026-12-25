/* The list of the machine tests and their results: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineTest.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINETEST_H
#define UI_SCREEN_MACHINETEST_H

#include "lvgl/lvgl.h"

typedef enum {
    TEST_MCU_VERSIONS,
    TEST_BED_LEVELLING,
    TEST_BELTS,
    TEST_CUTTER,
    TEST_CAMERAS,
    TEST_NOZZLE_PRESSURE,
    TEST_STRAIN_GAUGES,
    TEST_AXIS_Z,
    TEST_BELT_TENSION,
    TEST_RFID,
    TEST_PRINT_RECORDS,
    TEST_CLEAN_NOZZLE,
} MachineTestItem;

typedef enum { TEST_OPEN, TEST_PASSED, TEST_FAILED } TestResult;

extern const char textTestFailed[]; /* 0x1233e24 */
extern const char textTestPassed[]; /* 0x1233e2c */
extern lv_obj_t *ui_Screen_MachineTest; /* 0x1ab7d3c */

lv_obj_t *CreateTestLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color,
                          unsigned char align, const lv_obj_t *base, int x, int y); /* 0xb8164 */
void ShowTestResult(MachineTestItem test, TestResult result); /* 0xb88e4: beside the test's button */
int SaveTestResult(MachineTestItem test, TestResult result);  /* 0xb9164: into the file of the machine test */
void MachineTestLoad(void);                                   /* 0xb94ac */
void ui_Screen_MachineTest_screen_init(void);                 /* 0xb966c */

#endif
