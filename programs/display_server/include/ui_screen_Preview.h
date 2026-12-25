/* One file before the print: picture, material, calibration, "Print": display-server 1.1.8.0's
 * k1_horizontal_ui/ui_screen_Preview.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_PREVIEW_H
#define UI_SCREEN_PREVIEW_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "lvgl_horizontal_screen_interface.h"

extern lv_obj_t *ui_screen_Preview; /* 0x1aba71c */

unsigned char PreviewIsCfsOn(void);                      /* 0x169b68: a box is there and its switch is on */
void ui_screen_Preview_screen_init(void);                /* 0x16a508 */
void PreviewLoad(void);                                  /* 0x16d9d8 */
void PreviewSetFile(const char *name, unsigned int printTime, unsigned int weight, int id, const char *materials, int nozzleTemp,
                    int bedTemp, int list, int problem); /* 0x16fea8: list 1 internal, 2 USB stick, 3 printed files; problem 0 or 4 none */
void PreviewSetPicture(const char *picture, unsigned short startPixel, unsigned short endPixel, float modelHeight,
                       float layerHeight);               /* 0x17019c */
void PreviewSetLevel(bool on);                           /* 0x1704f4: back leads to the list, not into a folder */
void PreviewShowLanguage(void);                          /* 0x170528 */
void PreviewShowDetails(bool found, FileDetails details); /* 0x170854: of a printed file */
void PreviewSetPlateCount(int count);                    /* 0x170ef8: of a 3mf file */
void PreviewSetFrom(unsigned int list);                           /* 0x171050 */
void PreviewSet3mf(bool is3mf);                          /* 0x171098 */
bool PreviewIs3mf(void);                                 /* 0x1710fc */
void PreviewShowPlate(char *name, unsigned int printTime, unsigned int weight, int problem); /* 0x171120 */
void PreviewShowWeight(void);                            /* 0x1712e4 */
lv_obj_t *PreviewGetMatchPanel(void);                    /* 0x171a0c */

/* nobody calls these */
void PreviewPrintAnyway(void);        /* 0x16e0b0 */
void PreviewShowCopy(int percent);    /* 0x17067c: below 0 it failed */

#endif
