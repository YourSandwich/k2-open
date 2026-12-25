/* The CFS and the spool holder: slots, humidity, load, unload, read a tag: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_screen_multi_color_box.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MULTI_COLOR_BOX_H
#define UI_SCREEN_MULTI_COLOR_BOX_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "ui_screen_multi_color_common.h"

/* A group of slots with the same filament: when one is empty, the printer goes on with the next. */
typedef struct {
    char type[0x20];
    unsigned int color;
    unsigned char *positions; /* 0x24: their number, then 0 to 15 each */
} RefillItem;
_Static_assert(sizeof(RefillItem) == 0x28, "stock size");

void ColorBoxStopTagRead(void);                             /* 0x19c804: the turning circle over a slot */
void ColorBoxMarkSlot(unsigned char box, signed char slot); /* 0x19de78: the chosen one; -1 none */
void ColorBoxMarkRack(void);                                /* 0x19e21c: the spool holder as the choice says */
unsigned char ColorBoxGetBox(void);                         /* 0x19e3fc: the box in front, 0 to 3 */
int ColorBoxGetSlot(void);                                  /* 0x19e420: the chosen slot, -1 none */
/* with toDry its end leads to the page for drying */
void ShowHumidityDialog(unsigned char humidity, unsigned char toDry); /* 0x19e7a8 */
void ColorBoxDrawSlot(CfsSlot *slot);                       /* 0x19f994 */
void ColorBoxDrawBox(unsigned char box);                    /* 0x1a0200 */
void ColorBoxSetEnabled(unsigned char on);                  /* 0x1a2228 */
void ColorBoxRefresh(void);                                 /* 0x1a4da4 */
void ColorBoxOpen(lv_obj_t *parent, bool open);             /* 0x1a584c */
void ColorBoxCreate(lv_obj_t *parent);                      /* 0x1a58f0 */
void ColorBoxShowLanguage(void);                            /* 0x1a6384 */
void ColorBoxBlockButtons(bool block);                      /* 0x1a67d8: load and unload */
void ColorBoxSetStep(int step);                             /* 0x1a6a40: 0 filament moves; else the buttons are free */
void ColorBoxShowStep(int action, int step);                /* 0x1a7230: action 1 loading, else unloading */
bool IsFilamentMoving(void);                                /* 0x1a7270 */
void ColorBoxShowGuideLanguage(void);                       /* 0x1aa968 */
/* the boxes on the home page */
void ColorBoxDrawHomeBoxes(lv_obj_t *parent, int x, int y, unsigned int width, lv_color_t color); /* 0x1abca8 */
/* the spool holder there */
void ColorBoxDrawHomeRack(lv_obj_t *parent, int x, int y, int width, lv_color_t color); /* 0x1abd00 */
void ColorBoxDeleteHomeBoxes(void);                         /* 0x1abe24 */
void ColorBoxHideSettings(void);                            /* 0x1abeb4 */
void ColorBoxShowSettings(void);                            /* 0x1abef0 */
void ColorBoxShowFilamentDetect(bool on);                   /* 0x1abf2c */
void ColorBoxShowCheckOnStart(bool on);                     /* 0x1abfa0 */
void ColorBoxShowCapacityUpdate(bool on);                   /* 0x1ac014 */
void ColorBoxShowAutoRefill(bool on);                       /* 0x1ac088 */
void ColorBoxForgetHumidity(void);                          /* 0x1ac1b4: the pictures of a closed dialog */
void ColorBoxForgetHubs(void);                              /* 0x1acb00 */
void ColorBoxShowHubs(unsigned char slots);                 /* 0x1acb6c: a bit per slot */
unsigned char IsAutoRefillOn(void);                         /* 0x1acc58 */
bool ColorBoxIsBusy(void);                                  /* 0x1acca4 */
void ColorBoxSetNozzleTemp(short current, short target); /* 0x1accbc */
void ColorBoxShowRefillLanguage(void);                      /* 0x1bd798 */
void ClearRefillItem(RefillItem *item);                     /* 0x1bd814 */
void SetAutoRefillItems(RefillItem *items, int count);      /* 0x1bda28: which slots stand in for each other */
int GetAutoRefillCount(void);                     /* 0x1bdb0c */
RefillItem *GetAutoRefillItems(void);                       /* 0x1bdb30 */
void ColorBoxShowNozzleFilament(bool full);                 /* 0x1be548 */

/* nothing in stock's program calls these */
void CreateWideSwitch(lv_obj_t *parent, int x, int y, const char *title, const char *text, const lv_font_t *textFont, int index, void (*callback)(lv_event_t *)); /* 0x1a7490 */
int ui_event_closeBoxSettings(lv_event_t *e);                      /* 0x1a80d0 */
void DrawSmallBoxes(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_style_selector_t selector, lv_color_t color); /* 0x1abc50 */
void DrawOtherBoxes(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_style_selector_t selector, lv_color_t color); /* 0x1abdcc */

#endif
