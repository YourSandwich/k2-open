/* k1_horizontal_ui/ui_screen_multi_color_printer.c of display-server 1.1.8.0 (0x1c5128-0x1ccff0). GPLv3. */
#include "ui_screen_multi_color_printer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "return_nothing.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui_screen_multi_color_common.h"
#include "ui_screen_Preview.h"

/* Stock has functions with a result that end without one, and hands over a place it never sets. */
#pragma GCC diagnostic ignored "-Wreturn-type"
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"

static lv_point_t lineSlot[2] = {{5, 21}, {73, 21}};
static lv_point_t lineGuide[2] = {{389, 40}, {389, 410}};
static lv_point_t lineColor[2] = {{3, 21}, {75, 21}};
static lv_obj_t *dialogSlots;
static lv_obj_t *panelMatch;
static lv_obj_t *panelHeader;
static lv_obj_t *labelHeader;
static lv_obj_t *buttonHeaderHelp;
static lv_obj_t *listMatch;
static lv_obj_t *listColors;
static lv_obj_t *panelPages;
static lv_obj_t *buttonPrevious;
static lv_obj_t *labelPage;
static lv_obj_t *imagePrevious;
static lv_obj_t *labelSlash;
static lv_obj_t *buttonNext;
static lv_obj_t *labelPageCount;
static lv_obj_t *imageNext;
static lv_obj_t *matchParent;
static lv_obj_t *panelSlotHint;
static lv_obj_t *buttonMatchHelp;
static int page;
static int pageCount;
static GcodeColor gcodeColors[16];
static GcodeColor unknownColor;
static void *unused1 __attribute__((unused));
static lv_point_t pressedPoint;
unsigned char printSlots[16];

static int GetPrintSlotsSize(void);
static bool HasGcodePla(void);
static bool IsRackPla(void);
static void PreviousPage(void);
static void NextPage(void);
static void ui_event_buttonPrevious(lv_event_t *e);
static void ui_event_buttonNext(lv_event_t *e);

static void ResetUnknownColor(void)
{
    int i __attribute__((unused)) = 0;
    __builtin_memset(&unknownColor, 0, 96);
    unknownColor.position = -1;
    unknownColor.length = 4294967295.0;
    strncpy(unknownColor.type, "?", 31);
    unknownColor.used = 1;
    unknownColor.unused3a[0] = 0;
    unknownColor.color = 0x83868B;
}

GcodeColor *GetGcodeColors(void)
{
    return gcodeColors;
}

GcodeColor *GetUnknownColor(void)
{
    return &unknownColor;
}

void ResetGcodeColors(void)
{
    int i = 0;
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_printer.c:108", "gcode info reset");
    __builtin_memset(gcodeColors, 0, 1536);
    for (i = 0; i <= 15; i++) {
        gcodeColors[i].position = -1;
        gcodeColors[i].length = 4294967295.0;
    }
}

void ForgetColorSlots(void)
{
    memset(printSlots, 255, 16);
}

unsigned char CountPrintSlots(void)
{
    signed char size = GetPrintSlotsSize();
    signed char ret = 0;
    for (int i = 0; i < size; i++) {
        if (IsCfsPosition(printSlots[i])) {
            ret++;
        }
    }
    return ret;
}

static int GetPrintSlotsSize(void)
{
    return 16;
}

unsigned char *GetPrintSlots(void)
{
    return printSlots;
}

int CheckRackMaterial(void)
{
    CfsSlot *slot = GetRackSlot();
    int count = 0;
    bool same = true;
    bool unknown = false;
    if (slot->state != 2 && (slot->state != 1 || slot->editState != 1)) {
        unknown = true;
    }
    slot->type[31] = 0;
    for (int i = 0; i <= 15; i++) {
        if (gcodeColors[i].used == 0) {
            continue;
        }
        count++;
        gcodeColors[i].mismatch = 0;
        logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_printer.c:165", "-----gcode type %s, extern type %s",
                 gcodeColors[i].type, slot->type);
        if (unknown) {
            continue;
        }
        if (strcmp(gcodeColors[i].type, slot->type) != 0) {
            same = false;
        }
    }
    unsigned char result = 0;
    if (count != 0) {
        if (!same) {
            result |= 4;
        }
        if (unknown) {
            result |= 2;
        }
    } else if (unknown) {
        result |= 2;
    }
    return result;
}

static void ParseColorValue(const char *colors, unsigned short length, unsigned char tool, GcodeColor *color)
{
    char *end = NULL;
    char *start = NULL;
    if (colors == NULL || color == NULL || length == 0 || tool > 15) {
        return;
    }
    start = (char *)colors;
    end = strchr(start, ';');
    int i = 0;
    char *rest;
    while (end != NULL) {
        if (end - start > 0 && i == tool) {
            char text[20] = {0};
            strncpy(text, start, LV_MIN((size_t)(end - start), sizeof(text) - 1));
            color->color = strtol(text + 1, &rest, 16);
            i++;
            break;
        }
        i++;
        start = end + 1;
        end = strchr(start, ';');
    }
    if (i == tool) {
        char text[20];
        strncpy(text, start, sizeof(text) - 1);
        color->color = strtol(text + 1, &rest, 16);
    }
}

static void ParseColorType(const char *materials, unsigned short length, unsigned char tool, GcodeColor *color)
{
    char *end = NULL;
    char *start = NULL;
    char *rest __attribute__((unused)) = NULL;
    if (materials == NULL || color == NULL || length == 0 || tool > 15) {
        return;
    }
    start = (char *)materials;
    end = strchr(start, ';');
    int i = 0;
    while (end != NULL) {
        if (end - start > 0 && i == tool) {
            strncpy(color->type, start, LV_MIN(end - start, 31));
            i++;
            break;
        }
        i++;
        start = end + 1;
        end = strchr(start, ';');
    }
    if (i == tool) {
        strncpy(color->type, start, 31);
    }
}

static void ParseColorWeight(const char *weights, unsigned short length, unsigned char tool, GcodeColor *color)
{
    char *end = NULL;
    char *start = NULL;
    if (weights == NULL || color == NULL || length == 0 || tool > 15) {
        return;
    }
    start = (char *)weights;
    end = strchr(start, ',');
    int i = 0;
    char *rest;
    while (end != NULL) {
        if (end - start > 0 && i == tool) {
            char text[20] = {0};
            strncpy(text, start, LV_MIN((size_t)(end - start), sizeof(text) - 1));
            color->weight = strtof(text, &rest);
            i++;
            break;
        }
        i++;
        start = end + 1;
        end = strchr(start, ',');
    }
    if (i == tool) {
        char text[20];
        strncpy(text, start, sizeof(text) - 1);
        color->weight = strtof(text, &rest);
    }
}

static bool ParseColorMatch(char *match, const char *colors, const char *lengths, const char *materials,
                            const char *weights)
{
    char *pair = NULL;
    char *slot = NULL;
    int count __attribute__((unused)) = 0;
    char ok __attribute__((unused)) = 1;
    GcodeColor *list = GetGcodeColors();
    if (match == NULL || list == NULL || colors == NULL || lengths == NULL || materials == NULL || weights == NULL) {
        return false;
    }
    pair = strtok(match, " ");
    int i __attribute__((unused)) = 0;
    while (pair != NULL) {
        slot = strrchr(pair, '=');
        if (slot != NULL) {
            char text[20] = {0};
            char chosen = FindCfsPosition(slot + 1);
            strncpy(text, pair, LV_MIN((size_t)(slot - pair), sizeof(text) - 1));
            int tool = FindCfsPosition(text);
            if (tool >= 0 && tool <= 15) {
                list[tool].position = chosen;
                list[tool].used = 1;
                ParseColorValue(colors, strlen(colors), tool, &list[tool]);
                ParseColorType(materials, strlen(materials), tool, &list[tool]);
                ParseColorWeight(weights, strlen(weights), tool, &list[tool]);
            }
        }
        pair = strtok(NULL, " ");
    }
    ShowMatchPanel(PreviewGetMatchPanel(), PreviewIsCfsOn() != 0);
    PreviewShowWeight();
    return true;
}

void SetGcodeColors(const char *colors, const char *lengths, const char *materials, const char *weights, char *match)
{
    int i __attribute__((unused)) = 0;
    char ok __attribute__((unused)) = 0;
    ResetGcodeColors();
    ResetUnknownColor();
    ClearCfsMatched();
    if (colors == NULL || lengths == NULL || materials == NULL || match == NULL || weights == NULL) {
        return;
    }
    if (match != NULL) {
        ParseColorMatch(match, colors, lengths, materials, weights);
    }
}

void SendColorMatch(void)
{
    int i = 0;
    int len = 0;
    char text[256] = {0};
    char tool[8] = {0};
    char slot[8] = {0};
    GcodeColor *all = GetGcodeColors();
    unsigned char count = CountGcodeColors();
    if (count != 0 && all != NULL) {
        int done = 0;
        for (i = 0; i <= 15; i++) {
            if (all[i].used == 0) {
                continue;
            }
            strncpy(tool, CfsPositionName(i), 7);
            strncpy(slot, CfsSlotName(all[i].position), 7);
            if (strlen(slot) == 0 || strlen(tool) == 0) {
                logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_printer.c:407", "can't find the match boxs id ");
                continue;
            }
            len = strlen(text);
            snprintf(&text[len], sizeof(text) - len, "%s=%s ", tool, slot);
            done++;
            if (done >= count) {
                break;
            }
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_printer.c:419", "the multicolor match info is (%s)", text);
    } else {
        if (unknownColor.position != 255) {
            strncpy(tool, CfsPositionName(0), 7);
            strncpy(slot, CfsSlotName(unknownColor.position), 7);
            snprintf(text, sizeof(text), "%s=%s", tool, slot);
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_printer.c:430", "the unkowncolor match info is (%s)", text);
    }
    CmdMatchColors(text);
}

void StorePrintSlots(void)
{
    int i = 0;
    int len __attribute__((unused)) = 0;
    char slot[8] = {0};
    GcodeColor *all = GetGcodeColors();
    unsigned char count = CountGcodeColors();
    ForgetColorSlots();
    int done = 0;
    if (count != 0 && all != NULL) {
        for (i = 0; i <= 15; i++) {
            if (all[i].used == 0) {
                continue;
            }
            strncpy(slot, CfsSlotName(all[i].position), 7);
            logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_printer.c:451",
                     "MaterMatchList item : %d, match mater ids : %s, mater id %d", i, slot, all[i].position);
            if (!IsCfsPosition(all[i].position)) {
                logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_printer.c:455", "can't find the match boxs id ");
                continue;
            }
            printSlots[done++] = all[i].position;
            if (done >= count) {
                break;
            }
        }
    } else if (unknownColor.position != 255) {
        strncpy(slot, CfsSlotName(unknownColor.position), 7);
        printSlots[done++] = unknownColor.position;
    }
    return;
}

unsigned char IsPrintWithPla(bool cfs)
{
    bool ret = false;
    GcodeColor *colors = GetGcodeColors();
    unsigned char count = CountGcodeColors();
    int done = 0;
    if (count != 0 && colors != NULL) {
        if (!cfs) {
            ret = HasGcodePla();
            return ret;
        }
        int i = 0;
        for (i = 0; i <= 15; i++) {
            if (colors[i].used == 0) {
                continue;
            }
            done++;
            if (strstr(colors[i].type, "PLA") != NULL) {
                ret = true;
                break;
            }
            if (done >= count) {
                break;
            }
        }
    } else {
        if (!cfs) {
            ret = IsRackPla();
            return ret;
        }
        if (unknownColor.position != 255 && strstr(GetCfsSlotType(unknownColor.position), "PLA") != NULL) {
            ret = true;
        }
    }
    return ret;
}

static bool HasGcodePla(void)
{
    bool ret = false;
    GcodeColor *colors = GetGcodeColors();
    unsigned char count = CountGcodeColors();
    int done = 0;
    if (count != 0 && colors != NULL) {
        int i = 0;
        for (i = 0; i <= 15; i++) {
            if (colors[i].used == 0) {
                continue;
            }
            done++;
            if (strstr(colors[i].type, "PLA") != NULL) {
                ret = true;
                break;
            }
            if (done >= count) {
                break;
            }
        }
    }
    return ret;
}

static bool IsRackPla(void)
{
    bool ret = false;
    CfsSlot *slot = GetRackSlot();
    if (strstr(slot->type, "PLA") != NULL) {
        ret = true;
    }
    return ret;
}

unsigned char CountGcodeColors(void)
{
    unsigned char i = 0;
    char ret = 0;
    for (i = 0; i <= 15; i++) {
        if (gcodeColors[i].used != 0) {
            ret++;
        }
    }
    return ret;
}

lv_obj_t *CreateGreenDot(lv_obj_t *parent, int x, int y)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_style_radius(panel, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panel, 8, 8);
    lv_obj_set_pos(panel, x, y);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    return panel;
}

static void ui_event_buttonSlot(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *parent = lv_obj_get_parent(target);
    GcodeColor *color = lv_event_get_user_data(e);
    CfsSlot *slot = NULL;
    unsigned int i = 0;
    if (code == LV_EVENT_CLICKED) {
        for (i = 0; i < lv_obj_get_child_cnt(parent); i++) {
            lv_obj_t *child = lv_obj_get_child(parent, i);
            if (child == target) {
                if (color != NULL) {
                    int row = i >> 2;
                    int seen = 0;
                    int boxNumber = 0;
                    for (signed char b = 0; b <= 3; b++) {
                        CfsBox *box = GetCfsBox(b);
                        if (box == NULL || box->present == 0) {
                            continue;
                        }
                        if (row == seen) {
                            boxNumber = box->number;
                            break;
                        }
                        seen++;
                    }
                    if (boxNumber <= 0 || boxNumber > 4) {
                        return;
                    }
                    signed char chosen = (i & 3) + (boxNumber - 1) * 4;
                    slot = GetCfsSlot(chosen);
                    if (slot == NULL) {
                        break;
                    }
                    color->position = chosen;
                    if (color->button != NULL) {
                        lv_obj_clear_flag(color->button, LV_OBJ_FLAG_HIDDEN);
                        lv_obj_set_style_bg_img_src(color->button, NULL, LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_set_style_bg_color(color->button, lv_color_hex(slot->color),
                                                  LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_set_style_bg_opa(color->button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                    }
                    if (color->slotLabel != NULL) {
                        lv_obj_set_style_text_color(color->slotLabel, ContrastColor(slot->color),
                                                    LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_label_set_text(color->slotLabel, CfsSlotShortName(chosen));
                    }
                    if (color->typeLabel != NULL) {
                        lv_obj_set_style_text_color(color->typeLabel, ContrastColor(slot->color),
                                                    LV_PART_MAIN | LV_STATE_DEFAULT);
                        bool isLong = false;
                        if (strlen(GetCfsSlotType(chosen)) > 6) {
                            isLong = true;
                        }
                        lv_label_set_text(color->typeLabel, GetCfsSlotType(chosen));
                        lv_obj_set_style_text_font(color->typeLabel, isLong ? lv_font14.font : lv_font18.font,
                                                   LV_PART_MAIN | LV_STATE_DEFAULT);
                    }
                    if (color->arrow != NULL) {
                        lv_obj_set_style_img_recolor(color->arrow, lv_color_hex(ContrastRgb(slot->color)),
                                                     LV_PART_MAIN | LV_STATE_DEFAULT);
                        lv_obj_set_style_img_recolor_opa(color->arrow, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                    }
                    if (color->line != NULL) {
                        lv_obj_set_style_line_color(color->line, ContrastColor(slot->color),
                                                    LV_PART_MAIN | LV_STATE_DEFAULT);
                    }
                    if (color->emptyLabel != NULL) {
                        lv_obj_add_flag(color->emptyLabel, LV_OBJ_FLAG_HIDDEN);
                    }
                    if (slot != NULL && slot->state == 1 && slot->editState != 1) {
                        if (color->button != NULL) {
                            lv_obj_set_style_bg_img_src(color->button, &ui_img_multi_color_printer_100x42,
                                                        LV_PART_MAIN | LV_STATE_DEFAULT);
                        }
                        if (color->slotLabel != NULL) {
                            lv_obj_set_style_text_color(color->slotLabel, lv_color_hex(0x000000),
                                                        LV_PART_MAIN | LV_STATE_DEFAULT);
                        }
                        if (color->typeLabel != NULL) {
                            lv_obj_set_style_text_color(color->typeLabel, lv_color_hex(0x000000),
                                                        LV_PART_MAIN | LV_STATE_DEFAULT);
                        }
                        if (color->typeLabel != NULL) {
                            lv_label_set_text(color->typeLabel, "?");
                        }
                        if (color->arrow != NULL) {
                            lv_obj_set_style_img_recolor(color->arrow, lv_color_hex(0x000000),
                                                         LV_PART_MAIN | LV_STATE_DEFAULT);
                            lv_obj_set_style_img_recolor_opa(color->arrow, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                        }
                        if (color->line != NULL) {
                            lv_obj_set_style_line_color(color->line, lv_color_hex(0x000000),
                                                        LV_PART_MAIN | LV_STATE_DEFAULT);
                        }
                    }
                }
                break;
            }
        }
        CloseSlotDialog();
        CheckSlotsChosen();
    }
}

static void AddSlotButton(lv_obj_t *parent, int x, int y, GcodeColor *color, unsigned char position)
{
    lv_obj_t *typeLabel = NULL;
    int width __attribute__((unused)) = 0;
    int height __attribute__((unused)) = 0;
    lv_color_t textColor = lv_color_hex(0x4E525A);
    CfsSlot *slot = GetCfsSlot(position);
    if (color == NULL || slot == NULL) {
        return;
    }
    textColor = lv_color_hex(ContrastRgb(slot->color));
    lv_obj_t *button = CreatePanel(parent, x, y, 83, 44, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(slot->color),
                                   255, 1);
    lv_obj_set_style_radius(button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_color(button, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_bg_img_src(button, &ui_img_multi_color_printer_83x44, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(button, 127, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_add_event_cb(button, ui_event_buttonSlot, LV_EVENT_CLICKED, color);
    lv_obj_t *nameBox = CreatePanel(button, 4, 0, 68, 17, LV_PART_MAIN | LV_STATE_DEFAULT, textColor, 0, 0);
    lv_obj_t *nameLabel = CreateLabel(nameBox, CfsSlotShortName(position), 2, 0, 68, 17, lv_font18.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(nameLabel, lv_color_hex(0x71757C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(nameLabel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(nameLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(nameLabel, LV_ALIGN_CENTER);
    lv_obj_set_style_text_line_space(nameLabel, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(nameLabel, textColor, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(nameLabel, lv_color_hex(0x4E525A), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_t *line = CreateLine(button, 1, lineSlot, 2, textColor);
    lv_obj_t *typeBox = CreatePanel(button, 4, 25, 68, 14, LV_PART_MAIN | LV_STATE_DEFAULT, textColor, 0, 0);
    bool isLong = false;
    if (strlen(slot->type) > 6) {
        isLong = true;
    }
    typeLabel = CreateLabel(typeBox, slot->type, 0, 0, 68, 14, isLong ? lv_font14.font : lv_font18.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(typeLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(typeLabel, LV_ALIGN_CENTER);
    lv_obj_set_style_pad_top(typeLabel, -4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(typeLabel, -4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(typeLabel, -10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(typeLabel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(typeLabel, textColor, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(typeLabel, lv_color_hex(0x4E525A), LV_PART_MAIN | LV_STATE_DISABLED);
    if (slot->state == 1 && slot->editState != 1) {
        lv_label_set_text(typeLabel, "?");
    }
    if (slot->state == 0) {
        lv_label_set_text(typeLabel, "/");
    }
    if (slot->state == 0 || (strcmp(slot->type, color->type) != 0 && CountGcodeColors() != 0 &&
                             (slot->state == 2 || (slot->state == 1 && slot->editState == 1)))) {
        lv_obj_add_state(button, LV_STATE_DISABLED);
        lv_obj_add_state(nameLabel, LV_STATE_DISABLED);
        lv_obj_add_state(typeLabel, LV_STATE_DISABLED);
        lv_obj_add_state(line, LV_STATE_DISABLED);
        lv_obj_set_style_line_color(line, lv_color_hex(0x4E525A), LV_PART_MAIN | LV_STATE_DISABLED);
    }
    if (slot->state == 1 && slot->editState == 2) {
        lv_obj_set_style_bg_img_src(button, &ui_img_multi_color_printer_83x44, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(nameLabel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_line_color(line, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(typeLabel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (position == color->position) {
        lv_obj_add_state(button, LV_STATE_FOCUSED);
        lv_obj_clear_state(button, LV_STATE_DISABLED);
    }
    CloseSlotHint();
}

static void ui_event_dialogSlots(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        CloseSlotDialog();
    }
}

static lv_obj_t *CreateSlotDialog(lv_obj_t *target, int x, int y, GcodeColor *color)
{
    (void)target;
    (void)x;
    lv_color_t background = lv_color_hex(0x4E525A);
    int boxY;
    unsigned char i = 0;
    unsigned char j = 0;
    unsigned char position = 0;
    unsigned char count = CountCfsBoxes();
    if (count == 0) {
        RETURN_NOTHING;
    }
    unsigned char rows = count;
    if (color == NULL) {
        RETURN_NOTHING;
    }
    if (rows * 72 + y > 480) {
        boxY = 0;
    } else {
        boxY = y;
    }
    lv_obj_t *panel = lv_obj_create(lv_layer_top());
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(panel, 0, 0);
    lv_obj_set_size(panel, 800, 480);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(panel, ui_event_dialogSlots, LV_EVENT_CLICKED, NULL);
    lv_obj_t *box = CreatePanel(panel, 378, boxY, 532, rows * 72 + 25, LV_PART_MAIN | LV_STATE_DEFAULT, background, 0,
                                0);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    if (boxY > 0) {
        lv_obj_t *pointer = CreateImage(box, &ui_img_shared_21x18, 325, 8, 14, 16, 1);
        lv_img_set_angle(pointer, 1800);
        lv_img_set_zoom(pointer, 170);
        lv_obj_set_style_img_recolor(pointer, background, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(pointer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_obj_t *list = CreatePanel(box, 0, 20, 414, rows * 72, LV_PART_MAIN | LV_STATE_DEFAULT, background, 255, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(list, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(list, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
    int shown = 0;
    for (i = 0; i <= 3; i++) {
        CfsBox *cfs = GetCfsBox(i);
        if (cfs == NULL || cfs->present == 0) {
            continue;
        }
        shown++;
        if (shown > count) {
            break;
        }
        for (j = 0; j <= 3; j++) {
            position = (unsigned char)(cfs->number * 4 - 4) + j;
            int buttonX;
            AddSlotButton(list, buttonX, boxY, color, position);
        }
    }
    return panel;
}

static int ui_event_buttonColor(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_coord_t x22 = lv_obj_get_x2(target);
    lv_coord_t y22 = lv_obj_get_y2(target->parent);
    GcodeColor *color = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        CloseSlotDialog();
        dialogSlots = CreateSlotDialog(target, x22 - 30, y22 + 50, color);
    }
}

void CloseSlotDialog(void)
{
    if (dialogSlots != NULL) {
        DeleteObj(&dialogSlots);
    }
}

static void ShowSlotGuide(void)
{
    lv_color_t background = lv_color_hex(0x29292C);
    lv_obj_t *screen = CreatePanel(lv_layer_top(), 0, 0, 800, 480, LV_PART_MAIN | LV_STATE_DEFAULT,
                                   lv_color_hex(0x000000), 239, 0);
    lv_obj_set_style_radius(screen, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(screen, NULL, LV_EVENT_CLICKED, NULL);
    lv_obj_t *box = CreatePanel(screen, 60, 44, 680, 391, LV_PART_MAIN | LV_STATE_DEFAULT, background, 255, 0);
    lv_obj_set_style_radius(box, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(box, (void *)ui_event_CloseCfsDialog, LV_EVENT_CLICKED, NULL);
    lv_obj_t *title = CreateLabel(box, textFilamentSelectionInstruction[GetLanguage()], 0, 10, 680, 32, lv_font28.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(title, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(title, LV_ALIGN_TOP_MID, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *cross = CreateImage(screen, &ui_img_shared_23x23, 705, 58, 23, 23, 0);
    LV_UNUSED(cross);
    CreateImage(box, &ui_img_multi_color_printer_218x85, 30, 63, 218, 85, 0);
    CreateImage(box, &ui_img_multi_color_printer_122x42, 45, 165, 122, 42, 0);
    CreateImage(box, &ui_img_multi_color_printer_422x97, 37, 214, 422, 97, 0);
    lv_obj_t *usedLabel = CreateLabel(box, textFilamentUsedInThisPrintTask[GetLanguage()], 258, 75, 460, 45,
                                      lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(usedLabel, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(usedLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(usedLabel, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(usedLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(usedLabel, -5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *slotLabel = CreateLabel(box, textCFSSlotForThisFilament[GetLanguage()], 258, 130, 460, 32, lv_font22.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(slotLabel, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(slotLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(slotLabel, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(slotLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *manualLabel = CreateLabel(box, textPleaseManuallySelectCFSSlots[GetLanguage()], 175, 168, 500, 45,
                                        lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(manualLabel, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(manualLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(manualLabel, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(manualLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(manualLabel, -5, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void ShowPrintModeGuide(void)
{
    lv_color_t background = lv_color_hex(0x29292C);
    lv_obj_t *screen = CreatePanel(lv_layer_top(), 0, 0, 800, 480, LV_PART_MAIN | LV_STATE_DEFAULT,
                                   lv_color_hex(0x000000), 239, 0);
    lv_obj_set_style_radius(screen, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(screen, NULL, LV_EVENT_CLICKED, NULL);
    lv_obj_t *box = CreatePanel(screen, 30, 20, 760, 420, LV_PART_MAIN | LV_STATE_DEFAULT, background, 255, 0);
    lv_obj_set_style_radius(box, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(box, (void *)ui_event_CloseCfsDialog, LV_EVENT_CLICKED, NULL);
    lv_obj_t *cross = CreateImage(box, &ui_img_shared_23x23, 721, 17, 23, 23, 0);
    LV_UNUSED(cross);
    lv_obj_t *cfsTitle = CreateLabel(box, textPrintWithCFS[GetLanguage()], 43, 45, 320, 32, lv_font32.font,
                                     LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(cfsTitle, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(cfsTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(cfsTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(cfsTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *cfsLabel = CreateLabel(box, textPrintWithCFSFilament[GetLanguage()], 43, 84, 320, 52, lv_font22.font,
                                     LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(cfsLabel, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(cfsLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(cfsLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    char cfsPicture[256] = {0};
    if (deviceModel == 1015) {
        snprintf(cfsPicture, sizeof(cfsPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "multicolor_box_k2.png");
        CreateImage(box, cfsPicture, 50, 157, 246, 196, 0);
    } else if (deviceModel == 1014) {
        snprintf(cfsPicture, sizeof(cfsPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "multicolor_box_k2pro.png");
        CreateImage(box, cfsPicture, 50, 157, 246, 196, 0);
    } else {
        CreateImage(box, &ui_img_multi_color_printer_230x220, 69, 157, 228, 218, 0);
    }
    lv_obj_t *line = CreateLine(screen, 1, lineGuide, 2, lv_color_hex(0x9DA2AB));
    LV_UNUSED(line);
    lv_obj_t *rackTitle = CreateLabel(box, textPrintWithoutCFS[GetLanguage()], 413, 45, 380, 32, lv_font32.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(rackTitle, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rackTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(rackTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(rackTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *rackLabel = CreateLabel(box, textPrintWithSpoolHolderFilament[GetLanguage()], 413, 85, 320, 52,
                                      lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(rackLabel, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rackLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(rackLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    char rackPicture[256] = {0};
    int rackX = 437;
    int rackY = 142;
    if (deviceModel == 1015) {
        if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
            snprintf(rackPicture, sizeof(rackPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_spool_holder_Z2.png");
        } else {
            snprintf(rackPicture, sizeof(rackPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_spool_holder_k2.png");
        }
    } else if (deviceModel == 1017) {
        rackX = 400;
        snprintf(rackPicture, sizeof(rackPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "img_spool_holder_k2_s1.png");
    } else if (deviceModel == 1014) {
        if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
            snprintf(rackPicture, sizeof(rackPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_spool_holder_GS04.png");
        } else {
            snprintf(rackPicture, sizeof(rackPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_spool_holder_k2pro.png");
        }
    } else if (deviceModel == 1018) {
        rackX = 490;
        rackY = 132;
        snprintf(rackPicture, sizeof(rackPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "img_f028_spool_holder.png");
    } else {
        snprintf(rackPicture, sizeof(rackPicture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "img_spool_holder.png");
    }
    CreateImage(box, rackPicture, rackX, rackY, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
}

static int ui_event_buttonMatchHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowPrintModeGuide();
    }
}

void CreateMatchHelp(lv_obj_t *parent, int x)
{
    if (buttonMatchHelp == NULL) {
        buttonMatchHelp = CreateRoundButton(parent, x, 4, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255,
                                            12, "?", (void *)ui_event_buttonMatchHelp);
        lv_obj_set_ext_click_area(buttonMatchHelp, 40);
    }
}

void AlignMatchHelp(const lv_obj_t *base, int x)
{
    if (buttonMatchHelp != NULL && base != NULL) {
        lv_obj_align_to(buttonMatchHelp, base, LV_ALIGN_OUT_RIGHT_MID, x, 0);
    }
}

void HideMatchHelp(bool hide)
{
    if (buttonMatchHelp != NULL) {
        if (hide) {
            if (!lv_obj_has_flag(buttonMatchHelp, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_add_flag(buttonMatchHelp, LV_OBJ_FLAG_HIDDEN);
            }
        } else if (lv_obj_has_flag(buttonMatchHelp, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_clear_flag(buttonMatchHelp, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

unsigned char CheckSlotsChosen(void)
{
    unsigned char i = 0;
    unsigned char count = CountGcodeColors();
    bool missing = false;
    if (PreviewIsCfsOn() == 0) {
        return missing;
    }
    if (count != 0) {
        int done = 0;
        for (i = 0; i <= 15; i++) {
            if (gcodeColors[i].used == 0) {
                continue;
            }
            done++;
            if (gcodeColors[i].position == 255) {
                missing = true;
                break;
            }
            if (done >= count) {
                break;
            }
        }
    } else if (unknownColor.position == 255) {
        missing = true;
    }
    if (missing && panelSlotHint != NULL) {
        return missing;
    }
    if (!missing) {
        if (panelSlotHint != NULL) {
            DeleteObj(&panelSlotHint);
        }
        return missing;
    }
    lv_color_t background = lv_color_hex(0x565962);
    if (matchParent == NULL) {
        return missing;
    }
    panelSlotHint = CreatePanel(matchParent, 325, 255, 355, 99, LV_PART_MAIN | LV_STATE_DEFAULT, background, 255, 0);
    lv_obj_set_style_radius(panelSlotHint, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelSlotHint, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *label = CreateLabel(panelSlotHint, textPleaseManuallySelectCFSSlotsFor[GetLanguage()], 0, 0, 340, 99,
                                  lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(label, 1);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(label, background, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_line_space(label, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    return missing;
}

void CloseSlotHint(void)
{
    if (lv_obj_is_valid(panelSlotHint)) {
        DeleteObj(&panelSlotHint);
    }
}

int CheckSlots(void)
{
    unsigned char i = 0;
    unsigned char all = CountGcodeColors();
    signed char ret = 0;
    CfsSlot *slot = NULL;
    if (all != 0) {
        int count = 0;
        for (i = 0; i <= 15; i++) {
            if (gcodeColors[i].used == 0) {
                continue;
            }
            slot = GetCfsSlot(gcodeColors[i].position);
            if (slot == NULL) {
                continue;
            }
            count++;
            if (slot->state == 0) {
                ret |= 1;
            } else if (slot->state != 2 && (slot->state != 1 || slot->editState != 1)) {
                ret |= 2;
            } else if (strcmp(slot->type, gcodeColors[i].type) != 0) {
                ret |= 4;
            }
            if (count >= all) {
                break;
            }
        }
    } else {
        slot = GetCfsSlot(unknownColor.position);
        if (slot != NULL && slot->state != 2 && (slot->state != 1 || slot->editState != 1)) {
            ret |= 2;
        }
    }
    return ret;
}

static int ui_event_panelHeader(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowSlotGuide();
    }
}

static void ui_event_panelPages(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSING) {
        lv_indev_t *act = lv_indev_get_act();
        if (act == NULL) {
            return;
        }
        lv_indev_get_point(act, &pressedPoint);
    } else if (code == LV_EVENT_RELEASED) {
        if (panelPages == NULL) {
            return;
        }
        lv_area_t left;
        lv_obj_get_coords(panelPages, &left);
        left.x2 = (left.x1 + left.x2) / 2;
        if (_lv_area_is_point_on(&left, &pressedPoint, 0)) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_printer.c:1335", "gcode info to prev page");
            PreviousPage();
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_printer.c:1340", "gcode info to next page");
            NextPage();
        }
    }
}

static void PreviousPage(void)
{
    if (page <= 0) {
        return;
    }
    char text[8] = {0};
    page--;
    if (page <= 0) {
        page = 0;
        lv_obj_add_state(labelPage, LV_STATE_DISABLED);
        if (buttonPrevious != NULL) {
            lv_obj_add_state(buttonPrevious, LV_STATE_DISABLED);
        }
        lv_obj_set_style_img_recolor(imagePrevious, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imagePrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_state(labelPageCount, LV_STATE_DISABLED);
        if (buttonNext != NULL) {
            lv_obj_clear_state(buttonNext, LV_STATE_DISABLED);
        }
        lv_obj_set_style_img_recolor(imageNext, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_obj_clear_state(labelPageCount, LV_STATE_DISABLED);
        if (buttonNext != NULL) {
            lv_obj_clear_state(buttonNext, LV_STATE_DISABLED);
        }
        lv_obj_set_style_img_recolor(imageNext, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    snprintf(text, sizeof(text), "%d", page + 1);
    lv_label_set_text(labelPage, text);
    char marginX __attribute__((unused)) = 6;
    char marginY __attribute__((unused)) = 15;
    extern int UndeclaredDrawMatchList() __asm__("DrawMatchList");
    UndeclaredDrawMatchList(1, page);
}

static void NextPage(void)
{
    if (pageCount - 1 <= page) {
        return;
    }
    page++;
    char text[8] = {0};
    snprintf(text, sizeof(text), "%d", page + 1);
    lv_label_set_text(labelPage, text);
    if (pageCount - 1 <= page) {
        page = pageCount - 1;
        lv_obj_add_state(labelPageCount, LV_STATE_DISABLED);
        if (buttonNext != NULL) {
            lv_obj_add_state(buttonNext, LV_STATE_DISABLED);
        }
        lv_obj_set_style_img_recolor(imageNext, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_state(labelPage, LV_STATE_DISABLED);
        if (buttonPrevious != NULL) {
            lv_obj_clear_state(buttonPrevious, LV_STATE_DISABLED);
        }
        lv_obj_set_style_img_recolor(imagePrevious, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imagePrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_obj_clear_state(labelPage, LV_STATE_DISABLED);
        if (buttonPrevious != NULL) {
            lv_obj_clear_state(buttonPrevious, LV_STATE_DISABLED);
        }
        lv_obj_set_style_img_recolor(imagePrevious, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imagePrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    char marginX __attribute__((unused)) = 6;
    char marginY __attribute__((unused)) = 15;
    extern int UndeclaredDrawMatchList() __asm__("DrawMatchList");
    UndeclaredDrawMatchList(1, page);
}

static void ui_event_buttonPrevious(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PreviousPage();
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        NextPage();
    }
}

static lv_obj_t *CreateMatchItem(lv_obj_t *parent, int x, int y, GcodeColor *color, int border)
{
    lv_obj_t *emptyMark = NULL;
    unsigned int slotColor = 0x525151;
    if (color == NULL) {
        return NULL;
    }
    CfsSlot *slot = GetCfsSlot(color->position);
    if (slot != NULL) {
        slotColor = slot->color & 0xFFFFFF;
    }
    lv_obj_t *item = CreatePanel(parent, x, y, 262, 46, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(color->color), 0,
                                 border);
    lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(item, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *colorBox = CreatePanel(item, 0, 0, 110, 40, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(color->color),
                                     255, border);
    lv_obj_set_style_radius(colorBox, 80, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *colorLabel = CreateLabel(colorBox, color->type, 0, 0, 110, 40, lv_font18.font,
                                       LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(colorLabel, lv_color_hex(color->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(colorLabel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(colorLabel, lv_color_hex(ContrastRgb(color->color)), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(colorLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(colorLabel, LV_ALIGN_CENTER);
    CreateImage(item, &ui_img_multi_color_printer_10x14, 128, 13, 10, 14, 0);
    lv_obj_t *slotButton = CreatePanel(item, 162, 0, 100, 42, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(slotColor),
                                       255, 1);
    lv_obj_set_style_radius(slotButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(slotButton, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_color(slotButton, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(slotButton, 1, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_add_event_cb(slotButton, (void *)ui_event_buttonColor, LV_EVENT_CLICKED, color);
    lv_obj_t *nameBox = CreatePanel(slotButton, 4, 0, 68, 17, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(slotColor),
                                    0, 0);
    lv_obj_t *nameLabel = CreateLabel(nameBox, CfsSlotShortName(color->position), 2, 0, 68, 17, lv_font18.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(nameLabel, lv_color_hex(0x71757C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(nameLabel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(nameLabel, ContrastColor(slotColor), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(nameLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(nameLabel, LV_ALIGN_CENTER);
    lv_obj_set_style_text_color(nameLabel, lv_color_hex(0x4E525A), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_t *separator = CreateLine(slotButton, 1, lineColor, 2, ContrastColor(slotColor));
    lv_obj_t *typeBox = CreatePanel(slotButton, 4, 23, 68, 14, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(slotColor),
                                    0, 0);
    lv_obj_t *slotType = NULL;
    bool isLong = false;
    const char *typeName = GetCfsSlotType(color->position);
    if (typeName != NULL && strlen(typeName) > 6) {
        isLong = true;
    }
    slotType = CreateLabel(typeBox, typeName, 0, 0, 68, 14, isLong ? lv_font14.font : lv_font18.font,
                           LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(slotType, LV_SIZE_CONTENT);
    lv_obj_set_align(slotType, LV_ALIGN_CENTER);
    lv_obj_set_style_text_color(slotType, ContrastColor(slotColor), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(slotType, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_down_vector.png");
    lv_obj_t *arrowImage = CreateImage(slotButton, text, 81, 19, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_set_style_img_recolor(arrowImage, lv_color_hex(ContrastRgb(slotColor)), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(arrowImage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (color->position == 255) {
        emptyMark = CreateLabel(item, "- -", 162, 0, 100, 40, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(emptyMark, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(emptyMark, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(emptyMark, lv_color_hex(0xFF8A00), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(slotButton, lv_color_hex(0x3C3F46), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(emptyMark, lv_color_hex(0x3C3F46), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(emptyMark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(emptyMark, lv_color_hex(0xFF8A00), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(emptyMark, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(emptyMark, (void *)ui_event_buttonColor, LV_EVENT_CLICKED, color);
        lv_obj_add_flag(slotButton, LV_OBJ_FLAG_HIDDEN);
    }
    if (slot != NULL && slot->state == 1 && slot->editState != 1) {
        lv_obj_set_style_bg_img_src(slotButton, &ui_img_multi_color_printer_100x42, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(nameLabel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_line_color(separator, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor(arrowImage, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(arrowImage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(slotType, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(slotType, "?");
    }
    color->button = slotButton;
    color->slotLabel = nameLabel;
    color->typeLabel = slotType;
    color->arrow = arrowImage;
    color->emptyLabel = emptyMark;
    color->line = separator;
    return item;
}

static void AddMatchItem(lv_obj_t *parent, int x, int y, GcodeColor *color, int border)
{
    (void)x;
    (void)y;
    lv_obj_t *item = NULL;
    item = CreateMatchItem(parent, 0, 0, color, border);
    if (item != NULL) {
        lv_obj_set_size(item, 262, 42);
        lv_obj_center(item);
    }
}

static lv_obj_t *AddColorItem(lv_obj_t *parent, int x, int y, int width, int height, GcodeColor *color, int border)
{
    int offset = 0;
    LV_UNUSED(offset);
    if (color == NULL) {
        RETURN_NOTHING;
    }
    lv_obj_t *item = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT,
                                 lv_color_hex(color->color), 255, border);
    lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(item, 31, LV_PART_MAIN | LV_STATE_DEFAULT);
    offset = strlen(color->type) > 5 ? -3 : 4;
    bool isLong = false;
    if (strlen(color->type) > 6) {
        isLong = true;
    }
    lv_obj_t *label = CreateLabel(item, color->type, 2, 0, width - 4, height, isLong ? lv_font14.font : lv_font18.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(label, lv_color_hex(color->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(label, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_align(label, LV_ALIGN_CENTER);
    lv_obj_set_style_text_line_space(label, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(ContrastRgb(color->color)), LV_PART_MAIN | LV_STATE_DEFAULT);
    return item;
}

static void CreatePagePanel(lv_obj_t *parent, int x, int y)
{
    (void)x;
    (void)y;
    if (panelPages != NULL) {
        return;
    }
    panelPages = CreatePanel(parent, 0, 0, 106, 56, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 0, 0);
    lv_obj_set_style_radius(panelPages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_x(panelPages, -4);
    lv_obj_set_align(panelPages, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(panelPages, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(panelPages, ui_event_panelPages, LV_EVENT_ALL, NULL);
    lv_obj_add_flag(panelPages, LV_OBJ_FLAG_HIDDEN);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "color_fila_next.png");
    imageNext = lv_img_create(panelPages);
    lv_img_set_src(imageNext, text);
    lv_obj_set_width(imageNext, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNext, LV_SIZE_CONTENT);
    lv_obj_set_align(imageNext, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(imageNext, -10);
    lv_obj_set_style_img_recolor(imageNext, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "color_fila_prev.png");
    imagePrevious = lv_img_create(panelPages);
    lv_img_set_src(imagePrevious, text);
    lv_obj_set_width(imagePrevious, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePrevious, LV_SIZE_CONTENT);
    lv_obj_set_align(imagePrevious, LV_ALIGN_LEFT_MID);
    lv_obj_set_x(imagePrevious, 10);
    lv_obj_set_style_img_recolor(imagePrevious, lv_color_hex(0x606163), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imagePrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSlash = CreateLabel(panelPages, "/", 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                             LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSlash, 127, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelSlash, LV_ALIGN_CENTER);
    labelPageCount = CreateLabel(panelPages, "1", 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPageCount, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(labelPageCount, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_align_to(labelPageCount, labelSlash, LV_ALIGN_OUT_RIGHT_MID, 3, 0);
    labelPage = CreateLabel(panelPages, "1", 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPage, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(labelPage, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_align_to(labelPage, labelSlash, LV_ALIGN_OUT_LEFT_MID, -3, 0);
}

static void ShowPagePanel(void)
{
    pageCount = CountGcodeColors() / 4;
    if (CountGcodeColors() % 4 != 0) {
        pageCount++;
    }
    pageCount = pageCount >= 16 ? 16 : pageCount;
    if (panelPages != NULL) {
        lv_obj_clear_flag(panelPages, LV_OBJ_FLAG_HIDDEN);
        if (labelPageCount != NULL) {
            lv_label_set_text_fmt(labelPageCount, "%d", pageCount);
        }
        if (labelPage != NULL) {
            lv_label_set_text(labelPage, "1");
        }
        if (pageCount <= page) {
            lv_obj_add_state(labelPageCount, LV_STATE_DISABLED);
            lv_obj_set_style_img_recolor(imageNext, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_img_recolor_opa(imageNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        if (page == 0) {
            lv_obj_add_state(labelPage, LV_STATE_DISABLED);
            lv_obj_set_style_img_recolor(imagePrevious, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_img_recolor_opa(imagePrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}

static lv_obj_t *CreateShownPagePanel(lv_obj_t *parent, int x, int y, const char *text, lv_event_cb_t previous,
                                      lv_event_cb_t next)
{
    (void)x;
    (void)y;
    (void)text;
    (void)previous;
    (void)next;
    char number[8] = {0};
    pageCount = CountGcodeColors() / 4;
    if (CountGcodeColors() % 4 != 0) {
        pageCount++;
    }
    pageCount = pageCount >= 16 ? 16 : pageCount;
    panelPages = CreatePanel(parent, 0, 0, 106, 56, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 0, 0);
    lv_obj_set_style_radius(panelPages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPages, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_x(panelPages, -4);
    lv_obj_set_align(panelPages, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(panelPages, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(panelPages, ui_event_panelPages, LV_EVENT_ALL, NULL);
    char picture[256] = {0};
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "color_fila_next.png");
    imageNext = lv_img_create(panelPages);
    lv_img_set_src(imageNext, picture);
    lv_obj_set_width(imageNext, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNext, LV_SIZE_CONTENT);
    lv_obj_set_align(imageNext, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(imageNext, -10);
    lv_obj_set_style_img_recolor(imageNext, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "color_fila_prev.png");
    imagePrevious = lv_img_create(panelPages);
    lv_img_set_src(imagePrevious, picture);
    lv_obj_set_width(imagePrevious, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePrevious, LV_SIZE_CONTENT);
    lv_obj_set_align(imagePrevious, LV_ALIGN_LEFT_MID);
    lv_obj_set_x(imagePrevious, 10);
    lv_obj_set_style_img_recolor(imagePrevious, lv_color_hex(0x606163), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imagePrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSlash = CreateLabel(panelPages, "/", 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                             LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSlash, 127, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelSlash, LV_ALIGN_CENTER);
    snprintf(number, sizeof(number), "%d", pageCount);
    labelPageCount = CreateLabel(panelPages, number, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPageCount, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(labelPageCount, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_align_to(labelPageCount, labelSlash, LV_ALIGN_OUT_RIGHT_MID, 3, 0);
    labelPage = CreateLabel(panelPages, "1", 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPage, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(labelPage, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_align_to(labelPage, labelSlash, LV_ALIGN_OUT_LEFT_MID, -3, 0);
    if (pageCount <= page) {
        lv_obj_add_state(labelPageCount, LV_STATE_DISABLED);
        lv_obj_set_style_img_recolor(imageNext, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (page == 0) {
        lv_obj_add_state(labelPage, LV_STATE_DISABLED);
        lv_obj_set_style_img_recolor(imagePrevious, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imagePrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    return NULL;
}

static lv_obj_t *CreateMatchList(lv_obj_t *parent, int x, int y, unsigned char index)
{
    unsigned char i = 0;
    unsigned char count = CountGcodeColors();
    lv_obj_t *panel = NULL;
    panel = lv_obj_create(parent);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    SetObjBackground(panel, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255, 0);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN_WRAP);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_gap(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(panel, x, y);
    lv_obj_set_size(panel, 300, 227);
    if (count != 0) {
        int seen = 0;
        for (i = 0; i <= 15; i++) {
            if (gcodeColors[i].used == 0) {
                continue;
            }
            if (seen >= index * 4 && seen < (index + 1) * 4 && seen < count) {
                AddMatchItem(panel, 0, 0, &gcodeColors[i], 0);
            }
            seen++;
        }
    } else {
        ResetUnknownColor();
        AddMatchItem(panel, 0, 0, &unknownColor, 0);
    }
    return panel;
}

static lv_obj_t *CreateList(lv_obj_t *parent, int x, int y, bool cfs)
{
    unsigned char i = 0;
    unsigned char count = CountGcodeColors();
    lv_obj_t *panel = NULL;
    int width = 65;
    int height = 36;
    unsigned int boxes = CountCfsBoxes();
    if (boxes != 0 && cfs) {
        panel = CreateMatchList(parent, x, y, 0);
    } else {
        panel = lv_obj_create(parent);
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
        SetObjBackground(panel, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255, 0);
        lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_pos(panel, x, y);
        if (boxes == 0) {
            lv_obj_set_size(panel, 300, 261);
        } else {
            lv_obj_set_size(panel, 300, 227);
        }
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (count > 12) {
            height = 32;
        }
        if (count > 3) {
            width = 64;
        }
        if (count != 0) {
            int done = 0;
            for (i = 0; i <= 15; i++) {
                if (gcodeColors[i].used != 0) {
                    if (done < count) {
                        AddColorItem(panel, 0, 0, width, height, &gcodeColors[i], 0);
                    }
                    done++;
                }
            }
        } else {
            ResetUnknownColor();
            AddColorItem(panel, 0, 0, width, height, &unknownColor, 0);
        }
        if (CountGcodeColors() > 1 && cfs) {
            lv_obj_t *noCfsLabel = CreateLabel(panel, textNoCFSDetectedPrintingWithFilaments[GetLanguage()], 0, 0, 296,
                                               64, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(noCfsLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_color(noCfsLabel, lv_color_hex(0xFFD15B), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        if (!cfs) {
            lv_obj_t *cfsOffLabel = CreateLabel(panel, textCFSNotEnabledPrintingWithFilaments[GetLanguage()], 0, 0, 296,
                                                64, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_align(cfsOffLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_text_color(cfsOffLabel, lv_color_hex(0xFFD15B), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    return panel;
}

static int CreateLists(lv_obj_t *parent, int x, int y)
{
    if (listMatch == NULL) {
        listMatch = lv_obj_create(parent);
        lv_obj_clear_flag(listMatch, LV_OBJ_FLAG_SCROLLABLE);
        SetObjBackground(listMatch, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255, 0);
        lv_obj_set_flex_align(listMatch, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_flex_flow(listMatch, LV_FLEX_FLOW_COLUMN_WRAP);
        lv_obj_set_style_pad_all(listMatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(listMatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_gap(listMatch, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_pos(listMatch, x, y);
        lv_obj_set_size(listMatch, 300, 227);
        lv_obj_add_flag(listMatch, LV_OBJ_FLAG_HIDDEN);
    }
    if (listColors == NULL) {
        listColors = lv_obj_create(parent);
        lv_obj_clear_flag(listColors, LV_OBJ_FLAG_SCROLLABLE);
        SetObjBackground(listColors, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255, 0);
        lv_obj_set_flex_align(listColors, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_flex_flow(listColors, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_style_pad_all(listColors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(listColors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_pos(listColors, x, y);
        lv_obj_set_size(listColors, 300, 261);
    }
}

static void DrawColorList(void)
{
    if (listColors == NULL) {
        return;
    }
    if (lv_obj_get_child_cnt(listColors) != 0) {
        lv_obj_clean(listColors);
    }
    if (!lv_obj_has_flag(listMatch, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(listMatch, LV_OBJ_FLAG_HIDDEN);
    }
    if (lv_obj_has_flag(listColors, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_clear_flag(listColors, LV_OBJ_FLAG_HIDDEN);
    }
    if (CountCfsBoxes() == 0) {
        lv_obj_set_height(listColors, 261);
    } else {
        lv_obj_set_height(listColors, 227);
    }
    unsigned char i = 0;
    unsigned char count = CountGcodeColors();
    int width = 65;
    int height = 36;
    signed char gap = 10;
    if (count > 12) {
        height = 32;
        if (CountCfsBoxes() != 0) {
            gap = 5;
        }
    }
    if (count > 3) {
        width = 64;
    }
    lv_obj_set_style_pad_row(listColors, gap, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (count != 0) {
        int done = 0;
        for (i = 0; i <= 15; i++) {
            if (gcodeColors[i].used != 0) {
                if (done < count) {
                    AddColorItem(listColors, 0, 0, width, height, &gcodeColors[i], 0);
                }
                done++;
            }
        }
    } else {
        ResetUnknownColor();
        AddColorItem(listColors, 0, 0, width, height, &unknownColor, 0);
    }
    if (CountCfsBoxes() != 0) {
        lv_obj_t *cfsOffLabel = CreateLabel(listColors, textCFSNotEnabledPrintingWithFilaments[GetLanguage()], 0, 0,
                                            296, LV_SIZE_CONTENT, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(cfsOffLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(cfsOffLabel, lv_color_hex(0xFFD15B), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_obj_t *noCfsLabel = CreateLabel(listColors, textNoCFSDetectedPrintingWithFilaments[GetLanguage()], 0, 0, 296,
                                           LV_SIZE_CONTENT, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(noCfsLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(noCfsLabel, lv_color_hex(0xFFD15B), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void DrawMatchList(unsigned char cfs, unsigned char index)
{
    (void)cfs;
    if (listMatch == NULL) {
        return;
    }
    if (lv_obj_get_child_cnt(listMatch) != 0) {
        lv_obj_clean(listMatch);
    }
    if (!lv_obj_has_flag(listColors, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(listColors, LV_OBJ_FLAG_HIDDEN);
    }
    if (lv_obj_has_flag(listMatch, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_clear_flag(listMatch, LV_OBJ_FLAG_HIDDEN);
    }
    unsigned char i = 0;
    unsigned char count = CountGcodeColors();
    if (count != 0) {
        int seen = 0;
        for (i = 0; i <= 15; i++) {
            if (gcodeColors[i].used == 0) {
                continue;
            }
            if (seen >= index * 4 && seen < (index + 1) * 4 && seen < count) {
                AddMatchItem(listMatch, 0, 0, &gcodeColors[i], 0);
            }
            seen++;
        }
    } else {
        ResetUnknownColor();
        AddMatchItem(listMatch, 0, 0, &unknownColor, 0);
    }
}

static void DrawLists(unsigned char cfs, unsigned char index)
{
    if (panelMatch == NULL) {
        return;
    }
    if (CountCfsBoxes() != 0 && cfs) {
        DrawMatchList(cfs, index);
    } else {
        DrawColorList();
    }
    return;
}

void CreateShownMatchPanel(lv_obj_t *parent, bool cfs)
{
    int helpX = 80;
    char marginX = 6;
    char marginY = 15;
    panelMatch = CreatePanel(parent, marginX + 388, 0, 298, marginY + 306, LV_PART_MAIN | LV_STATE_DEFAULT,
                             lv_color_hex(0x2D2E31), 0, 0);
    lv_obj_set_style_radius(panelMatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *header = CreatePanel(panelMatch, marginX, 10, 190, 40, LV_PART_MAIN | LV_STATE_DEFAULT,
                                   lv_color_hex(0x2D2E31), 0, 0);
    lv_obj_add_flag(header, LV_OBJ_FLAG_CLICKABLE);
    if (CountCfsBoxes() != 0) {
        lv_obj_add_event_cb(header, (void *)ui_event_panelHeader, LV_EVENT_CLICKED, NULL);
    }
    if (GetLanguage() != 0) {
        helpX = 160;
    }
    lv_obj_t *title = NULL;
    if (cfs) {
        title = CreateLabel(header, textFilamentSelection[GetLanguage()], 0, 4, LV_SIZE_CONTENT, 32, lv_font18.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        title = CreateLabel(header, textFilament_1[GetLanguage()], 0, 4, LV_SIZE_CONTENT, 32, lv_font18.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(title, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(title, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *help = NULL;
    if (cfs && CountCfsBoxes() != 0) {
        help = CreateRoundButton(header, helpX, 4, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255, 12,
                                 "?", (void *)ui_event_panelHeader);
        lv_obj_align_to(help, title, LV_ALIGN_OUT_RIGHT_MID, 3, -3);
    }
    lv_obj_update_layout(title);
    lv_coord_t width = lv_obj_get_width(title);
    if (help != NULL) {
        lv_obj_update_layout(help);
        width += lv_obj_get_width(help) + 3;
    }
    width += 3;
    lv_obj_set_width(header, width);
    if (CountGcodeColors() > 4 && cfs && CountCfsBoxes() != 0) {
        page = 0;
        CreateShownPagePanel(panelMatch, marginX + width, 0, "<  1", ui_event_buttonPrevious, ui_event_buttonNext);
    }
    listMatch = CreateList(panelMatch, marginX, marginY + 40, cfs);
}

static void CreateMatchPanel(lv_obj_t *parent)
{
    if (panelMatch != NULL) {
        return;
    }
    int helpX = 80;
    char marginX = 6;
    char marginY = 8;
    panelMatch = CreatePanel(parent, marginX + 388, 0, 298, marginY + 306, LV_PART_MAIN | LV_STATE_DEFAULT,
                             lv_color_hex(0x2D2E31), 0, 0);
    lv_obj_set_style_radius(panelMatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    CreatePagePanel(panelMatch, 0, 0);
    panelHeader = CreatePanel(panelMatch, marginX, 10, 190, 40, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                              0, 0);
    lv_obj_add_event_cb(panelHeader, (void *)ui_event_panelHeader, LV_EVENT_CLICKED, NULL);
    lv_obj_set_width(panelHeader, lv_obj_get_width(panelMatch) - lv_obj_get_width(panelPages) - 5);
    labelHeader = CreateLabel(panelHeader, textFilamentSelection[GetLanguage()], 0, 4, LV_SIZE_CONTENT, 32,
                              lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHeader, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(labelHeader, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelHeader, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelHeader, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonHeaderHelp = CreateRoundButton(panelHeader, helpX, 4, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                         255, 12, "?", (void *)ui_event_panelHeader);
    lv_obj_align_to(buttonHeaderHelp, labelHeader, LV_ALIGN_OUT_RIGHT_MID, 3, -3);
    CreateLists(panelMatch, marginX, marginY + 40);
}

static void DrawMatchPanel(unsigned char cfs)
{
    if (panelMatch == NULL) {
        return;
    }
    if (CountCfsBoxes() != 0 && cfs) {
        if (labelHeader != NULL) {
            if (panelHeader != NULL && !lv_obj_has_flag(panelHeader, LV_OBJ_FLAG_CLICKABLE)) {
                lv_obj_add_flag(panelHeader, LV_OBJ_FLAG_CLICKABLE);
            }
            lv_label_set_text(labelHeader, textFilamentSelection[GetLanguage()]);
        }
        if (buttonHeaderHelp != NULL) {
            if (buttonHeaderHelp != NULL && lv_obj_has_flag(buttonHeaderHelp, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_clear_flag(buttonHeaderHelp, LV_OBJ_FLAG_HIDDEN);
            }
            if (panelHeader != NULL) {
                lv_obj_align_to(buttonHeaderHelp, labelHeader, LV_ALIGN_OUT_RIGHT_MID, 3, -3);
            }
        }
    } else {
        if (panelHeader != NULL && lv_obj_has_flag(panelHeader, LV_OBJ_FLAG_CLICKABLE)) {
            lv_obj_clear_flag(panelHeader, LV_OBJ_FLAG_CLICKABLE);
        }
        if (labelHeader != NULL) {
            lv_label_set_text(labelHeader, textFilament_1[GetLanguage()]);
        }
        if (buttonHeaderHelp != NULL && !lv_obj_has_flag(buttonHeaderHelp, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_add_flag(buttonHeaderHelp, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (CountGcodeColors() > 4 && cfs && CountCfsBoxes() != 0) {
        page = 0;
        ShowPagePanel();
    } else {
        HideMatchHint();
    }
    DrawLists(cfs, 0);
}

void ClearMatchPanel(void)
{
    if (listColors != NULL) {
        lv_obj_clean(listColors);
    }
    if (listMatch != NULL) {
        lv_obj_clean(listMatch);
    }
}

void HideMatchHint(void)
{
    if (panelPages != NULL && !lv_obj_has_flag(panelPages, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(panelPages, LV_OBJ_FLAG_HIDDEN);
    }
}

void ShowMatchPanel(lv_obj_t *parent, bool cfs)
{
    matchParent = parent;
    if (panelMatch == NULL) {
        CreateMatchPanel(parent);
    }
    DrawMatchPanel(cfs);
}

static lv_obj_t *AddWeightItem(lv_obj_t *parent, int x, int y, int width, int height, GcodeColor *color, int border)
{
    int offset = 0;
    LV_UNUSED(offset);
    if (color == NULL) {
        RETURN_NOTHING;
    }
    lv_obj_t *item = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT,
                                 lv_color_hex(color->color), 255, border);
    lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(item, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    offset = strlen(color->type) > 5 ? -3 : 4;
    bool isLong = false;
    if (strlen(color->type) > 6) {
        isLong = true;
    }
    lv_obj_t *typeLabel = CreateLabel(item, color->type, 0, 0, width - 4, 20, isLong ? lv_font14.font : lv_font18.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(typeLabel, lv_color_hex(color->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(typeLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(typeLabel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_y(typeLabel, 5);
    lv_obj_set_align(typeLabel, LV_ALIGN_TOP_MID);
    lv_obj_set_style_text_line_space(typeLabel, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(typeLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(typeLabel, lv_color_hex(ContrastRgb(color->color)), LV_PART_MAIN | LV_STATE_DEFAULT);
    char text[20] = {0};
    int grams = color->weight;
    if (color->weight >= 0.5) {
        if (color->weight - grams > 0.5) {
            grams++;
        }
    } else if (color->weight > 1e-05f && color->weight < 0.5) {
        grams = 1;
    }
    snprintf(text, sizeof(text), "%dg", grams);
    isLong = false;
    if (strlen(color->type) > 6) {
        isLong = true;
    }
    lv_obj_t *weightLabel = CreateLabel(item, text, 0, 0, width - 4, 20, isLong ? lv_font14.font : lv_font18.font,
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(weightLabel, lv_color_hex(color->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(weightLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(weightLabel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_y(weightLabel, -5);
    lv_obj_set_align(weightLabel, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_style_text_line_space(weightLabel, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(weightLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(weightLabel, lv_color_hex(ContrastRgb(color->color)), LV_PART_MAIN | LV_STATE_DEFAULT);
    return item;
}

signed char DrawGcodeColors(lv_obj_t *parent)
{
    if (parent == NULL) {
        return -1;
    }
    lv_obj_clean(parent);
    int count = 0;
    for (signed char i = 0; i <= 15; i++) {
        if (gcodeColors[i].used != 0) {
            if (fabs(gcodeColors[i].weight) < 1e-05f) {
                continue;
            }
            AddWeightItem(parent, 0, 0, 83, 55, &gcodeColors[i], 1);
            count++;
        }
    }
    return count;
}

int GetGcodeWeight(void)
{
    int grams = 0;
    float total = 0.0f;
    for (signed char i = 0; i <= 15; i++) {
        if (gcodeColors[i].used != 0) {
            if (fabs(gcodeColors[i].weight) < 1e-05f) {
                continue;
            }
            total += gcodeColors[i].weight;
        }
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_printer.c:2487", "total weight : %.3f", total);
    if (total > 1e-05f && total < 0.5f) {
        grams = 1;
    } else {
        grams = total;
        if (total - (float)grams >= 0.5f) {
            grams++;
        }
    }
    return grams;
}

signed char CountWeightedColors(void)
{
    int count = 0;
    for (signed char i = 0; i <= 15; i++) {
        if (gcodeColors[i].used != 0) {
            if (fabs(gcodeColors[i].weight) < 1e-05f) {
                continue;
            }
            count++;
        }
    }
    return count;
}
