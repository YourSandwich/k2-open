/* A drop-down list of our own drawing, used by several pages: part of display-server 1.1.8.0, by stock entry; stock
 * does not name the file. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_CUSTOM_DROPDOWN_H
#define UI_CUSTOM_DROPDOWN_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

typedef struct Dropdown Dropdown;

typedef struct {
    lv_obj_t *panel;
    Dropdown *owner;
} DropdownList;
_Static_assert(sizeof(DropdownList) == 8, "stock size");

typedef char DropdownOption[0x68]; /* one line of the list */

/* A box with the chosen line, and the list that opens below or above it. */
struct Dropdown {
    lv_obj_t *box;
    DropdownList *list;
    const lv_font_t *font;
    short selected; /* 0x0c: -1 none */
    short last;
};

void DropdownSetText(Dropdown *dropdown, const char *text);      /* 0x1214cc */
void DropdownSetPos(Dropdown *dropdown, short x, short y, unsigned char align); /* 0x121558 */
void DropdownSetBorder(Dropdown *dropdown, lv_color_t color, short width); /* 0x121650 */
void DropdownSetListWidth(Dropdown *dropdown, unsigned short width, bool above); /* 0x1216e0 */
void DropdownSetListHeight(Dropdown *dropdown, unsigned short height); /* 0x1217d8 */
const char *DropdownGetText(Dropdown *dropdown);                 /* 0x121858: of the chosen line */
void DropdownSelect(Dropdown *dropdown, unsigned short index);            /* 0x12195c */
int DropdownSetOptions(Dropdown *dropdown, DropdownOption *options, int count); /* 0x121d2c */
signed char DropdownSelectText(Dropdown *dropdown, const char *text);    /* 0x121fb8: its index, -1 without */
Dropdown *DropdownCreate(lv_obj_t *parent, unsigned short width, const lv_font_t *font,
                         lv_color_t color); /* 0x1220f0 */
void DropdownDelete(Dropdown *dropdown, unsigned char objects);  /* 0x1224e8: with `objects` what is drawn, too */
void DropdownSetListColor(Dropdown *dropdown, lv_color_t color); /* 0x122978 */
void DropdownSetChanged(Dropdown *dropdown, lv_event_cb_t changed); /* 0x1229f4 */

#endif
