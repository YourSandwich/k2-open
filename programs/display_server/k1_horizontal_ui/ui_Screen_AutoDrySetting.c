/* Dry by itself: per CFS with a dryer a switch and its left, right or both chambers. It heats: the CFS dries on its own from then on.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_AutoDrySetting.c (0x5a0f8-0x5d65c), 1:1 reference. GPLv3. */
#include "ui_Screen_AutoDrySetting.h"

#include <stdlib.h>

#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"

/* The four press handlers promise a result in stock and end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

/* One CFS in the list: its name, the switch, and which chambers dry by themselves. */
typedef struct AutoDryRow {
    unsigned int box; /* 1 to 4 */
    lv_obj_t *frame;
    lv_obj_t *labelBox;
    lv_obj_t *switchDry;
    lv_obj_t *chambers;
    lv_obj_t *labelChamber;
    lv_obj_t *buttonBoth;
    lv_obj_t *labelBoth;
    lv_obj_t *buttonLeft;
    lv_obj_t *labelLeft;
    lv_obj_t *buttonRight;
    lv_obj_t *labelRight;
} AutoDryRow;

lv_obj_t *ui_Screen_AutoDrySetting;
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *imageAxisMove;
static lv_obj_t *imageFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *imageService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelTitle;
static lv_obj_t *rowList;
static AutoDryRow *rows[4];
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;

static void AutoDrySettingRowSwitch(AutoDryRow *row, bool on);
static void AutoDrySettingRowMark(AutoDryRow *row, int chambers);
static void ui_event_AutoDrySetting_buttonBack(lv_event_t *e);
static void ui_event_Screen_AutoDrySetting(lv_event_t *e);
static void AutoDrySettingAlignRows(void);
static bool AutoDrySettingIsShown(void);

static int AutoDrySettingSwitchEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AutoDryRow *row = lv_event_get_user_data(e);
        if (row != NULL && row->switchDry != NULL && row->box != 0 && row->box <= 4) {
            CfsBox *box = GetCfsBox(row->box - 1);
            if (box != NULL && box->present != 0 && box->isPro == 1) {
                if (lv_obj_has_state(row->switchDry, LV_STATE_CHECKED)) {
                    AutoDrySettingRowSwitch(row, true);
                    CmdSetAutoDry(box->number, 3);
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_AutoDrySetting.c:68", "-------dry open");
                } else {
                    AutoDrySettingRowSwitch(row, false);
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_AutoDrySetting.c:74", "-------dry close");
                    CmdSetAutoDry(box->number, 0);
                }
            }
        }
    }
}

static int AutoDrySettingBothEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AutoDryRow *row = lv_event_get_user_data(e);
        if (row != NULL && row->box != 0 && row->box <= 4) {
            CfsBox *box = GetCfsBox(row->box - 1);
            if (box != NULL && box->present != 0 && box->isPro == 1) {
                AutoDrySettingRowMark(row, 3);
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AutoDrySetting.c:98", "------send dry all");
                CmdSetAutoDry(box->number, 3);
            }
        }
    }
}

static int AutoDrySettingLeftEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AutoDryRow *row = lv_event_get_user_data(e);
        if (row != NULL && row->box != 0 && row->box <= 4) {
            CfsBox *box = GetCfsBox(row->box - 1);
            if (box != NULL && box->present != 0 && box->isPro == 1) {
                AutoDrySettingRowMark(row, 1);
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AutoDrySetting.c:121", "------send dry left");
                CmdSetAutoDry(box->number, 1);
            }
        }
    }
}

static int AutoDrySettingRightEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AutoDryRow *row = lv_event_get_user_data(e);
        if (row != NULL && row->box != 0 && row->box <= 4) {
            CfsBox *box = GetCfsBox(row->box - 1);
            if (box != NULL && box->present != 0 && box->isPro == 1) {
                AutoDrySettingRowMark(row, 2);
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AutoDrySetting.c:144", "------send dry right");
                CmdSetAutoDry(box->number, 2);
            }
        }
    }
}

static AutoDryRow *AutoDrySettingRowCreate(lv_obj_t *obj)
{
    if (obj == NULL)
        return NULL;
    AutoDryRow *row = malloc(sizeof(AutoDryRow));
    if (row == NULL)
        return NULL;
    row->frame = lv_obj_create(obj);
    lv_obj_set_width(row->frame, 660);
    lv_obj_set_height(row->frame, 125);
    lv_obj_clear_flag(row->frame, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(row->frame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->frame, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->frame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(row->frame, lv_color_hex(0x545558), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(row->frame, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row->frame, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(row->frame, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->frame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_min_height(row->frame, 40, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->labelBox = lv_label_create(row->frame);
    lv_obj_set_width(row->labelBox, LV_SIZE_CONTENT);
    lv_obj_set_height(row->labelBox, 28);
    lv_obj_set_x(row->labelBox, 7);
    lv_obj_set_y(row->labelBox, 12);
    lv_obj_set_align(row->labelBox, LV_ALIGN_TOP_LEFT);
    lv_label_set_text(row->labelBox, "CFS 2-1");
    lv_obj_set_style_text_color(row->labelBox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(row->labelBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(row->labelBox, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->switchDry = lv_switch_create(row->frame);
    lv_obj_set_size(row->switchDry, 74, 36);
    lv_obj_set_align(row->switchDry, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(row->switchDry, 578);
    lv_obj_set_y(row->switchDry, 12);
    lv_obj_set_style_bg_color(row->switchDry, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->switchDry, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->switchDry, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(row->switchDry, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(row->switchDry, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->switchDry, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->switchDry, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->switchDry, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(row->switchDry, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_add_event_cb(row->switchDry, (void *)AutoDrySettingSwitchEvent, LV_EVENT_ALL, row);
    row->chambers = lv_obj_create(row->frame);
    lv_obj_set_width(row->chambers, 660);
    lv_obj_set_height(row->chambers, 60);
    lv_obj_set_x(row->chambers, 0);
    lv_obj_set_y(row->chambers, -12);
    lv_obj_set_align(row->chambers, LV_ALIGN_BOTTOM_LEFT);
    lv_obj_set_style_radius(row->chambers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->chambers, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->chambers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(row->chambers, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(row->chambers, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row->chambers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->chambers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->labelChamber = lv_label_create(row->chambers);
    lv_obj_set_width(row->labelChamber, LV_SIZE_CONTENT);
    lv_obj_set_height(row->labelChamber, 28);
    lv_obj_set_x(row->labelChamber, 7);
    lv_obj_set_y(row->labelChamber, -20);
    lv_obj_set_align(row->labelChamber, LV_ALIGN_BOTTOM_LEFT);
    lv_label_set_text(row->labelChamber, textDehumidifyingChamber[GetLanguage()]);
    lv_obj_set_style_text_color(row->labelChamber, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(row->labelChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(row->labelChamber, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->buttonBoth = lv_btn_create(row->chambers);
    lv_obj_set_width(row->buttonBoth, 103);
    lv_obj_set_height(row->buttonBoth, 50);
    lv_obj_set_x(row->buttonBoth, 327);
    lv_obj_set_y(row->buttonBoth, -1);
    lv_obj_set_align(row->buttonBoth, LV_ALIGN_BOTTOM_LEFT);
    lv_obj_add_flag(row->buttonBoth, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(row->buttonBoth, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(row->buttonBoth, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->buttonBoth, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->buttonBoth, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->buttonBoth, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(row->buttonBoth, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(row->buttonBoth, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(row->buttonBoth, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row->buttonBoth, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(row->buttonBoth, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(row->buttonBoth, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(row->buttonBoth, 1, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(row->buttonBoth, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(row->buttonBoth, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->buttonBoth, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_opa(row->buttonBoth, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_font(row->buttonBoth, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->buttonBoth, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(row->buttonBoth, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(row->buttonBoth, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(row->buttonBoth, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(row->buttonBoth, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(row->buttonBoth, (void *)AutoDrySettingBothEvent, LV_EVENT_ALL, row);
    row->labelBoth = lv_label_create(row->buttonBoth);
    lv_obj_set_width(row->labelBoth, LV_SIZE_CONTENT);
    lv_obj_set_height(row->labelBoth, LV_SIZE_CONTENT);
    lv_obj_set_align(row->labelBoth, LV_ALIGN_CENTER);
    lv_label_set_long_mode(row->labelBoth, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(row->labelBoth, "L + R");
    lv_obj_set_style_text_align(row->labelBoth, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(row->labelBoth, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->buttonLeft = lv_btn_create(row->chambers);
    lv_obj_set_width(row->buttonLeft, 103);
    lv_obj_set_height(row->buttonLeft, 50);
    lv_obj_set_x(row->buttonLeft, 438);
    lv_obj_set_y(row->buttonLeft, -1);
    lv_obj_set_align(row->buttonLeft, LV_ALIGN_BOTTOM_LEFT);
    lv_obj_add_flag(row->buttonLeft, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(row->buttonLeft, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(row->buttonLeft, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->buttonLeft, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->buttonLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->buttonLeft, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(row->buttonLeft, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(row->buttonLeft, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(row->buttonLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row->buttonLeft, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(row->buttonLeft, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(row->buttonLeft, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(row->buttonLeft, 1, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(row->buttonLeft, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(row->buttonLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->buttonLeft, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_opa(row->buttonLeft, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_font(row->buttonLeft, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->buttonLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(row->buttonLeft, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(row->buttonLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(row->buttonLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(row->buttonLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(row->buttonLeft, (void *)AutoDrySettingLeftEvent, LV_EVENT_ALL, row);
    row->labelLeft = lv_label_create(row->buttonLeft);
    lv_obj_set_width(row->labelLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(row->labelLeft, LV_SIZE_CONTENT);
    lv_obj_set_align(row->labelLeft, LV_ALIGN_CENTER);
    lv_label_set_long_mode(row->labelLeft, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(row->labelLeft, "L");
    lv_obj_set_style_text_align(row->labelLeft, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(row->labelLeft, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->buttonRight = lv_btn_create(row->chambers);
    lv_obj_set_width(row->buttonRight, 103);
    lv_obj_set_height(row->buttonRight, 50);
    lv_obj_set_x(row->buttonRight, 549);
    lv_obj_set_y(row->buttonRight, -1);
    lv_obj_set_align(row->buttonRight, LV_ALIGN_BOTTOM_LEFT);
    lv_obj_add_flag(row->buttonRight, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(row->buttonRight, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(row->buttonRight, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->buttonRight, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->buttonRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->buttonRight, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(row->buttonRight, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(row->buttonRight, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(row->buttonRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row->buttonRight, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(row->buttonRight, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(row->buttonRight, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(row->buttonRight, 1, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(row->buttonRight, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(row->buttonRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->buttonRight, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_opa(row->buttonRight, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_text_font(row->buttonRight, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->buttonRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(row->buttonRight, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(row->buttonRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(row->buttonRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(row->buttonRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(row->buttonRight, (void *)AutoDrySettingRightEvent, LV_EVENT_ALL, row);
    row->labelRight = lv_label_create(row->buttonRight);
    lv_obj_set_width(row->labelRight, LV_SIZE_CONTENT);
    lv_obj_set_height(row->labelRight, LV_SIZE_CONTENT);
    lv_obj_set_align(row->labelRight, LV_ALIGN_CENTER);
    lv_label_set_long_mode(row->labelRight, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(row->labelRight, "R");
    lv_obj_set_style_text_align(row->labelRight, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(row->labelRight, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    return row;
}

static void AutoDrySettingRowOpen(AutoDryRow *row, bool open)
{
    if (row != NULL) {
        if (open) {
            if (row->frame != NULL)
                lv_obj_set_height(row->frame, 125);
            if (row->chambers != NULL)
                lv_obj_clear_flag(row->chambers, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (row->frame != NULL)
                lv_obj_set_height(row->frame, 64);
            if (row->chambers != NULL)
                lv_obj_add_flag(row->chambers, LV_OBJ_FLAG_HIDDEN);
        }
    }
    AutoDrySettingAlignRows();
}

static void AutoDrySettingRowEnable(AutoDryRow *row, bool enable)
{
    if (row != NULL) {
        if (enable) {
            if (row->switchDry != NULL) {
                lv_obj_clear_flag(row->switchDry, LV_OBJ_FLAG_HIDDEN);
                lv_obj_clear_state(row->switchDry, LV_STATE_CHECKED);
            }
            AutoDrySettingRowOpen(row, true);
        } else {
            if (row->switchDry != NULL) {
                lv_obj_add_flag(row->switchDry, LV_OBJ_FLAG_HIDDEN);
                lv_obj_clear_state(row->switchDry, LV_STATE_CHECKED);
            }
            AutoDrySettingRowOpen(row, false);
        }
    }
}

static void AutoDrySettingRowSwitch(AutoDryRow *row, bool on)
{
    if (row != NULL && row->switchDry != NULL) {
        if (on) {
            lv_obj_add_state(row->switchDry, LV_STATE_CHECKED);
            AutoDrySettingRowOpen(row, true);
        } else {
            lv_obj_clear_state(row->switchDry, LV_STATE_CHECKED);
            AutoDrySettingRowOpen(row, false);
            AutoDrySettingRowMark(row, 0);
        }
    }
    return;
}

static void AutoDrySettingRowMark(AutoDryRow *row, int chambers)
{
    if (row == NULL || row->buttonBoth == NULL || row->buttonLeft == NULL || row->buttonRight == NULL)
        return;
    lv_obj_clear_state(row->buttonBoth, LV_STATE_CHECKED);
    lv_obj_clear_state(row->buttonLeft, LV_STATE_CHECKED);
    lv_obj_clear_state(row->buttonRight, LV_STATE_CHECKED);
    switch (chambers) {
    case 1:
        lv_obj_add_state(row->buttonLeft, LV_STATE_CHECKED);
        break;
    case 2:
        lv_obj_add_state(row->buttonRight, LV_STATE_CHECKED);
        break;
    case 3:
        lv_obj_add_state(row->buttonBoth, LV_STATE_CHECKED);
        break;
    default:
        break;
    }
    return;
}

static bool AutoDrySettingRowSetBox(AutoDryRow *row, unsigned char number, int isPro)
{
    if (row == NULL || row->labelBox == NULL)
        return false;
    if (number == 0 || number > 4)
        return false;
    row->box = number;
    lv_label_set_text_fmt(row->labelBox, "%s-%d", isPro == 1 ? "CFS 2" : "CFS ", number);
    if (isPro == 1) {
        AutoDrySettingRowEnable(row, true);
        return true;
    }
    AutoDrySettingRowEnable(row, false);
    return false;
}

static void AutoDrySettingRowSetText(AutoDryRow *row, const char *text)
{
    if (row == NULL || row->labelChamber == NULL)
        return;
    lv_label_set_text_fmt(row->labelChamber, "%s", text);
    return;
}

static void AutoDrySettingRowShow(AutoDryRow *row, bool show)
{
    if (row == NULL || row->frame == NULL)
        return;
    if (show) {
        lv_obj_clear_flag(row->frame, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(row->frame, LV_OBJ_FLAG_HIDDEN);
    }
    AutoDrySettingAlignRows();
}

void ui_Screen_AutoDrySetting_screen_init(void)
{
    ui_Screen_AutoDrySetting = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_AutoDrySetting, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    panelNavigation = lv_obj_create(ui_Screen_AutoDrySetting);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageHome = lv_img_create(panelNavigation);
    lv_img_set_src(imageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(imageHome, 80);
    lv_obj_set_height(imageHome, 96);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAxisMove = lv_img_create(panelNavigation);
    lv_img_set_src(imageAxisMove, &ui_img_shared_80x96_6);
    lv_obj_set_width(imageAxisMove, 80);
    lv_obj_set_height(imageAxisMove, 96);
    lv_obj_set_x(imageAxisMove, 0);
    lv_obj_set_y(imageAxisMove, 96);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_set_x(imageFiles, 0);
    lv_obj_set_y(imageFiles, 192);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSettings = lv_img_create(panelNavigation);
    lv_img_set_src(imageSettings, &ui_img_shared_80x96_9);
    lv_obj_set_width(imageSettings, 80);
    lv_obj_set_height(imageSettings, 96);
    lv_obj_set_x(imageSettings, 0);
    lv_obj_set_y(imageSettings, 288);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageService = lv_img_create(panelNavigation);
    lv_img_set_src(imageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(imageService, 80);
    lv_obj_set_height(imageService, 96);
    lv_obj_set_x(imageService, 0);
    lv_obj_set_y(imageService, 384);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBody = lv_obj_create(ui_Screen_AutoDrySetting);
    lv_obj_set_width(panelBody, 720);
    lv_obj_set_height(panelBody, 480);
    lv_obj_set_x(panelBody, 80);
    lv_obj_set_y(panelBody, 0);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelBody);
    lv_obj_set_width(panelContent, 696);
    lv_obj_set_height(panelContent, 456);
    lv_obj_set_x(panelContent, -1);
    lv_obj_set_y(panelContent, 0);
    lv_obj_set_align(panelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTitle = lv_obj_create(panelContent);
    lv_obj_set_width(panelTitle, 665);
    lv_obj_set_height(panelTitle, 65);
    lv_obj_set_x(panelTitle, 18);
    lv_obj_set_y(panelTitle, 0);
    lv_obj_clear_flag(panelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = lv_label_create(panelTitle);
    lv_obj_set_width(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTitle, 7);
    lv_obj_set_y(labelTitle, -15);
    lv_obj_set_align(labelTitle, LV_ALIGN_BOTTOM_LEFT);
    lv_label_set_text(labelTitle, textAutoDehumidifying[language]);
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowList = lv_obj_create(panelContent);
    lv_obj_set_width(rowList, 670);
    lv_obj_set_height(rowList, 300);
    lv_obj_set_x(rowList, 20);
    lv_obj_set_y(rowList, 66);
    lv_obj_set_style_radius(rowList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(rowList, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(rowList, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(rowList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(rowList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(rowList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(rowList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(rowList, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (int i = 0; i <= 3; i++)
        rows[i] = AutoDrySettingRowCreate(rowList);
    AutoDrySettingAlignRows();
    buttonBack = lv_btn_create(panelContent);
    lv_obj_set_width(buttonBack, 116);
    lv_obj_set_height(buttonBack, 60);
    lv_obj_set_x(buttonBack, 560);
    lv_obj_set_y(buttonBack, 381);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBack = lv_label_create(buttonBack);
    lv_obj_set_width(labelBack, lv_pct(100));
    lv_obj_set_height(labelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(labelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBack, textBack[language]);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonBack, ui_event_AutoDrySetting_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_AutoDrySetting, ui_event_Screen_AutoDrySetting, LV_EVENT_ALL, NULL);
}

static void ui_event_AutoDrySetting_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_AXIS_MOVE);
        ColorBoxShowSettings();
    }
}

static void ui_event_Screen_AutoDrySetting(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AutoDrySetting.c:722", "load AutoDrySetting page.");
        AutoDrySettingRefresh();
    }
}

void AutoDrySettingRefresh(void)
{
    if (!AutoDrySettingIsShown())
        return;
    int shown = 0;
    for (int i = 0; i <= 3; i++) {
        CfsBox *box = GetCfsBox(i);
        if (box == NULL || box->present == 0 || rows[shown] == NULL)
            continue;
        if (AutoDrySettingRowSetBox(rows[shown], box->number, box->isPro)) {
            AutoDrySettingRowShow(rows[shown], true);
            if (box->autoDryA != 0 && box->autoDryB != 0) {
                AutoDrySettingRowSwitch(rows[shown], true);
                AutoDrySettingRowMark(rows[shown], 3);
            } else if (box->autoDryA != 0) {
                AutoDrySettingRowSwitch(rows[shown], true);
                AutoDrySettingRowMark(rows[shown], 1);
            } else if (box->autoDryB != 0) {
                AutoDrySettingRowSwitch(rows[shown], true);
                AutoDrySettingRowMark(rows[shown], 2);
            } else {
                AutoDrySettingRowSwitch(rows[shown], false);
                AutoDrySettingRowMark(rows[shown], 0);
            }
            shown++;
            continue;
        }
        logcImpl(2, "k1_horizontal_ui/ui_Screen_AutoDrySetting.c:767", "-----obj array failed");
        AutoDrySettingRowSwitch(rows[shown], false);
        AutoDrySettingRowMark(rows[shown], 0);
        shown++;
    }
    for (int i = shown; i <= 3; i++)
        AutoDrySettingRowShow(rows[i], false);
}

void AutoDrySettingShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textAutoDehumidifying[language]);
    if (labelBack != NULL)
        lv_label_set_text(labelBack, textBack[language]);
    for (int i = 0; i <= 3; i++)
        AutoDrySettingRowSetText(rows[i], textDehumidifyingChamber[language]);
}

static void AutoDrySettingAlignRows(void)
{
    for (int i = 1; i <= 3; i++) {
        if (rows[i]->frame != NULL && rows[i - 1]->frame != NULL)
            lv_obj_align_to(rows[i]->frame, rows[i - 1]->frame, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    }
}

static bool AutoDrySettingIsShown(void)
{
    if (ui_Screen_AutoDrySetting != NULL && lv_scr_act() == ui_Screen_AutoDrySetting)
        return true;
    return false;
}
