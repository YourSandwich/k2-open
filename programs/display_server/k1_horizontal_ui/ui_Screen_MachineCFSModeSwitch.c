/* k1_horizontal_ui/ui_Screen_MachineCFSModeSwitch.c of display-server 1.1.8.0 (0x958b4-0x97290). GPLv3. */
#include "ui_Screen_MachineCFSModeSwitch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "logc.h"
#include "mystyle.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui_Screen_FactoryTest.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"

static char *titleText = "CFS模式切换";
static char *currentText = "当前模式:";
static char *switchToText = "切换为";
static char *unitText = "模式";
static char *runText = "运行";
static char *modeNames[25] = {"标准模式",
                              "整机老化模式",
                              "RFID老化模式",
                              "五通结构老化模式",
                              "五通电机重力老化模式",
                              "缓冲器老化模式",
                              "上料器光电老化模式",
                              "五通光电老化模式",
                              "余量估算老化模式",
                              "主板测试模式",
                              "进退料模块测试模式",
                              "五通模块测试模式",
                              "缓冲器和LED灯测试模式",
                              "上料器测试模式",
                              "全电机正转测试模式",
                              "全电机反转测试模式",
                              "直流有刷电机正转测试模式",
                              "直流有刷电机反转测试模式",
                              "直流无刷电机正转测试模式",
                              "直流无刷电机反转测试模式",
                              "进退料模块拉力测试模式",
                              "整机拉力测试模式",
                              "进退料模块电流测试模式",
                              "硬件认证模式",
                              NULL};
static lv_obj_t *panelPage;
static lv_obj_t *tabs;
static lv_obj_t *tabMode;
static lv_obj_t *panelContent;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *buttonBack;
static lv_obj_t *panelLine;
static lv_obj_t *labelMode;
static lv_obj_t *labelSwitchTo;
static lv_obj_t *labelUnit;
static lv_obj_t *dropdownMode;
static lv_obj_t *buttonRun;
static int currentMode;
static char modeText[64];

static int FindMode(const char *name)
{
    int i = 0;
    for (i = 0; (unsigned int)i <= 23; i++) {
        if (strncmp(modeNames[i], name, strlen(modeNames[i])) == 0) {
            return i;
        }
    }
    return -1;
}

static char *JoinModeNames(char *text, int size)
{
    int i = 0;
    int len = 0;
    memset(text, 0, size);
    for (i = 0; (unsigned int)i <= 23; i++) {
        len += snprintf(&text[len], size - len, "%s", modeNames[i]);
        if (size - len <= 0) {
            break;
        }
        if ((unsigned int)(i + 1) <= 23) {
            text[len] = '\n';
            len++;
        }
    }
    return text;
}

static void SelectMode(lv_obj_t *dropdown, int mode)
{
    lv_dropdown_set_selected(dropdown, mode);
    lv_event_send(dropdown, LV_EVENT_VALUE_CHANGED, NULL);
}

static void StyleButton(lv_obj_t *button)
{
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_PRESSED);
}

lv_obj_t *CreateTextAt(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color, lv_align_t align,
                       const lv_obj_t *base, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(label, base, align, x, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    return label;
}

static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(label, base, align, x, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    return label;
}

static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous, lv_coord_t width)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, width, 59);
    lv_obj_align(button, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(button, previous, LV_ALIGN_OUT_RIGHT_MID, -1, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT,
                                 LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_USER_1);
    return button;
}

static void ui_event_dropdownMode(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        char mode[64];
        lv_dropdown_get_selected_str(target, mode, sizeof(mode));
        snprintf(modeText, 64, "%d", FindMode(mode));
        lv_dropdown_set_text(target, modeText);
        lv_obj_invalidate(target);
        char line[64];
        snprintf(line, sizeof(line), "%s %s", currentText, mode);
        lv_label_set_text(labelMode, line);
        lv_obj_invalidate(labelMode);
    }
}

static void ui_event_button(lv_event_t *e)
{
    char text[200] = {0};
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        unsigned short which = (int)lv_event_get_user_data(e);
        switch (which) {
        case 81:
            if (panelPage != NULL) {
                lv_obj_del_async(panelPage);
                panelPage = NULL;
            }
            break;
        case 82:
            snprintf(text, sizeof(text), "%s%s", "BOX_SET_FACTORY_MODE MODE=", lv_dropdown_get_text(dropdownMode));
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCFSModeSwitch.c:231", "set Clipper Cmd:%s\n", text);
            SendGcode(text);
            currentMode = atoi(lv_dropdown_get_text(dropdownMode));
            break;
        }
    }
}

void ui_machine_cfsmode_switch_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCFSModeSwitch.c:245", "ui_machine_cfsmode_switch_init\n");
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    tabs = lv_tabview_create(panelPage, LV_DIR_TOP, 59);
    lv_obj_set_pos(tabs, 0, 0);
    lv_obj_set_size(tabs, 800, 480);
    lv_obj_set_style_bg_color(tabs, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    tabMode = lv_tabview_add_tab(tabs, titleText);
    lv_obj_set_style_pad_all(tabMode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelPage);
    lv_obj_set_size(panelContent, 800, 59);
    lv_obj_set_pos(panelContent, 0, 0);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelContent);
    lv_obj_set_size(buttonBack, 59, 59);
    lv_obj_align(buttonBack, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonBack, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonBack, &ui_img_shared_13x26, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonBack, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonTab = CreateTab(panelContent, buttonBack, 196);
    labelTab = CreateLabelAt(buttonTab, titleText, lv_font25.font, lv_color_hex(0x17CC5F), LV_ALIGN_CENTER, buttonTab,
                             0, 0);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_clear_flag(buttonTab, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    int freeWidth = 800 - lv_obj_get_width(buttonBack) - lv_obj_get_width(buttonTab);
    panelLine = lv_obj_create(panelContent);
    lv_obj_set_size(panelLine, freeWidth, 2);
    lv_obj_set_pos(panelLine, 796 - freeWidth + 2, 57);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(tabMode);
    lv_obj_set_size(panelContent, 800, 320);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(panelContent, tabMode, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    labelMode = lv_label_create(panelContent);
    lv_label_set_text(labelMode, currentText);
    lv_obj_set_style_text_font(labelMode, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelMode, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelMode, panelContent, LV_ALIGN_TOP_LEFT, 0, 30);
    lv_obj_set_style_pad_left(labelMode, 48, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSwitchTo = lv_label_create(panelContent);
    lv_label_set_text(labelSwitchTo, switchToText);
    lv_obj_set_style_text_font(labelSwitchTo, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSwitchTo, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelSwitchTo, labelMode, LV_ALIGN_OUT_BOTTOM_LEFT, 48, 70);
    dropdownMode = lv_dropdown_create(panelContent);
    char options[1024];
    lv_dropdown_set_options(dropdownMode, JoinModeNames(options, sizeof(options)));
    lv_dropdown_set_dir(dropdownMode, LV_DIR_BOTTOM);
    lv_dropdown_set_symbol(dropdownMode, NULL);
    lv_dropdown_set_text(dropdownMode, "0");
    lv_obj_set_width(dropdownMode, 96);
    lv_obj_set_height(dropdownMode, 50);
    lv_obj_align_to(dropdownMode, labelSwitchTo, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_obj_add_flag(dropdownMode, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownMode, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownMode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownMode, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownMode, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownMode, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownMode, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownMode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownMode, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownMode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownMode, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(lv_dropdown_get_list(dropdownMode), lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(lv_dropdown_get_list(dropdownMode), 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(lv_dropdown_get_list(dropdownMode), lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(lv_dropdown_get_list(dropdownMode), lv_color_hex(0x28292D),
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(lv_dropdown_get_list(dropdownMode), 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUnit = lv_label_create(panelContent);
    lv_label_set_text(labelUnit, unitText);
    lv_obj_set_style_text_font(labelUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelUnit, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelUnit, dropdownMode, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    labelUnit = lv_label_create(panelContent);
    lv_label_set_text(labelUnit, unitText);
    lv_obj_set_style_text_font(labelUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelUnit, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelUnit, dropdownMode, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    buttonRun = lv_btn_create(panelContent);
    lv_obj_set_size(buttonRun, 109, 50);
    lv_obj_align_to(buttonRun, labelUnit, LV_ALIGN_OUT_RIGHT_MID, 400, 0);
    StyleButton(buttonRun);
    CreateLabelAt(buttonRun, runText, lv_font22.font, lv_color_white(), LV_ALIGN_CENTER, buttonRun, 0, 0);
    lv_obj_add_event_cb(dropdownMode, ui_event_dropdownMode, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonRun, ui_event_button, LV_EVENT_CLICKED, (void *)82);
    lv_obj_add_event_cb(buttonBack, ui_event_button, LV_EVENT_CLICKED, (void *)81);
    SelectMode(dropdownMode, currentMode);
}
