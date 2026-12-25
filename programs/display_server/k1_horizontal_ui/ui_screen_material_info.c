/* Brand, type, name, colour and temperatures of a slot.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_material_info.c (0x197c28-0x19c310), 1:1 reference. GPLv3. */
#include "ui_screen_material_info.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_custom_dropdown.h"
#include "ui_custom_numbers_keys.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Widgets.h"

#pragma GCC diagnostic ignored "-Wformat-truncation" /* stock leaves room for 8 characters of a float */

static lv_obj_t *editPanel;
static lv_obj_t *palettePanel;
static lv_obj_t *colorButton;
static lv_obj_t *colorUnknown;
static void *unused1 __attribute__((unused));
static Dropdown *brandDropdown;
static lv_obj_t *typeDropdown;
static void *unused2 __attribute__((unused));
static Dropdown *nameDropdown;
static lv_obj_t *minTempLabel;
static lv_obj_t *maxTempLabel;
static lv_obj_t *pressureLabel;
static lv_obj_t *infoPanel;
static lv_obj_t *infoBrand;
static lv_obj_t *infoType;
static lv_obj_t *infoName;
static lv_obj_t *infoColor;
static lv_obj_t *infoMinTemp;
static lv_obj_t *infoMaxTemp;
static lv_obj_t *infoPressure;
static CfsSlot editedSlot;
static CfsSlot shownSlot;
static int styledBrands;
static int styledTypes;
static int styledNames;
static lv_style_t listSelectedStyle;
static lv_style_t listStyle;
static lv_style_t listScrollbarStyle;

static void ShowSlotValues(CfsSlot *slot);
static short SplitLines(char *text, DropdownOption *lines, int maximum);
void ui_event_minTemp(lv_event_t *e);
void ui_event_maxTemp(lv_event_t *e);
void ui_event_pressure(lv_event_t *e);

static void ui_event_paletteColor(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        CfsSlot *slot = lv_event_get_user_data(e);
        lv_obj_t *parent = lv_obj_get_parent(target);
        if (parent == NULL || slot == NULL)
            return;
        unsigned int i;
        for (i = 0; i < lv_obj_get_child_cnt(parent); i++) {
            lv_obj_t *button = lv_obj_get_child(parent, i);
            if (button == target) {
                slot->color = GetPaletteColor(i);
                break;
            }
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_material_info.c:97", "------select color %0x, index %d", slot->color,
                 i);
        if (colorButton != NULL)
            lv_obj_set_style_bg_color(colorButton, lv_color_hex(slot->color), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (colorUnknown != NULL) {
            if (slot->color != NO_COLOR) {
                lv_obj_add_flag(colorUnknown, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_clear_flag(colorUnknown, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (palettePanel != NULL)
            DeleteObj(&palettePanel);
    }
}

static void ui_event_closePalette(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED && palettePanel != NULL)
        DeleteObj(&palettePanel);
}

static lv_obj_t *ShowPalette(lv_obj_t *parent, int x, int y, CfsSlot *slot)
{
    LV_UNUSED(parent);
    LV_UNUSED(x);
    LV_UNUSED(y);
    unsigned char i = 0;
    unsigned char count;
    count = GetPaletteSize();
    lv_obj_t *button = NULL;
    if (slot == NULL)
        return NULL;
    lv_obj_t *back = lv_obj_create(lv_layer_top());
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(back, 0, 0);
    lv_obj_set_size(back, 800, 480);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, ui_event_closePalette, LV_EVENT_CLICKED, NULL);
    lv_obj_t *shade = lv_obj_create(back);
    lv_obj_set_pos(shade, 148, 0);
    lv_obj_set_size(shade, 652, 480);
    lv_obj_set_style_pad_all(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(shade, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(shade, 224, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = CreatePanel(shade, 23, 15, 608, 450, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255,
                                  0);
    lv_obj_t *label = CreateLabel(panel, textColor[GetLanguage()], 92, 15, 423, 60, lv_font25.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *colors = lv_obj_create(panel);
    lv_obj_set_pos(colors, 0, 60);
    lv_obj_set_size(colors, 608, 355);
    lv_obj_clear_flag(colors, LV_OBJ_FLAG_SCROLLABLE);
    SetObjBackground(colors, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255, 0);
    lv_obj_set_flex_flow(colors, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(colors, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(colors, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(colors, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (i = 0; i < count; i++) {
        button = lv_btn_create(colors);
        lv_obj_set_size(button, 64, 64);
        lv_obj_set_style_bg_color(button, lv_color_hex(GetPaletteColor(i)), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(button, ui_event_paletteColor, LV_EVENT_CLICKED, slot);
        if (FindPaletteColor(slot->color) == i) {
            lv_obj_set_style_border_width(button, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(button, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_outline_width(button, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_outline_color(button, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_material_info.c:204", "-------------finish create color table %p", back);
    return back;
}

static void ui_event_slotColor(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    CfsSlot *slot = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_t *panel = ShowPalette(editPanel, 0, 0, slot);
        if (panel != NULL)
            palettePanel = panel;
    }
}

static int StyleDropdownList(lv_obj_t *obj)
{
    if (obj == NULL)
        return -1;
    lv_obj_t *list = lv_dropdown_get_list(obj);
    if (list == NULL)
        return -1;
    if (listSelectedStyle.prop_cnt > 1) {
        lv_style_reset(&listSelectedStyle);
    } else {
        lv_style_init(&listSelectedStyle);
    }
    lv_style_set_radius(&listSelectedStyle, 0);
    lv_style_set_bg_color(&listSelectedStyle, lv_color_hex(0x17CC5F));
    lv_style_set_bg_grad_color(&listSelectedStyle, lv_color_hex(0x17CC5F));
    lv_style_set_bg_grad_dir(&listSelectedStyle, LV_GRAD_DIR_NONE);
    lv_style_set_bg_opa(&listSelectedStyle, 255);
    lv_style_set_border_color(&listSelectedStyle, lv_color_make(225, 230, 238));
    lv_style_set_border_width(&listSelectedStyle, 0);
    lv_style_set_text_color(&listSelectedStyle, lv_color_make(255, 255, 255));
    lv_style_set_text_font(&listSelectedStyle, lv_font25.font);
    lv_obj_add_style(list, &listSelectedStyle, LV_PART_SELECTED | LV_STATE_PRESSED);
    lv_obj_add_style(list, &listSelectedStyle, LV_PART_SELECTED | LV_STATE_CHECKED);
    if (listStyle.prop_cnt > 1) {
        lv_style_reset(&listStyle);
    } else {
        lv_style_init(&listStyle);
    }
    lv_style_set_radius(&listStyle, 0);
    lv_style_set_bg_color(&listStyle, lv_color_make(60, 62, 66));
    lv_style_set_bg_grad_color(&listStyle, lv_color_make(60, 62, 66));
    lv_style_set_bg_grad_dir(&listStyle, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&listStyle, 255);
    lv_style_set_border_color(&listStyle, lv_color_make(225, 230, 238));
    lv_style_set_border_width(&listStyle, 0);
    lv_style_set_text_color(&listStyle, lv_color_make(255, 255, 255));
    lv_style_set_text_font(&listStyle, lv_font25.font);
    lv_style_set_max_height(&listStyle, 210);
    lv_obj_add_style(list, &listStyle, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (listScrollbarStyle.prop_cnt > 1) {
        lv_style_reset(&listScrollbarStyle);
    } else {
        lv_style_init(&listScrollbarStyle);
    }
    lv_style_set_radius(&listScrollbarStyle, 3);
    lv_style_set_bg_grad_color(&listScrollbarStyle, lv_color_make(255, 255, 255));
    lv_style_set_bg_grad_dir(&listScrollbarStyle, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&listScrollbarStyle, 0);
    lv_obj_add_style(list, &listScrollbarStyle, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    return 0;
}

static void FillTypes(const char *brand)
{
    char types[512] = {0};
    if (GetMaterTypeOptionsFromFile(brand, types, 511) == 0) {
        lv_dropdown_set_text(typeDropdown, NULL);
        lv_dropdown_set_options(typeDropdown, types);
        lv_dropdown_set_selected(typeDropdown, 0);
    }
}

static void FillNames(const char *brand, const char *type)
{
    char names[2048] = {0};
    if (GetMaterNameOptionsFromFile(brand, type, names, 2047) == 0) {
        DropdownOption lines[30] = {0};
        int count = SplitLines(names, lines, 30);
        if (nameDropdown != NULL) {
            DropdownSetOptions(nameDropdown, lines, count);
            DropdownSelect(nameDropdown, 0);
        }
    }
}

static void ui_event_brandChanged(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        CfsSlot known = {0};
        char brand[104] = {0};
        char type[32] = {0};
        char name[104] = {0};
        const char *brandText = DropdownGetText(brandDropdown);
        if (strlen(brandText) == 0)
            return;
        strncpy(brand, brandText, sizeof(brand) - 1);
        logcImpl(1, "k1_horizontal_ui/ui_screen_material_info.c:364",
                 "-----brand dropdown changed get selected str : %s", brand);
        int length = strlen(brand);
        if (length > 8) {
            int seconds = length / 10;
            if (length % 10 != 0)
                seconds++;
            ShowMsgbox(brand, NULL, seconds * 1000, lv_scr_act());
        }
        FillTypes(brand);
        lv_dropdown_get_selected_str(typeDropdown, type, sizeof(type) - 1);
        FillNames(brand, type);
        if (nameDropdown == NULL)
            return;
        const char *nameText = DropdownGetText(nameDropdown);
        if (strlen(nameText) == 0)
            return;
        strncpy(name, nameText, sizeof(name) - 1);
        logcImpl(1, "k1_horizontal_ui/ui_screen_material_info.c:393",
                 "-----brand dropdown changed get name selected str : %s", name);
        ReadMaterialDatabase(name, &known);
        snprintf(name, sizeof(name), "%g", known.pressure);
        lv_label_set_text(pressureLabel, name);
        snprintf(name, sizeof(name), "%d°C", known.maxTemp);
        lv_label_set_text(maxTempLabel, name);
        snprintf(name, sizeof(name), "%d°C", known.minTemp);
        lv_label_set_text(minTempLabel, name);
    }
    if (code == LV_EVENT_READY && styledBrands <= 0) {
        signed char result;
        result = StyleDropdownList(target);
        if (result >= 0)
            styledBrands++;
    }
}

static void ui_event_typeChanged(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        CfsSlot known = {0};
        char brand[104] = {0};
        char type[32] = {0};
        char name[104] = {0};
        const char *brandText = DropdownGetText(brandDropdown);
        if (strlen(brandText) == 0)
            return;
        strncpy(brand, brandText, sizeof(brand) - 1);
        lv_dropdown_set_text(typeDropdown, NULL);
        lv_dropdown_get_selected_str(typeDropdown, type, sizeof(type) - 1);
        FillNames(brand, type);
        if (nameDropdown == NULL)
            return;
        const char *nameText = DropdownGetText(nameDropdown);
        if (strlen(nameText) == 0)
            return;
        strncpy(name, nameText, sizeof(name) - 1);
        logcImpl(1, "k1_horizontal_ui/ui_screen_material_info.c:460",
                 "-----type dropdown changed get name selected str : %s", name);
        ReadMaterialDatabase(name, &known);
        snprintf(name, sizeof(name), "%g", known.pressure);
        lv_label_set_text(pressureLabel, name);
        snprintf(name, sizeof(name), "%d°C", known.maxTemp);
        lv_label_set_text(maxTempLabel, name);
        snprintf(name, sizeof(name), "%d°C", known.minTemp);
        lv_label_set_text(minTempLabel, name);
    }
    if (code == LV_EVENT_READY && styledTypes <= 0) {
        signed char result;
        result = StyleDropdownList(target);
        if (result >= 0)
            styledTypes++;
    }
}

static void ui_event_nameChanged(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        char name[104] = {0};
        CfsSlot known = {0};
        Dropdown *dropdown = lv_event_get_user_data(e);
        if (dropdown == NULL)
            return;
        const char *nameText = DropdownGetText(dropdown);
        if (strlen(nameText) == 0)
            return;
        strncpy(name, nameText, sizeof(name) - 1);
        logcImpl(1, "k1_horizontal_ui/ui_screen_material_info.c:519",
                 "-----name dropdown changed get selected str : %s", name);
        ReadMaterialDatabase(name, &known);
        int length = strlen(name);
        if (length > 20) {
            int seconds = length / 10;
            if (length % 10 != 0)
                seconds++;
            ShowMsgbox(name, NULL, (seconds - 1) * 1000, lv_scr_act());
        }
        snprintf(name, sizeof(name), "%g", known.pressure);
        lv_label_set_text(pressureLabel, name);
        snprintf(name, sizeof(name), "%d°C", known.maxTemp);
        lv_label_set_text(maxTempLabel, name);
        snprintf(name, sizeof(name), "%d°C", known.minTemp);
        lv_label_set_text(minTempLabel, name);
    }
    if (code == LV_EVENT_READY && styledNames <= 0) {
        signed char result;
        result = StyleDropdownList(target);
        if (result >= 0)
            styledNames++;
    }
}

static lv_obj_t *CreateDropdown(lv_obj_t *parent, int x, int y, int width, int listWidth, const char *text,
                                char *options, void (*handler)(lv_event_t *), uint16_t index, CfsSlot *data)
{
    int height = 52;
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                  224, 0);
    lv_obj_t *label = CreateLabel(panel, text, 0, 10, 250, 40, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_LEFT_MID, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *dropdown = lv_dropdown_create(panel);
    lv_dropdown_set_options(dropdown, options);
    SetObjRect(dropdown, width - listWidth, 0, listWidth, height);
    lv_obj_add_flag(dropdown, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(dropdown, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    SetObjBackground(dropdown, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x252729), 255, 2);
    lv_obj_set_style_align(dropdown, LV_ALIGN_TOP_LEFT, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdown, lv_color_hex(0x5E6166), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdown, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdown, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdown, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdown, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(dropdown, &ui_img_shared_21x18);
    lv_dropdown_set_selected(dropdown, index);
    lv_obj_clear_flag(dropdown, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(dropdown, handler, LV_EVENT_ALL, data);
    return dropdown;
}

static void CreateColorRow(lv_obj_t *parent, int x, int y, const char *text, CfsSlot *slot)
{
    int width = 662;
    int height = 52;
    if (slot == NULL)
        return;
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                  224, 0);
    lv_obj_t *label = CreateLabel(panel, text, 0, 10, 250, 40, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_BOTTOM_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *area = CreatePanel(panel, 362, 0, 300, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                 224, 0);
    lv_obj_add_flag(area, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(area, ui_event_slotColor, LV_EVENT_CLICKED, slot);
    lv_obj_t *button = lv_btn_create(area);
    lv_obj_set_pos(button, 200, 10);
    lv_obj_set_size(button, 60, 36);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_color(button, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(button, lv_color_hex(slot->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *unknown = CreateLabel(button, "?", 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font25.font,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(unknown, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    colorButton = button;
    colorUnknown = unknown;
    if (slot->color != NO_COLOR)
        lv_obj_add_flag(colorUnknown, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_radius(button, 37, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *arrow = CreateImage(area, &ui_img_shared_26x26, 270, 20, 26, 26, 1);
    LV_UNUSED(arrow);
}

static void SetMaxTemp(void *digits)
{
    char *number = digits;
    char text[8] = {0};
    if (number != NULL) {
        snprintf(text, sizeof(text), "%s°C", number);
        lv_label_set_text(maxTempLabel, text);
    }
}

static void SetMinTemp(void *digits)
{
    char *number = digits;
    char text[8] = {0};
    if (number != NULL) {
        snprintf(text, sizeof(text), "%s°C", number);
        lv_label_set_text(minTempLabel, text);
    }
}

void ui_event_minTemp(lv_event_t *e)
{
    char text[100] = {0};
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        snprintf(text, sizeof(text), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 0x17CC5F, 180, 350);
        ShowNumberKeys(text, 350, 180, SetMinTemp, PrintHomeTouchTone, 320, 0, 0);
    }
}

void ui_event_maxTemp(lv_event_t *e)
{
    char text[100] = {0};
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        snprintf(text, sizeof(text), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 0x17CC5F, 180, 350);
        ShowNumberKeys(text, 350, 180, SetMaxTemp, PrintHomeTouchTone, 320, 0, 0);
    }
}

static void SetPressure(void *digits)
{
    char *text = digits;
    if (text != NULL)
        lv_label_set_text(pressureLabel, text);
}

void ui_event_pressure(lv_event_t *e)
{
    char text[100] = {0};
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        snprintf(text, sizeof(text), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 0x17CC5F, 0, 2);
        ShowNumberKeys(text, 2, 0, SetPressure, PrintHomeTouchTone, 320, 0, 0);
    }
}

static lv_obj_t *CreateValueBox(lv_obj_t *parent, int x, int y, int width, int height, char *text,
                                void (*handler)(lv_event_t *))
{
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3A3D42),
                                  224, 2);
    lv_obj_set_style_radius(panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x5E6166), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *label = CreateLabel(panel, text, 1, 8, width - 2, 40, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(label, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(label, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(label, 128, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_BOTTOM_MID, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    if (handler != NULL)
        lv_obj_add_event_cb(panel, handler, LV_EVENT_CLICKED, NULL);
    return label;
}

static void CreateTempRow(lv_obj_t *parent, int x, int y, const char *text, CfsSlot *slot)
{
    char number[8] = {0};
    int width = 662;
    int height = 50;
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                  224, 0);
    if (slot == NULL)
        return;
    lv_obj_t *label = CreateLabel(panel, text, 0, 10, 400, 40, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_BOTTOM_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(number, sizeof(number), "%d°C", slot->minTemp);
    minTempLabel = CreateValueBox(panel, width - 260, 10, 100, 40, number, NULL);
    CreateBox(panel, width - 155, 30, 47, 2, lv_color_hex(0x4A4E57), 255, 2);
    snprintf(number, sizeof(number), "%d°C", slot->maxTemp);
    maxTempLabel = CreateValueBox(panel, width - 100, 10, 100, 40, number, NULL);
}

static void CreatePressureRow(lv_obj_t *parent, int x, int y, const char *text, CfsSlot *slot)
{
    char number[8] = {0};
    lv_obj_t *panel = CreatePanel(parent, x, y, 662, 50, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 224,
                                  0);
    snprintf(number, sizeof(number), "%g", slot->pressure);
    lv_obj_t *label = CreateLabel(panel, text, 0, 0, 500, 30, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_BOTTOM_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    pressureLabel = CreateValueBox(panel, 562, 10, 100, 40, number, NULL);
}

void CloseMaterialEdit(void)
{
    if (editPanel != NULL) {
        if (brandDropdown != NULL) {
            DropdownDelete(brandDropdown, 0);
            brandDropdown = NULL;
        }
        if (nameDropdown != NULL) {
            DropdownDelete(nameDropdown, 0);
            nameDropdown = NULL;
        }
        lv_obj_del(editPanel);
        editPanel = NULL;
        memset(&shownSlot, 0, sizeof(shownSlot));
        memset(&editedSlot, 0, sizeof(editedSlot));
    }
}

static void ui_event_clicked_exit_edit_menu(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CfsSlot slot = {0};
        CfsSlot known = {0};
        memcpy(&slot, &shownSlot, sizeof(slot));
        slot.minTemp = TextToUshort(lv_label_get_text(minTempLabel));
        slot.maxTemp = TextToUshort(lv_label_get_text(maxTempLabel));
        slot.pressure = TextToFloat(lv_label_get_text(pressureLabel));
        const char *brandText = DropdownGetText(brandDropdown);
        if (strlen(brandText) != 0)
            brandText = NULL;
        const char *typeText = lv_dropdown_get_text(typeDropdown);
        const char *nameText = DropdownGetText(nameDropdown);
        if (strlen(nameText) != 0)
            nameText = NULL;
        if (brandText == NULL && typeText == NULL && nameText == NULL) {
            brandText = DropdownGetText(brandDropdown);
            strncpy(slot.brand, brandText, sizeof(slot.brand) - 1);
            lv_dropdown_get_selected_str(typeDropdown, slot.type, sizeof(slot.type));
            nameText = DropdownGetText(nameDropdown);
            strncpy(slot.name, nameText, sizeof(slot.name) - 1);
            logcImpl(1, "k1_horizontal_ui/ui_screen_material_info.c:916",
                     "--------get select str -> brand string : %s, type string : %s, name : %s", slot.brand, slot.type,
                     slot.name);
        } else {
            if (brandText != NULL && strlen(editedSlot.brand) == 0) {
                ShowMsgbox(textPleaseIdentifyTheBrand[GetLanguage()], NULL, 1000, lv_scr_act());
                return;
            }
            if (typeText != NULL && strlen(editedSlot.type) == 0) {
                ShowMsgbox(textPleaseIdentifyTheType[GetLanguage()], NULL, 1000, lv_scr_act());
                return;
            }
            if (nameText != NULL && strlen(editedSlot.name) == 0) {
                ShowMsgbox(textPleaseIdentifyTheName[GetLanguage()], NULL, 1000, lv_scr_act());
                return;
            }
            slot.brand[0] = '\0';
            slot.type[0] = '\0';
            slot.name[0] = '\0';
        }
        if (slot.color == NO_COLOR && strlen(editedSlot.brand) == 0) {
            ShowMsgbox(textPleaseIdentifyTheColor[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (slot.minTemp == 0 || slot.maxTemp == 0 || slot.minTemp >= slot.maxTemp) {
            ShowMsgbox(textIncorrectFilamentTemperature[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (editedSlot.isRack == 0 && strcmp(slot.type, "TPU") == 0) {
            ShowMsgbox(textThisTypeOfFilamentCannotBe[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (memcmp(&editedSlot, &slot, sizeof(slot)) == 0) {
            puts("ui_event_clicked_exit_edit_menu");
            ShowMsgbox(textNoChangesInFilamentInformationNo[GetLanguage()], NULL, 1000, lv_scr_act());
            CloseMaterialEdit();
            return;
        }
        ReadMaterialDatabase(slot.name, &known);
        strncpy(slot.filamentId, known.filamentId, sizeof(slot.filamentId) - 1);
        if (strlen(slot.brand) == 0)
            slot.state = 1;
        else
            slot.state = 2;
        SendCfsSlot(&slot);
        CloseMaterialEdit();
        if (slot.isRack == 0)
            ColorBoxMarkSlot(ColorBoxGetBox(), ColorBoxGetSlot());
        else
            ColorBoxMarkRack();
    }
}

static void ui_event_editBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaterialEdit();
        if (editedSlot.isRack == 0) {
            ColorBoxMarkSlot(ColorBoxGetBox(), ColorBoxGetSlot());
        } else {
            ColorBoxMarkRack();
        }
    }
}

static void ui_event_editReset(lv_event_t *e)
{
    char text[16] __attribute__((unused)) = {0};
    lv_event_code_t code = lv_event_get_code(e);
    CfsSlot *slot = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        InitCfsSlot(slot);
        ShowSlotValues(slot);
    }
}

static void ShowSlotValues(CfsSlot *slot)
{
    char text[8] = {0};
    if (slot == NULL)
        return;
    snprintf(text, sizeof(text), "%g", slot->pressure);
    lv_label_set_text(pressureLabel, text);
    snprintf(text, sizeof(text), "%d°C", slot->maxTemp);
    lv_label_set_text(maxTempLabel, text);
    snprintf(text, sizeof(text), "%d°C", slot->minTemp);
    lv_label_set_text(minTempLabel, text);
    if (strlen(slot->brand) == 0) {
        DropdownSetText(brandDropdown, "--");
        lv_dropdown_set_text(typeDropdown, "--");
        DropdownSetText(nameDropdown, "--");
        DropdownSelect(brandDropdown, 65535);
        lv_dropdown_set_selected(typeDropdown, 65535);
        DropdownSelect(nameDropdown, 65535);
    }
    lv_obj_set_style_bg_color(colorButton, lv_color_hex(slot->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (colorUnknown != NULL) {
        if (slot->color != NO_COLOR)
            lv_obj_add_flag(colorUnknown, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_clear_flag(colorUnknown, LV_OBJ_FLAG_HIDDEN);
    }
}

void ShowMaterialEdit(lv_obj_t *parent, CfsSlot *slot)
{
    if (slot == NULL)
        return;
    memcpy(&shownSlot, slot, sizeof(shownSlot));
    memcpy(&editedSlot, slot, sizeof(editedSlot));
    editPanel = CreatePanel(parent, 0, 0, 720, 430, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x232426), 255, 0);
    lv_obj_set_style_radius(editPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(editPanel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *panel = CreatePanel(editPanel, 12, 10, 695, 406, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                  255, 0);
    char brands[512] = {0};
    char types[512] = {0};
    char names[2048] = {0};
    GetBrandOptionsFromFile(brands, 511);
    GetMaterTypeOptionsFromFile(slot->brand, types, 511);
    GetMaterNameOptionsFromFile(slot->brand, slot->type, names, 2047);
    if (strlen(brands) == 0)
        snprintf(brands, 511, "Creality\nGeneric");
    if (strlen(types) == 0)
        snprintf(types, 511, "PLA\nPLA-CF\nABS\nASA\nPETG\nTPU");
    if (strlen(names) == 0)
        snprintf(names, 2047, "Hyper-PLA\nCR-PLA\nCR-PLA Carbon");
    lv_obj_t *brandLabel = CreateLabel(panel, textBrand[GetLanguage()], 20, 30, 150, 40, lv_font25.font,
                                       LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(brandLabel, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(brandLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    brandDropdown = DropdownCreate(panel, 160, lv_font25.font, lv_color_hex(0x252729));
    DropdownSetPos(brandDropdown, 150, 20, 1);
    DropdownSetBorder(brandDropdown, lv_color_hex(0x5E6166), 2);
    DropdownSetListHeight(brandDropdown, 150);
    DropdownSetListWidth(brandDropdown, 160, 0);
    DropdownSetListColor(brandDropdown, lv_color_make(60, 62, 66));
    DropdownSetChanged(brandDropdown, ui_event_brandChanged);
    DropdownOption brandLines[30] = {0};
    int brandCount = SplitLines(brands, brandLines, 30);
    DropdownSetOptions(brandDropdown, brandLines, brandCount);
    typeDropdown = CreateDropdown(panel, 430, 20, 250, 163, textType[GetLanguage()], types, ui_event_typeChanged, 0,
                                  slot);
    lv_obj_t *nameLabel = CreateLabel(panel, textName_2[GetLanguage()], 20, 90, 250, 40, lv_font25.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(nameLabel, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(nameLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    nameDropdown = DropdownCreate(panel, 300, lv_font25.font, lv_color_hex(0x252729));
    DropdownSetPos(nameDropdown, -15, 80, 3);
    DropdownSetBorder(nameDropdown, lv_color_hex(0x5E6166), 2);
    DropdownSetListHeight(nameDropdown, 150);
    DropdownSetListWidth(nameDropdown, 300, 0);
    DropdownSetListColor(nameDropdown, lv_color_make(60, 62, 66));
    DropdownSetChanged(nameDropdown, ui_event_nameChanged);
    DropdownOption nameLines[30] = {0};
    int nameCount = SplitLines(names, nameLines, 30);
    DropdownSetOptions(nameDropdown, nameLines, nameCount);
    int brandIndex;
    brandIndex = DropdownSelectText(brandDropdown, slot->brand);
    int32_t typeIndex = lv_dropdown_get_option_index(typeDropdown, slot->type);
    int nameIndex;
    nameIndex = DropdownSelectText(nameDropdown, slot->name);
    logcImpl(1, "k1_horizontal_ui/ui_screen_material_info.c:1154", "--------mater brand %s, type %s, name %s",
             slot->brand, slot->type, slot->name);
    if (brandIndex < 0 || typeIndex < 0 || nameIndex < 0) {
        DropdownSetText(brandDropdown, "--");
        lv_dropdown_set_text(typeDropdown, "--");
        DropdownSetText(nameDropdown, "--");
        DropdownSelect(brandDropdown, 65535);
        lv_dropdown_set_selected(typeDropdown, 65535);
        DropdownSelect(nameDropdown, 65535);
    } else {
        DropdownSelect(brandDropdown, brandIndex);
        lv_dropdown_set_selected(typeDropdown, typeIndex);
        DropdownSelect(nameDropdown, nameIndex);
    }
    CreateColorRow(panel, 20, 140, textColor[GetLanguage()], &shownSlot);
    CreateTempRow(panel, 20, 200, textNozzleTemp_2[GetLanguage()], &shownSlot);
    CreatePressureRow(panel, 20, 260, textPressureAdvance[GetLanguage()], &shownSlot);
    lv_obj_t *okButton = CreateTextButton(panel, 565, 336, 116, 54, LV_PART_MAIN | LV_STATE_DEFAULT,
                                          lv_color_hex(0x17CC5F), 255, 0, textOK_2[GetLanguage()],
                                          ui_event_clicked_exit_edit_menu, NULL);
    short okWidth;
    okWidth = lv_obj_get_width(okButton);
    unsigned short x = 565;
    if (okWidth > 116) {
        lv_obj_set_x(okButton, x + 116 - okWidth);
        x = x - okWidth - 24;
    } else {
        x -= 140;
    }
    lv_obj_t *resetButton = CreateTextButton(panel, x, 336, 116, 54, LV_PART_MAIN | LV_STATE_DEFAULT,
                                             lv_color_hex(0x28292D), 255, 1, textReset_2[GetLanguage()],
                                             ui_event_editReset, &shownSlot);
    short resetWidth;
    resetWidth = lv_obj_get_width(resetButton);
    if (resetWidth > 116) {
        lv_obj_set_x(resetButton, x + 116 - resetWidth);
        x = x - resetWidth - 24;
    } else {
        x -= 140;
    }
    lv_obj_t *backButton = CreateTextButton(panel, x, 336, 116, 54, LV_PART_MAIN | LV_STATE_DEFAULT,
                                            lv_color_hex(0x28292D), 255, 1, textBack[GetLanguage()], ui_event_editBack,
                                            NULL);
    short backWidth;
    backWidth = lv_obj_get_width(backButton);
    if (backWidth > 116)
        lv_obj_set_x(backButton, x + 116 - backWidth);
    styledBrands = 0;
    styledTypes = 0;
    styledNames = 0;
}

static lv_obj_t *CreateTextRow(lv_obj_t *parent, int x, int y, int width, int labelWidth, const char *text,
                               const char *content)
{
    int height = 50;
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                  224, 0);
    int labelHeight = 30;
    lv_obj_t *label = CreateLabel(panel, text, 0, 5, labelWidth, labelHeight, lv_font25.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_DEFAULT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    int valueWidth = width - labelWidth - 40;
    lv_obj_t *valueLabel = CreateLabel(panel, content, width - valueWidth, 5, valueWidth, labelHeight, lv_font25.font,
                                       LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(valueLabel, LV_ALIGN_DEFAULT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(valueLabel, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(valueLabel, LV_LABEL_LONG_SCROLL);
    return valueLabel;
}

static lv_obj_t *CreateInfoColorRow(lv_obj_t *parent, int x, int y, const char *text, lv_color_t color)
{
    int width = 662;
    int height = 50;
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                  224, 0);
    lv_obj_t *label = CreateLabel(panel, text, 0, 0, 250, height, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_BOTTOM_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *button = lv_btn_create(panel);
    lv_obj_set_pos(button, width - 60, 3);
    lv_obj_set_size(button, 60, 36);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(button, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_outline_color(button, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(button, 37, LV_PART_MAIN | LV_STATE_DEFAULT);
    return button;
}

static void CreateInfoTempRow(lv_obj_t *parent, int x, int y, const char *text, unsigned short minTemp,
                              unsigned short maxTemp)
{
    int width = 662;
    int height = 50;
    char number[8] = {0};
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                  224, 0);
    lv_obj_t *label = CreateLabel(panel, text, 0, 0, 400, height, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(label, LV_ALIGN_BOTTOM_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(number, sizeof(number), "%d°C", minTemp);
    infoMinTemp = CreateLabel(panel, number, width - 185, 0, 70, 40, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(infoMinTemp, LV_ALIGN_DEFAULT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(infoMinTemp, LV_SIZE_CONTENT);
    CreateBox(panel, width - 116, 14, 41, 2, lv_color_hex(0x4A4E57), 255, 2);
    snprintf(number, sizeof(number), "%d°C", maxTemp);
    infoMaxTemp = CreateLabel(panel, number, width - 70, 0, 70, 40, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(infoMaxTemp, LV_ALIGN_DEFAULT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(infoMaxTemp, LV_SIZE_CONTENT);
}

void CloseMaterialInfo(void)
{
    if (infoPanel != NULL) {
        lv_obj_del(infoPanel);
        infoPanel = NULL;
    }
}

static void ui_event_infoBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    CfsSlot *slot = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaterialInfo();
        if (slot != NULL) {
            if (slot->isRack == 0) {
                ColorBoxMarkSlot(ColorBoxGetBox(), ColorBoxGetSlot());
            } else {
                ColorBoxMarkRack();
            }
        }
    }
}

void ShowMaterialInfo(lv_obj_t *parent, CfsSlot *slot, const char *hint)
{
    int rowHeight = 50;
    char text[24] = {0};
    if (slot == NULL)
        return;
    infoPanel = CreatePanel(parent, 0, 0, 720, 430, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x232426), 255, 0);
    lv_obj_set_style_radius(infoPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(infoPanel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *panel = CreatePanel(infoPanel, 12, 10, 695, 406, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                                  255, 0);
    const char *brand = slot->brand;
    const char *type = slot->type;
    const char *name = slot->name;
    char none[] = "--";
    if (strlen(brand) == 0)
        brand = none;
    if (strlen(type) == 0)
        type = none;
    if (strlen(name) == 0)
        name = none;
    infoBrand = CreateTextRow(panel, 20, 20, 662, 150, textBrand[GetLanguage()], brand);
    infoType = CreateTextRow(panel, 20, rowHeight * 1 + 20, 662, 150, textType[GetLanguage()], type);
    infoName = CreateTextRow(panel, 20, rowHeight * 2 + 20, 662, 150, textName_2[GetLanguage()], name);
    infoColor = CreateInfoColorRow(panel, 20, rowHeight * 3 + 20, textColor[GetLanguage()], lv_color_hex(slot->color));
    CreateInfoTempRow(panel, 20, rowHeight * 4 + 20, textNozzleTemp_2[GetLanguage()], slot->minTemp, slot->maxTemp);
    snprintf(text, sizeof(text), "%g", slot->pressure);
    infoPressure = CreateTextRow(panel, 20, rowHeight * 5 + 20, 662, 400, textPressureAdvance[GetLanguage()], text);
    const char *note = textRFIDFilamentInformationCannotBeModified[GetLanguage()];
    if (hint != NULL)
        note = hint;
    lv_obj_t *label = CreateLabel(panel, note, 20, rowHeight * 6 + 50, 400, 60, lv_font18.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    CreateTextButton(panel, 565, 336, 116, 54, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F), 255, 0,
                     textBack[GetLanguage()], ui_event_infoBack, slot);
}

static short SplitLines(char *text, DropdownOption *lines, int maximum)
{
    if (text == NULL || lines == NULL || maximum <= 0)
        return 0;
    int count = 0;
    char *line = strtok(text, "\n");
    while (line != NULL) {
        if (count == maximum)
            break;
        strncpy(lines[count++], line, sizeof(lines[0]) - 1);
        line = strtok(NULL, "\n");
    }
    return count;
}
