/* k1_horizontal_ui/ui_Screen_LaserPressureTest.c of display-server 1.1.8.0 (0x88d4c-0x89a78). GPLv3. */
#include "ui_Screen_LaserPressureTest.h"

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
static char *backText = "返回";
static char *goodText = "成功次数：";
static char *badText = "失败次数：";
static unsigned char isReady = 1;
static lv_obj_t *panelPage;
static lv_obj_t *buttonStart;
static lv_obj_t *labelStart;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *labelGood;
static lv_obj_t *labelBad;
static lv_obj_t *labelGoodCount;
static lv_obj_t *labelBadCount;
static lv_timer_t *timerTest;
static int goodCount;
static int badCount;

static void SetReady(unsigned char on)
{
    isReady = on;
}

static void SetLaserStep(int step)
{
    DisStartLaserTest(step);
}

void LaserPressureTestShowResult(const char *result)
{
    if (result == NULL) {
        return;
    }
    if (strncmp(result, "OK", 2) == 0) {
        goodCount++;
        lv_label_set_text_fmt(labelGoodCount, "%d", goodCount);
    } else if (strncmp(result, "NG", 2) == 0) {
        badCount++;
        lv_label_set_text_fmt(labelBadCount, "%d", badCount);
    } else if (strncmp(result, "END", 3) == 0) {
        SetReady(1);
    }
}

static void CloseTips(void)
{
    CloseSelftestMsgbox();
}

static void RunNextTest(lv_timer_t *timer)
{
    if (isReady != 0) {
        SetLaserStep(7);
        isReady = 0;
    }
    if (systemState.laserState == 0 || systemState.modelCamera == 0) {
        unsigned char language = GetLanguage();
        MsgboxAction actions[2] = {0};
        actions[0] = CloseTips;
        if (systemState.modelCamera == 0) {
            ShowSelftestMsgbox(textTips[language], "检测到摄像头断开", textOK_2[language], NULL, actions);
        } else {
            ShowSelftestMsgbox(textTips[language], "检测到激光雷达断开", textOK_2[language], NULL, actions);
        }
        SetLaserStep(6);
        lv_timer_pause(timer);
        lv_timer_del(timer);
        isReady = 1;
        timerTest = NULL;
    }
}

static void ui_event_buttonStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.laserState == 0) {
            ShowMsgbox(textAILiDARNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (timerTest == NULL) {
            timerTest = lv_timer_create(RunNextTest, 500, NULL);
        }
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserPressureTest.c:125", "return\n");
        SetLaserStep(6);
        if (panelPage != NULL) {
            if (timerTest != NULL) {
                lv_timer_pause(timerTest);
                lv_timer_del(timerTest);
                timerTest = NULL;
            }
            lv_obj_del_async(panelPage);
            panelPage = NULL;
            isReady = 1;
        }
    }
}

void ui_laser_flow_test_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_LaserPressureTest.c:144", "ui_laser_flow_test_init\n");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "a");
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStart = lv_btn_create(panelPage);
    lv_obj_set_size(buttonStart, 130, 50);
    lv_obj_align_to(buttonStart, panelPage, LV_ALIGN_BOTTOM_MID, 0, -50);
    lv_obj_add_flag(buttonStart, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonStart, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonStart, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonStart, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonStart, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelStart = CreateTestLabel(buttonStart, startText, lv_font25.font, lv_color_white(), 9, buttonStart, 0, 0);
    buttonBack = lv_btn_create(panelPage);
    lv_obj_set_size(buttonBack, 130, 50);
    lv_obj_align_to(buttonBack, panelPage, LV_ALIGN_TOP_LEFT, 20, 20);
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
    labelGood = CreateTestLabel(panelPage, goodText, lv_font25.font, lv_color_white(), 9, panelPage, -50, -40);
    labelGoodCount = CreateTestLabel(panelPage, "0", lv_font25.font, lv_color_white(), 20, labelGood, 20, 0);
    labelBad = CreateTestLabel(panelPage, badText, lv_font25.font, lv_color_white(), 14, labelGood, 0, 40);
    labelBadCount = CreateTestLabel(panelPage, "0", lv_font25.font, lv_color_white(), 20, labelBad, 20, 0);
    lv_obj_add_event_cb(buttonStart, ui_event_buttonStart, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, NULL);
}
