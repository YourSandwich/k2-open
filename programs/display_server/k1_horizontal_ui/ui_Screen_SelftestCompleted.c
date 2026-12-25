/* The check is done, the last page of the first start. With the mark of a first start on the USB stick it HOMES THE PRINTER and MOVES THE BED down.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestCompleted.c (0xd830c-0xd912c), 1:1 reference. GPLv3. */
#include "ui_Screen_SelftestCompleted.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Changelanguage.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_Updateversion.h"

/* stock leaves room for 256, not for the whole path */
#pragma GCC diagnostic ignored "-Wformat-truncation"

lv_obj_t *ui_Screen_SelftestCompleted;
static bool lastMovesAsked;
lv_obj_t *selftestCompletedButtonBack;
lv_obj_t *buttonOK;
lv_obj_t *labelSelfCheckCompleted;
lv_obj_t *labelOK;
lv_obj_t *selftestCompletedLabelBack;
lv_obj_t *imageDone;

static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_buttonOK(lv_event_t *e);
static void ui_event_Screen_SelftestCompleted(lv_event_t *e);

void ui_Screen_SelftestCompleted_screen_init(void)
{
    ui_Screen_SelftestCompleted = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestCompleted, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen_SelftestCompleted, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestCompleted, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSelfCheckCompleted = lv_label_create(ui_Screen_SelftestCompleted);
    lv_obj_set_width(labelSelfCheckCompleted, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSelfCheckCompleted, LV_SIZE_CONTENT);
    lv_obj_set_x(labelSelfCheckCompleted, 0);
    lv_obj_set_y(labelSelfCheckCompleted, 205);
    lv_obj_set_align(labelSelfCheckCompleted, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelSelfCheckCompleted, "恭喜您已完成所有流程！请开始您的高速打印吧！");
    lv_obj_set_style_text_color(labelSelfCheckCompleted, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSelfCheckCompleted, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSelfCheckCompleted, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSelfCheckCompleted, 9, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestCompletedButtonBack = lv_btn_create(ui_Screen_SelftestCompleted);
    lv_obj_set_width(selftestCompletedButtonBack, 146);
    lv_obj_set_height(selftestCompletedButtonBack, 60);
    lv_obj_set_x(selftestCompletedButtonBack, 196);
    lv_obj_set_y(selftestCompletedButtonBack, 400);
    lv_obj_add_flag(selftestCompletedButtonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestCompletedButtonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestCompletedButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestCompletedButtonBack, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestCompletedButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestCompletedButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestCompletedButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestCompletedLabelBack = lv_label_create(selftestCompletedButtonBack);
    lv_obj_set_width(selftestCompletedLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestCompletedLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestCompletedLabelBack, LV_ALIGN_CENTER);
    lv_label_set_text(selftestCompletedLabelBack, "上一步");
    lv_obj_set_style_text_font(selftestCompletedLabelBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonOK = lv_btn_create(ui_Screen_SelftestCompleted);
    lv_obj_set_width(buttonOK, 146);
    lv_obj_set_height(buttonOK, 60);
    lv_obj_set_x(buttonOK, 458);
    lv_obj_set_y(buttonOK, 400);
    lv_obj_add_flag(buttonOK, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonOK, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonOK, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonOK, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonOK, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonOK, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonOK, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOK = lv_label_create(buttonOK);
    lv_obj_set_width(labelOK, LV_SIZE_CONTENT);
    lv_obj_set_height(labelOK, LV_SIZE_CONTENT);
    lv_obj_set_align(labelOK, LV_ALIGN_CENTER);
    lv_label_set_text(labelOK, "开始");
    lv_obj_set_style_text_font(labelOK, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageDone = lv_img_create(ui_Screen_SelftestCompleted);
    lv_img_set_src(imageDone, &ui_img_SelftestCompleted_46x46);
    lv_obj_set_width(imageDone, LV_SIZE_CONTENT);
    lv_obj_set_height(imageDone, LV_SIZE_CONTENT);
    lv_obj_set_x(imageDone, 385);
    lv_obj_set_y(imageDone, 138);
    lv_obj_add_flag(imageDone, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(imageDone, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(selftestCompletedButtonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonOK, ui_event_buttonOK, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SelftestCompleted, ui_event_Screen_SelftestCompleted, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_SELFTEST_TIPS);
    }
}

static void ui_event_buttonOK(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        isFirstStart = 0;
        if (checkUpdateFlag != 0) {
            checkVersionFlag++;
            if (checkVersionFlag <= 0) {
                checkVersionFlag = 1;
            }
            EnterUpdatePage(1);
            if (CountCfsBoxes() != 0) {
                checkCfsVersionFlag++;
                if (checkCfsVersionFlag <= 0) {
                    checkCfsVersionFlag = 1;
                }
                EnterUpdatePage(5);
            }
        }
        ChangePage(PAGE_PRINT_HOME);
    }
}

static void ui_event_Screen_SelftestCompleted(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        unsigned char language = GetLanguage();
        if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
            PlayTouchTone(2);
        }
        lv_label_set_text(labelSelfCheckCompleted, textSelfCheckCompleted[language]);
        lv_label_set_text(labelOK, textOK_2[language]);
        lv_obj_add_flag(selftestCompletedButtonBack, LV_OBJ_FLAG_HIDDEN);
        lv_obj_align(buttonOK, LV_ALIGN_TOP_MID, 0, 400);
        if (systemState.udisk) {
            char text[256] = {0};
            DeviceState state = GetDeviceState();
            snprintf(text, sizeof(text), "%s/%s", state.udiskPath, GetFirstStartMark());
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestCompleted.c:150", "the path %s", text);
            if (access(text, F_OK) == 0) {
                lv_obj_clear_flag(buttonOK, LV_OBJ_FLAG_CLICKABLE);
                lastMovesAsked = 1;
                SetPrinterItem(UI_SET_CONTROL_AXIS_MOVE, 3, "H00");
            }
        }
    }
}

void SelftestCompletedNextMove(int homed)
{
    if (!lastMovesAsked || ui_Screen_SelftestCompleted == NULL) {
        return;
    }
    if (homed == 1) {
        float z = (float)atof(positionZText);
        float lowest = 0.0f;
        if (deviceModel == 1004) {
            lowest = 299.0f;
        } else if (deviceModel == 1013 || deviceModel == 1014 || deviceModel == 1015 || deviceModel == 1016 ||
                   deviceModel == 1018) {
            lowest = 349.0f;
        } else if (deviceModel == 1017) {
            lowest = 199.0f;
        } else {
            lowest = 249.0f;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestCompleted.c:181", "z position:%f", z);
        char text[64] = {0};
        snprintf(text, sizeof(text), "Z%.0f F%s", lowest - z, "600");
        SetPrinterItem(UI_SET_CONTROL_AXIS_MOVE, strlen(text), text);
    } else if (homed == 2) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestCompleted.c:188", "number:%d", homed);
        if (systemState.udisk) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "%s/%s", GetDeviceState().udiskPath, GetFirstStartMark());
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestCompleted.c:193", "tempbuff:%s", text);
            if (access(text, F_OK) == 0) {
                SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 6, "61111");
            }
        }
    }
}
