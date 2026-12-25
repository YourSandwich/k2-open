/* Which slot of the CFS prints which colour of the file: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_screen_multi_color_printer.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MULTI_COLOR_PRINTER_H
#define UI_SCREEN_MULTI_COLOR_PRINTER_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

/* One colour of a gcode file, and the slot of the CFS that prints it. */
typedef struct {
    lv_obj_t *button; /* chooses the slot */
    lv_obj_t *typeLabel;
    lv_obj_t *slotLabel;
    lv_obj_t *arrow;
    lv_obj_t *emptyLabel; /* "- -" while no slot is chosen */
    lv_obj_t *line;
    unsigned char used;
    unsigned char position; /* 0x19: 0 to 15, -1 none */
    char type[0x1f];
    unsigned char mismatch; /* 0x39: the slot holds another material */
    char unused3a[0xe]; /* a text, always empty */
    unsigned int color; /* 0x48 */
    double length;
    double weight;
} GcodeColor;
_Static_assert(sizeof(GcodeColor) == 0x60, "stock size");

GcodeColor *GetGcodeColors(void); /* 0x1c5308: sixteen, by tool */
void ResetGcodeColors(void);      /* 0x1c5348 */
void ForgetColorSlots(void);      /* 0x1c5414 */
int CheckRackMaterial(void);      /* 0x1c5508: bits: 2 not known, 4 not the material of the file */
/* of the file in front */
void SetGcodeColors(const char *colors, const char *lengths, const char *materials, const char *weights,
                    char *match);                 /* 0x1c5e54 */
void SendColorMatch(void);                        /* 0x1c5f00 */
unsigned char IsPrintWithPla(bool cfs);           /* 0x1c63c0: one of its filaments wants a cool chamber */
unsigned char CountGcodeColors(void);             /* 0x1c66e4 */
void CloseSlotDialog(void);                       /* 0x1c7850 */
void CreateMatchHelp(lv_obj_t *parent, int x);    /* 0x1c84f8: the "?" beside the colours */
void AlignMatchHelp(const lv_obj_t *base, int x); /* 0x1c85a4 */
void HideMatchHelp(bool hide);                    /* 0x1c8608 */
unsigned char CheckSlotsChosen(void);             /* 0x1c86cc: 1 and a hint when a colour has no slot */
void CloseSlotHint(void);                         /* 0x1c89e8 */
int CheckSlots(void);       /* 0x1c8a24: bits: 1 empty, 2 not known, 4 not the material of the file */
void ClearMatchPanel(void); /* 0x1cc708 */
void HideMatchHint(void);   /* 0x1cc768 */
void ShowMatchPanel(lv_obj_t *parent, bool cfs); /* 0x1cc7d0 */
signed char DrawGcodeColors(lv_obj_t *parent);   /* 0x1ccc58: how many */
int GetGcodeWeight(void);                        /* 0x1ccd88: g, all colours together */
signed char CountWeightedColors(void);           /* 0x1ccf1c: those that weigh anything */

/* nobody calls these but the last */
GcodeColor *GetUnknownColor(void);                          /* 0x1c5328 */
unsigned char CountPrintSlots(void);                        /* 0x1c5438 */
unsigned char *GetPrintSlots(void);                         /* 0x1c54e8 */
void StorePrintSlots(void);                                 /* 0x1c6194 */
lv_obj_t *CreateGreenDot(lv_obj_t *parent, int x, int y);   /* 0x1c676c */
void CreateShownMatchPanel(lv_obj_t *parent, bool cfs);     /* 0x1cbc9c */
void DrawMatchList(unsigned char cfs, unsigned char index); /* 0x1cb9f4 */

#endif
