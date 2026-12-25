/* k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c of display-server 1.1.8.0 (0x84810-0x88d4c). GPLv3. This page moves, probes and heats. */
#include "ui_Screen_HotBedManualAdjust.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <json-c/json.h>

#include "custom.h"
#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_Screen_MachineTest.h"
#include "ui_Screen_Widgets.h"

static double heightAt[4] = {255.0, 255.0, 255.0, 255.0};
static lv_obj_t *panelPage;
static lv_obj_t *unused1;
static lv_obj_t *unused2;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonPass;
static lv_obj_t *labelPass;
static lv_obj_t *buttonFail;
static lv_obj_t *labelFail;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *labelLast;
static lv_obj_t *panelLine;
static lv_obj_t *panelContent;
static lv_obj_t *labelPoint[4];
static lv_obj_t *imageState[4];
static lv_obj_t *imageTurn[4];
static lv_obj_t *panelPoint[4];
static lv_obj_t *labelDifference[4];
static lv_obj_t *imageBed;
static lv_obj_t *labelHint;
static lv_obj_t *panelHint;
static char pressedKey;
static unsigned char pointsDone;
static unsigned char pointsPressed;
static double lastHeight;
static double heights[4];
static unsigned char pointsAtStart;
static double highest;
static bool isAutoCheck;
static unsigned char pointsChecked;
static bool isZMaxTestOn;

static void EndAutoCheckWait(lv_timer_t *timer);
static void ForgetPage(void);
static void ReadLastState(void);
static void SetPointState(char point, int state);
static void EnableFirstPoint(void);
static void ShowPoints(void);
static void DisablePoints(void);
static void ProbePoint(char point, char isLifted);
static void LiftNozzle(void);
static void StartZMaxTest(void);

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

static void PressPoint(lv_obj_t *point)
{
    int isPressed = 1;
    LV_UNUSED(isPressed);
    for (unsigned int i = 0; i < sizeof(panelPoint) / sizeof(panelPoint[0]); i++) {
        isPressed = 0;
        if (point == panelPoint[i]) {
            isPressed = 1;
            pressedKey = i + '1';
            pointsPressed |= 1 << i;
            DisablePoints();
        }
        lv_obj_invalidate(panelPoint[i]);
    }
}

static void SetHeight(int point, int isUnknown, double height)
{
    if (isUnknown != 0) {
        heightAt[point] = 255.0;
    } else {
        heightAt[point] = height;
    }
    for (unsigned int i = 0; i < sizeof(heightAt) / sizeof(heightAt[0]); i++) {
        int point1 = i;
        int point2 = i + 1 < sizeof(heightAt) / sizeof(heightAt[0]) ? i + 1 : 0;
        if (heightAt[point1] != 255.0 && heightAt[point2] != 255.0) {
            if (labelDifference[i] != NULL) {
                lv_label_set_text_fmt(labelDifference[i], "%.3f", fabs(heightAt[point1] - heightAt[point2]));
                logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:172",
                         "-------ypdate hot bed %d abs value real text ", i, lv_label_get_text(labelDifference[i]));
            }
        } else if (labelDifference[i] != NULL) {
            lv_label_set_text(labelDifference[i], "");
        }
    }
}

static void ui_event_buttonPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_BED_LEVELLING, TEST_PASSED);
        SaveTestResult(TEST_BED_LEVELLING, TEST_PASSED);
    }
}

static void ui_event_buttonFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_BED_LEVELLING, TEST_FAILED);
        SaveTestResult(TEST_BED_LEVELLING, TEST_FAILED);
    }
}

static void ui_event_panelPoint(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    int unused __attribute__((unused)) = 0;
    if (code == LV_EVENT_CLICKED) {
        char key = (int)lv_event_get_user_data(e);
        char gcode[100] = {0};
        if ((pointsAtStart & 15) != 15) {
            if (pressedKey == 0) {
                snprintf(gcode, sizeof(gcode), "G28\n");
                SendGcode(gcode);
                memset(gcode, 0, sizeof(gcode));
                snprintf(gcode, sizeof(gcode), "NOZZLE_CLEAR\n G28 Z");
                SendGcode(gcode);
                SendGcode("BED_MESH_CLEAR");
            }
            DisablePoints();
            lv_label_set_text_fmt(labelHint, "#83868B %s #", "获取初始数据中");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:228",
                     "-------ui_event_ImgBtn_Press hot bed adj prompt real text ", lv_label_get_text(labelHint));
            ProbePoint(1, 1);
        } else {
            PressPoint(target);
            lv_label_set_text_fmt(labelHint, "#83868B %s #", "正在进行校准");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:235",
                     "-------ui_event_ImgBtn_Press hot bed adj prompt real text ", lv_label_get_text(labelHint));
            ProbePoint(key - '0', 0);
            SetHeight(key - '1', 1, 0.0);
        }
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED && panelPage != NULL) {
        lv_obj_del(panelPage);
        panelPage = NULL;
        pointsDone = 0;
        pointsPressed = 0;
        isAutoCheck = 0;
        pointsChecked = 0;
        ForgetPage();
        StartZMaxTest();
        logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:261", "ui_hot_bed_manual_adjust finished\n");
    }
}

void ui_hot_bed_manual_adjust_init(lv_obj_t *parent)
{
    (void)parent;
    unsigned int i = 0;
    pointsDone = 0;
    pointsPressed = 0;
    pressedKey = 0;
    lastHeight = 0.0;
    pointsAtStart = 0;
    highest = 0.0;
    isAutoCheck = 0;
    pointsChecked = 0;
    memset(heights, 0, 32);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:281", "ui_hot_bed_manual_adjust_init\n");
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBar = lv_obj_create(panelPage);
    lv_obj_set_size(panelBar, 800, 59);
    lv_obj_set_pos(panelBar, 0, 11);
    lv_obj_clear_flag(panelBar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBar, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBar, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelBar);
    lv_obj_set_size(buttonBack, 80, 59);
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
    buttonPass = lv_btn_create(panelBar);
    lv_obj_set_size(buttonPass, 130, 50);
    lv_obj_align_to(buttonPass, panelBar, LV_ALIGN_TOP_RIGHT, -20, 4);
    lv_obj_add_flag(buttonPass, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonPass, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPass, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPass, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPass, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPass, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonPass, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonPass, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonPass, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonPass, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_flag(buttonPass, LV_OBJ_FLAG_HIDDEN);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:350", "-------hot bed adj pass btn text ",
             textTestPassed);
    labelPass = CreateTestLabel(buttonPass, textTestPassed, lv_font25.font, lv_color_white(), 9, buttonPass, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:353", "-------hot bed adj pass btn real text ",
             lv_label_get_text(labelPass));
    buttonFail = lv_btn_create(panelBar);
    lv_obj_set_size(buttonFail, 130, 50);
    lv_obj_align_to(buttonFail, buttonPass, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    lv_obj_add_flag(buttonFail, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonFail, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonFail, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonFail, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonFail, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonFail, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonFail, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonFail, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonFail, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonFail, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_flag(buttonFail, LV_OBJ_FLAG_HIDDEN);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:369", "-------hot bed adj fail btn text ",
             textTestFailed);
    labelFail = CreateTestLabel(buttonFail, textTestFailed, lv_font25.font, lv_color_white(), 9, buttonFail, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:372", "-------hot bed adj fail btn real text ",
             lv_label_get_text(labelFail));
    lv_obj_add_state(buttonFail, LV_STATE_DISABLED);
    lv_obj_add_state(buttonPass, LV_STATE_DISABLED);
    lv_obj_add_event_cb(buttonPass, ui_event_buttonPass, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFail, ui_event_buttonFail, LV_EVENT_ALL, NULL);
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLast, -23);
    buttonTab = CreateTab(panelBar, buttonBack, 196);
    labelTab = CreateLabelAt(buttonTab, "热床手动校准", lv_font25.font, lv_color_hex(0x17CC5F), LV_ALIGN_CENTER,
                             buttonTab, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:393", "-------hot bed adj title btn real text ",
             lv_label_get_text(labelTab));
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_clear_flag(buttonTab, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    int w2 = 800 - lv_obj_get_width(buttonBack) - lv_obj_get_width(buttonTab);
    panelLine = lv_obj_create(panelBar);
    lv_obj_set_size(panelLine, w2, 2);
    lv_obj_set_pos(panelLine, 796 - w2 + 2, 57);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelPage);
    lv_obj_set_size(panelContent, 800, 410);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(panelContent, panelPage, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_shadow_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageBed = lv_img_create(panelContent);
    lv_obj_set_size(imageBed, 354, 234);
    lv_img_set_src(imageBed, &ui_img_HotBedManualAdjust_354x234);
    lv_obj_align_to(imageBed, panelContent, LV_ALIGN_TOP_LEFT, 79, 54);
    lv_img_set_pivot(imageBed, 0, 0);
    for (i = 0; i < sizeof(panelPoint) / sizeof(panelPoint[0]); i++) {
        labelDifference[i] = lv_label_create(imageBed);
        lv_obj_set_size(labelDifference[i], 40, 20);
        lv_obj_set_style_bg_opa(labelDifference[i], 0, LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_set_style_border_opa(labelDifference[i], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelDifference[i], " ");
        lv_obj_set_style_text_opa(labelDifference[i], 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelDifference[i], lv_font14.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelDifference[i], lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(labelDifference[i], LV_OBJ_FLAG_HIDDEN);
        panelPoint[i] = lv_obj_create(panelPage);
        lv_obj_set_size(panelPoint[i], 50, 50);
        lv_obj_set_style_bg_color(panelPoint[i], lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelPoint[i], 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(panelPoint[i], 70, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panelPoint[i], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panelPoint[i], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(panelPoint[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_shadow_width(panelPoint[i], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *label = lv_label_create(panelPoint[i]);
        lv_obj_set_width(label, LV_SIZE_CONTENT);
        lv_obj_set_height(label, LV_SIZE_CONTENT);
        lv_obj_set_align(label, LV_ALIGN_CENTER);
        lv_obj_set_style_bg_opa(label, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_label_set_text_fmt(label, "%d", i + 1);
        lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(label, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(panelPoint[i], ui_event_panelPoint, LV_EVENT_CLICKED, (void *)(i + '1'));
        switch (i) {
        case 0:
            lv_obj_align_to(panelPoint[i], imageBed, LV_ALIGN_BOTTOM_LEFT, 20, -100);
            lv_obj_align_to(labelDifference[i], panelPoint[i], LV_ALIGN_OUT_RIGHT_MID, 70, -2);
            break;
        case 1:
            lv_obj_align_to(panelPoint[i], imageBed, LV_ALIGN_BOTTOM_RIGHT, -20, -100);
            lv_obj_align_to(labelDifference[i], panelPoint[i], LV_ALIGN_OUT_TOP_MID, -14, -11);
            break;
        case 2:
            lv_obj_align_to(panelPoint[i], imageBed, LV_ALIGN_TOP_RIGHT, -50, 6);
            lv_obj_align_to(labelDifference[i], panelPoint[i], LV_ALIGN_OUT_LEFT_MID, -40, -3);
            break;
        case 3:
            lv_obj_align_to(panelPoint[i], imageBed, LV_ALIGN_TOP_LEFT, 45, 6);
            lv_obj_align_to(labelDifference[i], panelPoint[i], LV_ALIGN_OUT_BOTTOM_MID, -15, 5);
            break;
        default:
            break;
        }
    }
    panelHint = lv_obj_create(panelContent);
    lv_obj_set_size(panelHint, 300, 33);
    lv_obj_align_to(panelHint, imageBed, LV_ALIGN_OUT_BOTTOM_MID, 0, 40);
    lv_obj_set_style_bg_color(panelHint, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelHint, LV_OBJ_FLAG_SCROLLABLE);
    labelHint = lv_label_create(panelHint);
    lv_label_set_recolor(labelHint, 1);
    lv_label_set_text_fmt(labelHint, "#83868B %s #", "请点击上图中数字进行初始化");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:507", "-------hot bed adj prompt real text ",
             lv_label_get_text(labelHint));
    lv_obj_set_style_align(labelHint, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelHint, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHint, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelHint, LV_ALIGN_CENTER, 0, 0);
    char text[256] = {0};
    for (i = 0; i < sizeof(panelPoint) / sizeof(panelPoint[0]); i++) {
        labelPoint[i] = lv_label_create(panelContent);
        lv_obj_set_size(labelPoint[i], 140, 33);
        lv_obj_set_style_text_line_space(labelPoint[i], 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelPoint[i], 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelPoint[i], lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelPoint[i], lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align_to(labelPoint[i], imageBed, LV_ALIGN_OUT_RIGHT_TOP, 46, i * 70 + 10);
        lv_label_set_recolor(labelPoint[i], 1);
        lv_label_set_text_fmt(labelPoint[i], "%d:", i + 1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:527",
                 "-------hot bed adj status %d real text : %s", i, lv_label_get_text(labelPoint[i]));
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
        imageState[i] = lv_img_create(panelContent);
        lv_obj_set_size(imageState[i], LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_img_set_src(imageState[i], text);
        lv_obj_align_to(imageState[i], labelPoint[i], LV_ALIGN_OUT_RIGHT_MID, 20, 0);
        lv_obj_add_flag(imageState[i], LV_OBJ_FLAG_HIDDEN);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "turn_left.png");
        imageTurn[i] = lv_img_create(panelContent);
        lv_obj_set_size(imageTurn[i], LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_img_set_src(imageTurn[i], text);
        lv_obj_align_to(imageTurn[i], labelPoint[i], LV_ALIGN_OUT_RIGHT_MID, 60, 0);
        lv_obj_add_flag(imageTurn[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    ReadLastState();
    EnableFirstPoint();
}

void HotBedManualAdjustShowResult(double z)
{
    if (panelPage == NULL) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:566",
             "RefreshBedAdjustResult Press_Record:%d, result:%f", pressedKey, z);
    if (pressedKey == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:570",
                 "---------pos value init flag %0x, result %f", pointsAtStart, z);
        if ((pointsAtStart & 15) != 15) {
            signed char known = pointsAtStart & 15;
            switch (known) {
            case 0:
                heights[0] = z;
                pointsAtStart = 1;
                LiftNozzle();
                ProbePoint(2, 1);
                break;
            case 1:
                heights[1] = z;
                pointsAtStart |= 2;
                LiftNozzle();
                ProbePoint(3, 1);
                break;
            case 3:
                heights[2] = z;
                pointsAtStart |= 4;
                LiftNozzle();
                ProbePoint(4, 1);
                break;
            case 7: {
                heights[3] = z;
                pointsAtStart |= 8;
                highest = heights[0];
                signed char count = 4;
                int highestPoint = 0;
                for (int i = 1; i < count; i++) {
                    if (heights[i] > highest) {
                        highest = heights[i];
                        highestPoint = i;
                    }
                }
                LiftNozzle();
                pointsPressed = 0;
                pointsDone = 0;
                EnableFirstPoint();
                if (labelPoint[highestPoint] != NULL) {
                    lv_label_set_text_fmt(labelPoint[highestPoint], "%d: #17CC5F %.3f mm#", highestPoint + 1, highest);
                }
                if (labelHint != NULL) {
                    lv_label_set_text_fmt(labelHint, "#83868B %s #", "请点击上图中数字进行校准");
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:624",
                             "RefreshBedAdjustResult hot bed adj prompt real text : %s", lv_label_get_text(labelHint));
                }
                break;
            }
            default:
                break;
            }
        }
        return;
    } else if (isAutoCheck) {
        signed char known = pointsChecked;
        switch (known) {
        case 0:
            memset(heights, 0, 32);
            heights[0] = z;
            pointsChecked = 1;
            LiftNozzle();
            ProbePoint(2, 0);
            break;
        case 1:
            heights[1] = z;
            pointsChecked |= 2;
            LiftNozzle();
            ProbePoint(3, 0);
            break;
        case 3:
            heights[2] = z;
            pointsChecked |= 4;
            LiftNozzle();
            ProbePoint(4, 0);
            break;
        case 7: {
            heights[3] = z;
            pointsChecked |= 8;
            LiftNozzle();
            highest = heights[0];
            signed char count = 4;
            int highestPoint = 0;
            LV_UNUSED(highestPoint);
            for (int i = 1; i < count; i++) {
                if (heights[i] > highest) {
                    highest = heights[i];
                    highestPoint = i;
                }
            }
            if (labelPoint[0] != NULL) {
                lv_label_set_text_fmt(labelPoint[0], "%d: #17CC5F %.3f mm#", 1, heights[0] - highest);
            }
            if (imageState[0] != NULL) {
                lv_obj_add_flag(imageState[0], LV_OBJ_FLAG_HIDDEN);
            }
            if (labelPoint[1] != NULL) {
                lv_label_set_text_fmt(labelPoint[1], "%d: #17CC5F %.3f mm#", 2, heights[1] - highest);
            }
            if (imageState[1] != NULL) {
                lv_obj_add_flag(imageState[1], LV_OBJ_FLAG_HIDDEN);
            }
            if (labelPoint[2] != NULL) {
                lv_label_set_text_fmt(labelPoint[2], "%d: #17CC5F %.3f mm#", 3, heights[2] - highest);
            }
            if (imageState[2] != NULL) {
                lv_obj_add_flag(imageState[2], LV_OBJ_FLAG_HIDDEN);
            }
            if (labelPoint[3] != NULL) {
                lv_label_set_text_fmt(labelPoint[3], "%d: #17CC5F %.3f mm#", 4, heights[3] - highest);
            }
            if (imageState[3] != NULL) {
                lv_obj_add_flag(imageState[3], LV_OBJ_FLAG_HIDDEN);
            }
            double limit = 0.0;
            if (deviceModel == 1014) {
                limit = 0.1f;
            } else if (deviceModel == 1015) {
                limit = 0.1f;
            } else if (deviceModel == 1017) {
                limit = 0.1f;
            } else {
                limit = 0.5;
            }
            char isLevel = 1;
            for (int i = 0; i <= 3; i++) {
                if (limit <= fabs(highest - heights[i])) {
                    isLevel = 0;
                    break;
                }
            }
            if (isLevel != 0) {
                ShowTestResult(TEST_BED_LEVELLING, TEST_PASSED);
                SaveTestResult(TEST_BED_LEVELLING, TEST_PASSED);
                lv_label_set_text_fmt(labelLast, "状态：#108020 %s#", "通过");
            } else {
                ShowTestResult(TEST_BED_LEVELLING, TEST_FAILED);
                SaveTestResult(TEST_BED_LEVELLING, TEST_FAILED);
                EnableFirstPoint();
                lv_label_set_text_fmt(labelLast, "状态：#FF1030 %s#", "不通过");
                pointsDone = 0;
                pointsPressed = 0;
                isAutoCheck = 0;
                pointsChecked = 0;
            }
            lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
            lv_label_set_text_fmt(labelHint, "#83868B %s #", "热床自动校验完成");
            break;
        }
        default:
            break;
        }
        return;
    } else {
        lastHeight = z;
        ShowPoints();
        LiftNozzle();
        const char *key = &pressedKey;
        if (key == NULL) {
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:773",
                 "RefreshBedAdjustResult input_char:%s, result:%f", key, z);
        char point = *key - '0';
        logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:776", "index : %d\n", point);
        if (point > 4) {
            return;
        }
        int index = point - 1;
        if (labelPoint[index] != NULL) {
            lv_label_set_text_fmt(labelPoint[index], "%d: #17CC5F %.3f mm#", point, z - highest);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:788",
                     "RefreshBedAdjustResult hot bed adj status %d real text : %s", point,
                     lv_label_get_text(labelPoint[index]));
            double bedAdjustRange = 0.0;
            if (deviceModel == 1014) {
                bedAdjustRange = 0.1f;
            } else if (deviceModel == 1015) {
                bedAdjustRange = 0.1f;
            } else if (deviceModel == 1017) {
                bedAdjustRange = 0.1f;
            } else {
                bedAdjustRange = 0.5;
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:806", "bedAdjustRange: %f\n", bedAdjustRange);
            if (fabs(z - highest) - fabs(bedAdjustRange) <= 0.0) {
                char text[256] = {0};
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
                if (imageState[index] != NULL) {
                    lv_img_set_src(imageState[index], text);
                    lv_obj_clear_flag(imageState[index], LV_OBJ_FLAG_HIDDEN);
                    lv_obj_align_to(imageState[index], labelPoint[index], LV_ALIGN_OUT_RIGHT_MID, 15, 0);
                }
                if (imageTurn[index] != NULL) {
                    lv_obj_add_flag(imageTurn[index], LV_OBJ_FLAG_HIDDEN);
                }
                pointsDone |= 1 << index;
                int count = 4;
                SetPointState(index, 3);
                for (int i = index; i < count - 1; i++) {
                    if ((pointsPressed >> (i + 1) & 1) != 0 && (pointsDone >> (i + 1) & 1) == 0) {
                        SetPointState(i + 1, 1);
                        break;
                    }
                    if ((pointsPressed >> (i + 1) & 1) == 0) {
                        SetPointState(i + 1, 1);
                        break;
                    }
                }
            } else {
                pointsDone &= ~(1 << index);
                if (imageState[index] != NULL) {
                    lv_img_set_src(imageState[index], &ui_img_shared_30x30_1);
                    lv_obj_clear_flag(imageState[index], LV_OBJ_FLAG_HIDDEN);
                    lv_obj_align_to(imageState[index], labelPoint[index], LV_ALIGN_OUT_RIGHT_MID, 15, -6);
                }
                if (z < highest) {
                    if (imageTurn[index] != NULL) {
                        char text[256] = {0};
                        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                                 "turn_left.png");
                        lv_img_set_src(imageTurn[index], text);
                        lv_obj_clear_flag(imageTurn[index], LV_OBJ_FLAG_HIDDEN);
                    }
                } else if (imageTurn[index] != NULL) {
                    char text[256] = {0};
                    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "turn_right.png");
                    lv_img_set_src(imageTurn[index], text);
                    lv_obj_clear_flag(imageTurn[index], LV_OBJ_FLAG_HIDDEN);
                }
                if (imageTurn[index] != NULL && imageState[index] != NULL) {
                    lv_obj_update_layout(imageState[index]);
                    lv_obj_align_to(imageTurn[index], imageState[index], LV_ALIGN_OUT_RIGHT_MID, 15, -9);
                }
            }
        }
        if (labelHint != NULL) {
            lv_label_set_text_fmt(labelHint, "#83868B %s #", "请点击上图中数字进行校准");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:887",
                     "RefreshBedAdjustResult hot bed adj prompt real text : %s", lv_label_get_text(labelHint));
        }
        SetHeight(point - 1, 0, z);
        if ((pointsPressed & 15) == 15 && (pointsDone & 15) == 15) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:910", "---------手动检测完成-----");
            isAutoCheck = 1;
            pointsChecked = 0;
            LiftNozzle();
            char text[8] = {0};
            snprintf(text, sizeof(text), "G28\n ");
            SendGcode(text);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:917", "---------send G28-----");
            SendGcode("BED_MESH_CLEAR");
            ProbePoint(1, 0);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:920", "---------send move to pos 1-----");
            DisablePoints();
            lv_label_set_text_fmt(labelHint, "#83868B %s #", "热床自动校验中");
            lv_obj_add_state(buttonBack, LV_STATE_DISABLED);
            lv_timer_t *timer = lv_timer_create(EndAutoCheckWait, 60000, NULL);
            lv_timer_set_repeat_count(timer, 1);
        }
    }
}

static void EndAutoCheckWait(lv_timer_t *timer)
{
    (void)timer;
    if (buttonBack != NULL) {
        lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:939", "z_auto_check timeout.");
}

static void ForgetPage(void)
{
    panelPage = NULL;
    unused1 = NULL;
    unused2 = NULL;
    panelBar = NULL;
    buttonBack = NULL;
    buttonPass = NULL;
    labelPass = NULL;
    buttonFail = NULL;
    labelFail = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    panelContent = NULL;
    signed char count = 4;
    for (signed char i = 0; i < count; i++) {
        labelPoint[i] = NULL;
        imageState[i] = NULL;
        imageTurn[i] = NULL;
    }
    count = 4;
    for (signed char i = 0; i < count; i++) {
        panelPoint[i] = NULL;
    }
    count = 4;
    for (signed char i = 0; i < count; i++) {
        labelDifference[i] = NULL;
    }
    imageBed = NULL;
    labelHint = NULL;
    panelHint = NULL;
    labelLast = NULL;
    panelLine = NULL;
}

static void SetAllPoints(char state)
{
    for (unsigned int i = 0; i < sizeof(panelPoint) / sizeof(panelPoint[0]); i++) {
        SetPointState(i, state);
    }
}

static void ShowLastState(TestResult state)
{
    if (panelPage == NULL || labelLast == NULL) {
        return;
    }
    if (state == TEST_PASSED) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#108020 %s#", "通过");
    } else if (state == TEST_FAILED) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#FF1030 %s#", "不通过");
    } else {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#FFD15B %s#", "待测试");
    }
    if (labelLast != NULL) {
        lv_obj_clear_flag(labelLast, LV_OBJ_FLAG_HIDDEN);
    }
    return;
}

static void ReadLastState(void)
{
    if (access(FileManagerGetMachineTestInfoPath(), F_OK) != 0) {
        ShowLastState(TEST_OPEN);
        return;
    }
    struct json_object *root = json_object_from_file(FileManagerGetMachineTestInfoPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *manualBed = json_object_object_get(root, "ManualBed");
        if (manualBed != NULL && json_object_is_type(manualBed, json_type_int)) {
            int state = json_object_get_int(manualBed);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}

static void SetPointState(char point, int state)
{
    int count = 4;
    if (count <= point) {
        return;
    }
    if (panelPage == NULL || panelPoint[(int)point] == NULL) {
        return;
    }
    lv_obj_clear_state(panelPoint[(int)point], LV_STATE_DISABLED);
    switch (state) {
    case 1:
        lv_obj_set_style_bg_color(panelPoint[(int)point], lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 2:
        lv_obj_set_style_bg_color(panelPoint[(int)point], lv_color_hex(0x108020), LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 3:
        lv_obj_set_style_bg_color(panelPoint[(int)point], lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    default:
        lv_obj_add_state(panelPoint[(int)point], LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(panelPoint[(int)point], lv_color_hex(0x454850), LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    }
    return;
}

void ShowPointPressed(char point)
{
    SetPointState(point, 2);
}

void ShowPointsDone(char points)
{
    int count = 4;
    for (int i = 0; i < count; i++) {
        if (i > 7) {
            break;
        }
        if ((points >> i & 1) != 0) {
            SetPointState(i, 3);
        }
    }
}

static void EnableFirstPoint(void)
{
    SetAllPoints(0);
    SetPointState(0, 1);
}

static void ShowPoints(void)
{
    int count = 4;
    for (int i = 0; i < count; i++) {
        if ((pointsPressed >> i & 1) == 0) {
            break;
        }
        if ((pointsDone >> i & 1) != 0) {
            SetPointState(i, 3);
        } else {
            SetPointState(i, 1);
        }
    }
    if (pressedKey == 0) {
        if ((pointsPressed & 1) != 0) {
            SetPointState(0, 2);
        }
    } else {
        int index = pressedKey - '1';
        if ((pointsPressed >> index & 1) != 0) {
            SetPointState(index, 2);
        }
    }
}

static void DisablePoints(void)
{
    SetAllPoints(0);
}

static void ProbePoint(char point, char isLifted)
{
    char gcode[100] = {0};
    if (isLifted) {
        snprintf(gcode, sizeof(gcode), "G91\n G1 Z10 F6000\n G90\n M400\n ");
    }
    char move[60] = {0};
    UpdataPara para = GetUpdataPara();
    switch (point) {
    case 1:
        strcat(gcode, "G1 X5 Y5 F12000\n probe");
        break;
    case 2:
        snprintf(move, sizeof(move), "G1 X%d Y5 F12000\n probe", para.bedSizeX - 5);
        strcat(gcode, move);
        break;
    case 3:
        snprintf(move, sizeof(move), "G1 X%d Y%d F12000\n probe", para.bedSizeX - 5, para.bedSizeY - 5);
        strcat(gcode, move);
        break;
    case 4:
        snprintf(move, sizeof(move), "G1 X5 Y%d F12000\n probe", para.bedSizeY - 5);
        strcat(gcode, move);
        break;
    default:
        break;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:1166", "-------bed manual pos %c, cmd : %s", point,
             gcode);
    SendGcode(gcode);
}

static void LiftNozzle(void)
{
    char text[40] = {0};
    snprintf(text, sizeof(text), "G91\n G1 Z10 F600\n G90 \n M400\n ");
    SendGcode(text);
}

static void EndZMaxTestWait(lv_timer_t *timer)
{
    (void)timer;
    if (isZMaxTestOn) {
        CancelMsgbox();
        CmdSetHeaterTemp(0, 1);
    }
    isZMaxTestOn = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c:1187", "z_max_adjust timeout.");
}

static void StartZMaxTest(void)
{
    char text[1000] = {0};
    if (deviceModel == 1015 || deviceModel == 1014) {
        SendGcode("BED_MANUAL_CAL\n");
        ShowMsgbox("等待Z Max测试结束(约6分钟）", NULL, 420000, lv_scr_act());
        lv_timer_t *timer = lv_timer_create(EndZMaxTestWait, 420000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        isZMaxTestOn = 1;
    } else {
        if (deviceModel == 1017) {
            snprintf(text, sizeof(text), "G1 X170 Y170 Z199 F6000\n M400\n");
        } else {
            snprintf(text, sizeof(text), "G1 X170 Y170 Z299 F6000\n M400\n");
        }
        SendGcode(text);
        CmdSetHeaterTemp(0, 1);
    }
}

void HotBedManualAdjustDone(bool done)
{
    if (done && isZMaxTestOn) {
        isZMaxTestOn = 0;
        CancelMsgbox();
        CmdSetHeaterTemp(0, 1);
    }
}
