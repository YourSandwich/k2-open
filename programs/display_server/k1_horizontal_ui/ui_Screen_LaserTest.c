/* k1_horizontal_ui/ui_Screen_LaserTest.c of display-server 1.1.8.0 (0x89a78-0x8bea4). GPLv3. */
#include "ui_Screen_LaserTest.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui_Screen_MachineTest.h"
#include "ui_Screen_Widgets.h"

static char *startText = "开始";
static char *step1Text = "步骤1";
static char *step2Text = "步骤2";
static char *nextText = "下一步";
static char *previousText = "上一步";
static char *bedText = "热床:";
static char *nozzleText = "喷嘴:";
static char *calibrateText __attribute__((unused)) = "标定";
static char *backText = "返回";
static char *laserText = "激光开关";
static lv_obj_t *panelPage;
static lv_obj_t *imageStep1;
static lv_obj_t *buttonStart1;
static lv_obj_t *labelStart1;
static lv_obj_t *panelHeight;
static lv_obj_t *panelOffset;
static lv_obj_t *buttonNext;
static lv_obj_t *labelNext;
static lv_obj_t *imageStep2;
static lv_obj_t *buttonStart2;
static lv_obj_t *labelStart2;
static void *unused1[2] __attribute__((unused));
static lv_obj_t *buttonPrevious;
static lv_obj_t *labelPrevious;
static lv_obj_t *labelStep;
static lv_obj_t *labelNozzle;
static lv_obj_t *labelBed;
static lv_obj_t *labelNozzleTemp;
static lv_obj_t *labelBedTemp;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *buttonLaser;
static lv_obj_t *labelLaser;
static lv_obj_t *labelHeight;
static lv_obj_t *labelOffset;
static lv_timer_t *timerPicture;
static bool isLaserOn;
static char picturePath[512];
static bool isPictureNew;

static void ShowNewPicture(lv_timer_t *timer)
{
    (void)timer;
    if (isPictureNew) {
        isPictureNew = 0;
        if (panelPage != NULL) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:59", "set IR image %s\n", picturePath);
            if (strstr(picturePath, "LaserIrImage2") != NULL) {
                lv_img_set_src(imageStep2, picturePath);
            } else {
                lv_img_set_src(imageStep1, picturePath);
            }
        }
    }
}

void LaserTestShowTemp(int nozzle, int bed)
{
    if (panelPage == NULL) {
        return;
    }
    lv_label_set_text_fmt(labelNozzleTemp, "%d°C", nozzle);
    lv_label_set_text_fmt(labelBedTemp, "%d°C", bed);
}

void LaserTestSetHeightPicture(const char *path)
{
    char text[256] __attribute__((unused)) = {0};
    snprintf(picturePath, 512, "%s:%s", "S", path);
    isPictureNew = 1;
}

void LaserTestSetPicture(const char *path)
{
    char text[256] __attribute__((unused)) = {0};
    snprintf(picturePath, 512, "%s:%s", "S", path);
    isPictureNew = 1;
}

void LaserTestShowHeight(const char *text)
{
    char text2[64] = {0};
    if (panelPage != NULL) {
        snprintf(text2, sizeof(text2), "%s", text);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:105", "set laser calibration %s\n", text2);
        if (strncmp(text2, "OK", 2) == 0) {
            lv_label_set_text(labelHeight, "OK");
            lv_obj_align_to(labelHeight, panelHeight, LV_ALIGN_CENTER, 0, 20);
            lv_obj_set_style_bg_color(panelHeight, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_label_set_text(labelHeight, "NG");
            lv_obj_align_to(labelHeight, panelHeight, LV_ALIGN_CENTER, 0, 20);
            lv_obj_set_style_bg_color(panelHeight, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}

void LaserTestShowOffset(const char *text)
{
    char text2[64] = {0};
    if (panelPage != NULL) {
        snprintf(text2, sizeof(text2), "%s", text);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:122", "set laser xy calibration result %s\n", text2);
        if (strncmp(text2, "OK", 2) == 0) {
            lv_label_set_text(labelOffset, "OK");
            lv_obj_align_to(labelOffset, panelOffset, LV_ALIGN_CENTER, 0, 20);
            lv_obj_set_style_bg_color(panelOffset, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_label_set_text(labelOffset, "NG");
            lv_obj_align_to(labelOffset, panelOffset, LV_ALIGN_CENTER, 0, 20);
            lv_obj_set_style_bg_color(panelOffset, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}

static void SetLaserStep(int step)
{
    DisStartLaserTest(step);
}

void ui_event_openLaserTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 1, "a");
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_add_flag(imageStep1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(imageStep2, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(buttonNext, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(buttonPrevious, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(buttonStart1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(buttonStart2, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelStep, step2Text);
        lv_obj_add_flag(panelHeight, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_buttonPrevious(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_add_flag(imageStep2, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(imageStep1, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(buttonPrevious, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(buttonNext, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(buttonStart2, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(buttonStart1, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelStep, step1Text);
        lv_obj_clear_flag(panelHeight, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelOffset, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_buttonStart1(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.laserState == 0) {
            ShowMsgbox(textAILiDARNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:208", "laser test step 1 start\n");
        lv_label_set_text(labelHeight, " ");
        lv_obj_set_style_bg_color(panelHeight, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
        SetLaserStep(1);
    }
}

static void ui_event_buttonStart2(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.laserState == 0) {
            ShowMsgbox(textAILiDARNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:226", "laser test step 2 start\n");
        SetLaserStep(2);
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:236", "return\n");
        if (panelPage != NULL) {
            isLaserOn = 0;
            lv_timer_del(timerPicture);
            timerPicture = NULL;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:241", "laser test close laser\n");
            SetLaserStep(4);
            lv_obj_del_async(panelPage);
            panelPage = NULL;
        }
    }
}

static void ui_event_buttonLaser(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.laserState == 0) {
            ShowMsgbox(textAILiDARNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (!isLaserOn) {
            isLaserOn = 1;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:263", "laser test open laser\n");
            SetLaserStep(3);
            return;
        }
        isLaserOn = 0;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:267", "laser test close laser\n");
        SetLaserStep(4);
    }
}

void ui_laser_test_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserTest.c:276", "ui_laser_test_init\n");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "a");
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageStep1 = lv_img_create(panelPage);
    lv_obj_set_size(imageStep1, 800, 600);
    lv_obj_clear_flag(imageStep1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(imageStep1, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(imageStep1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(imageStep1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(imageStep1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageStep1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(imageStep1, lv_color_black(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(imageStep1, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(imageStep1, panelPage, LV_ALIGN_CENTER, 0, 0);
    imageStep2 = lv_img_create(panelPage);
    lv_obj_set_size(imageStep2, 800, 600);
    lv_obj_clear_flag(imageStep2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(imageStep2, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(imageStep2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(imageStep2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(imageStep2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageStep2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(imageStep2, lv_color_black(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(imageStep2, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(imageStep2, panelPage, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(imageStep2, LV_OBJ_FLAG_HIDDEN);
    buttonNext = lv_btn_create(panelPage);
    lv_obj_set_size(buttonNext, 130, 50);
    lv_obj_align_to(buttonNext, panelPage, LV_ALIGN_BOTTOM_RIGHT, -10, -40);
    lv_obj_add_flag(buttonNext, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonNext, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonNext, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonNext, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonNext, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelNext = CreateTestLabel(buttonNext, nextText, lv_font25.font, lv_color_white(), 9, buttonNext, 0, 0);
    buttonPrevious = lv_btn_create(panelPage);
    lv_obj_set_size(buttonPrevious, 130, 50);
    lv_obj_align_to(buttonPrevious, panelPage, LV_ALIGN_BOTTOM_LEFT, 10, -40);
    lv_obj_add_flag(buttonPrevious, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPrevious, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPrevious, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPrevious, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPrevious, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPrevious, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonPrevious, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonPrevious, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonPrevious, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonPrevious, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelPrevious = CreateTestLabel(buttonPrevious, previousText, lv_font25.font, lv_color_white(), 9, buttonPrevious,
                                    0, 0);
    lv_obj_add_flag(buttonPrevious, LV_OBJ_FLAG_HIDDEN);
    buttonStart1 = lv_btn_create(panelPage);
    lv_obj_set_size(buttonStart1, 130, 50);
    lv_obj_align_to(buttonStart1, panelPage, LV_ALIGN_BOTTOM_MID, 0, -40);
    lv_obj_add_flag(buttonStart1, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonStart1, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStart1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStart1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStart1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStart1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonStart1, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonStart1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonStart1, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonStart1, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelStart1 = CreateTestLabel(buttonStart1, startText, lv_font25.font, lv_color_white(), 9, buttonStart1, 0, 0);
    buttonStart2 = lv_btn_create(panelPage);
    lv_obj_set_size(buttonStart2, 130, 50);
    lv_obj_align_to(buttonStart2, panelPage, LV_ALIGN_BOTTOM_MID, 0, -40);
    lv_obj_add_flag(buttonStart2, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonStart2, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStart2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStart2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStart2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStart2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonStart2, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonStart2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonStart2, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonStart2, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelStart2 = CreateTestLabel(buttonStart2, startText, lv_font25.font, lv_color_white(), 9, buttonStart2, 0, 0);
    labelStep = CreateTestLabel(panelPage, step1Text, lv_font25.font, lv_color_white(), 5, panelPage, 0, -140);
    lv_obj_add_flag(buttonStart2, LV_OBJ_FLAG_HIDDEN);
    buttonBack = lv_btn_create(panelPage);
    lv_obj_set_size(buttonBack, 130, 50);
    lv_obj_align_to(buttonBack, panelPage, LV_ALIGN_LEFT_MID, 10, 95);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonBack, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonBack, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonBack, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelBack = CreateTestLabel(buttonBack, backText, lv_font25.font, lv_color_white(), 9, buttonBack, 0, 0);
    buttonLaser = lv_btn_create(panelPage);
    lv_obj_set_size(buttonLaser, 130, 50);
    lv_obj_align_to(buttonLaser, panelPage, LV_ALIGN_RIGHT_MID, -170, 95);
    lv_obj_add_flag(buttonLaser, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonLaser, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLaser, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLaser, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonLaser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonLaser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonLaser, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonLaser, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonLaser, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonLaser, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelLaser = CreateTestLabel(buttonLaser, laserText, lv_font25.font, lv_color_white(), 9, buttonLaser, 0, 0);
    lv_obj_add_event_cb(buttonNext, ui_event_buttonNext, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonPrevious, ui_event_buttonPrevious, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonStart1, ui_event_buttonStart1, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonStart2, ui_event_buttonStart2, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonLaser, ui_event_buttonLaser, LV_EVENT_CLICKED, NULL);
    labelNozzle = CreateTestLabel(panelPage, nozzleText, lv_font25.font, lv_color_white(), 5, panelPage, -200, -90);
    labelBed = CreateTestLabel(panelPage, bedText, lv_font25.font, lv_color_white(), 14, labelNozzle, 0, 10);
    labelNozzleTemp = CreateTestLabel(panelPage, "0°C", lv_font25.font, lv_color_hex(0x17CC5F), 20, labelNozzle, 15, 0);
    labelBedTemp = CreateTestLabel(panelPage, "0°C", lv_font25.font, lv_color_hex(0x3DE4AA), 20, labelBed, 15, 0);
    panelHeight = lv_obj_create(panelPage);
    lv_obj_set_size(panelHeight, 80, 80);
    lv_obj_clear_flag(panelHeight, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelHeight, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelHeight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelHeight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelHeight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelHeight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(panelHeight, buttonLaser, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
    labelHeight = CreateTestLabel(panelHeight, " ", lv_font28.font, lv_color_white(), 9, panelHeight, 0, 20);
    lv_obj_set_size(labelHeight, 80, 80);
    panelOffset = lv_obj_create(panelPage);
    lv_obj_set_size(panelOffset, 80, 80);
    lv_obj_clear_flag(panelOffset, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelOffset, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelOffset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelOffset, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelOffset, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelOffset, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(panelOffset, buttonLaser, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
    labelOffset = CreateTestLabel(panelOffset, " ", lv_font28.font, lv_color_white(), 9, panelOffset, 0, 20);
    lv_obj_set_size(labelOffset, 80, 80);
    lv_obj_add_flag(panelOffset, LV_OBJ_FLAG_HIDDEN);
    timerPicture = lv_timer_create(ShowNewPicture, 200, NULL);
    isPictureNew = 0;
}
