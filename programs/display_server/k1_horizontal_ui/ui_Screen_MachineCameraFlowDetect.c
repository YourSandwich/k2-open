/* k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c of display-server 1.1.8.0 (0x97290-0x9bdc8). GPLv3. */
#include "ui_Screen_MachineCameraFlowDetect.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "logc.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "ui_Screen_MachineTest.h"

static lv_obj_t *panelPage;
static lv_obj_t *tabview;
static lv_obj_t *unused1;
static lv_obj_t *panelBar;
static lv_obj_t *unused2;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonPass;
static lv_obj_t *labelPass;
static lv_obj_t *buttonFail;
static lv_obj_t *labelFail;
static lv_obj_t *labelLast;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *buttonFlowTab;
static lv_obj_t *unused3;
static lv_obj_t *panelLine;
static lv_obj_t *panelContent;
static lv_obj_t *panelNozzle;
static lv_obj_t *labelNozzleTitle;
static lv_obj_t *labelNozzleHint;
static lv_obj_t *buttonNozzleStart;
static lv_obj_t *labelNozzleStart;
static lv_obj_t *labelNozzleResult;
static lv_obj_t *labelNozzleCount[2];
static lv_obj_t *panelCavity;
static lv_obj_t *labelCavityTitle;
static lv_obj_t *labelCavityHint;
static lv_obj_t *buttonCavityStart;
static lv_obj_t *labelCavityStart;
static lv_obj_t *labelCavityResult;
static lv_obj_t *labelCavityCount[2];
static lv_obj_t *unused4;
static lv_obj_t *unused5;
static lv_obj_t *unused6;
static lv_obj_t *unused7;
static lv_obj_t *labelFlow1;
static lv_obj_t *labelFlow2;
static lv_obj_t *labelFlow3;
static lv_obj_t *labelFlow4;
static lv_obj_t *labelFlow5;
static lv_obj_t *labelFlowResult;
static bool isNozzleTestOn;
static unsigned char nozzlePassed;
static unsigned char nozzleFailed;
static unsigned char nozzleTries;
static bool isCavityTestOn;
static unsigned char cavityPassed;
static unsigned char testsDone;
static unsigned char testsPassed;
static int lineWidth[2];
static double flowValues[5];
lv_timer_t *timerNozzle;
lv_timer_t *timerCavity;

static void ui_event_buttonPass(lv_event_t *e);
static void ui_event_buttonFail(lv_event_t *e);
static void ForgetPage(void);
static void ReadLastState(void);
static void *TakeCavityPictures(void *arg);
static void FinishTest(void);

static bool IsFlowSteady(double *values, int count, double limit)
{
    double min = *values;
    double max = *values;
    for (int i = 1; i < count; i++) {
        if (min > values[i]) {
            min = values[i];
        }
        if (max < values[i]) {
            max = values[i];
        }
        if (values[i] == -1.0) {
            return 0;
        }
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:125", "--minVal : %f, maxVal : %f\n", min, max);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:126", "flow test (maxVal - minVal) : %f\n",
             fabs(max - min));
    if (limit >= fabs(max - min)) {
        return 1;
    }
    return 0;
}

void MachineCameraFlowDetectShowResult(int number, const char *result)
{
    if (panelPage == NULL || number > 5 || number < 0) {
        return;
    }
    if (number <= 4) {
        flowValues[number] = atof(result);
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:141",
             "----------camera flow test num %d, result %s", number, result);
    switch (number) {
    case 0:
        if (labelFlow1 != NULL) {
            lv_label_set_text_fmt(labelFlow1, "#E2E3E3 1: ##01be6c %s #", result);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:148",
                     "----------camera flow test result real text %s", lv_label_get_text(labelFlow1));
        }
        break;
    case 1:
        if (labelFlow2 != NULL) {
            lv_label_set_text_fmt(labelFlow2, "#E2E3E3 2: ##01be6c %s #", result);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:155",
                     "----------camera flow test result real text %s", lv_label_get_text(labelFlow2));
        }
        break;
    case 2:
        if (labelFlow3 != NULL) {
            lv_label_set_text_fmt(labelFlow3, "#E2E3E3 3: ##01be6c %s #", result);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:162",
                     "----------camera flow test result real text %s", lv_label_get_text(labelFlow3));
        }
        break;
    case 3:
        if (labelFlow4 != NULL) {
            lv_label_set_text_fmt(labelFlow4, "#E2E3E3 4: ##01be6c %s #", result);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:169",
                     "----------camera flow test result real text %s", lv_label_get_text(labelFlow4));
        }
        break;
    case 4:
        if (labelFlow5 != NULL) {
            lv_label_set_text_fmt(labelFlow5, "#E2E3E3 5: ##01be6c %s #", result);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:176",
                     "----------camera flow test result real text %s", lv_label_get_text(labelFlow5));
        }
        if (IsFlowSteady(flowValues, 5, 0.008)) {
            if (labelFlowResult != NULL) {
                lv_label_set_text(labelFlowResult, "#FFFFFF 结果: ##17CC5F 成功#");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:182",
                         "----------camera flow test result label real text %s", lv_label_get_text(labelFlowResult));
            }
        } else if (labelFlowResult != NULL) {
            lv_label_set_text(labelFlowResult, "#FFFFFF 结果: ##17CC5F 失败#");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:189",
                     "----------camera flow test result label real text %s", lv_label_get_text(labelFlowResult));
        }
        if (buttonPass != NULL) {
            lv_obj_clear_state(buttonPass, LV_STATE_DISABLED);
        }
        if (buttonFail != NULL) {
            lv_obj_clear_state(buttonFail, LV_STATE_DISABLED);
        }
        break;
    }
}

static int RunCommand(const char *command)
{
    char cmd[256] = {0};
    char output[512] = {0};
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", command);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:213", "nozzle cam %s fail !!\n", cmd);
        return -1;
    }
    return 0;
}

static void TakeNozzlePicture(int number)
{
    char cmd[256] = {0};
    char output[512] = {0};
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "ai_capture 1");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:228", "ai capture cmd fail, count %d !!",
                 nozzleFailed);
        nozzleFailed++;
    } else if (strstr(output, "flag = 0") != NULL) {
        nozzlePassed++;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:233",
                 "ai capture get img success recount=%d\n", nozzlePassed);
    } else {
        nozzleFailed++;
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:237", "ai capture return error, count %d !!",
                 nozzleFailed);
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:239", "ai capture buff : %s", output);
    if (number == 10) {
        testsDone |= 1;
        isNozzleTestOn = 0;
        if (nozzlePassed > 8) {
            if (labelNozzleResult != NULL) {
                lv_label_set_text(labelNozzleResult, "结果: #17CC5F 通过#");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:248",
                         "----------camera result label real text %s", lv_label_get_text(labelNozzleResult));
            }
            testsPassed |= 1;
        } else {
            if (labelNozzleResult != NULL) {
                lv_label_set_text(labelNozzleResult, "结果: #FF1030 不通过#");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:256",
                         "----------camera result label real text %s", lv_label_get_text(labelNozzleResult));
            }
            testsPassed &= 0xfffffffe;
        }
        if (!isNozzleTestOn && !isCavityTestOn && buttonBack != NULL) {
            lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
        }
        if (buttonNozzleStart != NULL) {
            lv_obj_clear_state(buttonNozzleStart, LV_STATE_DISABLED);
        }
        if (labelNozzleCount[0] != NULL) {
            lv_label_set_text_fmt(labelNozzleCount[0], "#83868B 成功次数: %d #", nozzlePassed);
            lv_obj_clear_flag(labelNozzleCount[0], LV_OBJ_FLAG_HIDDEN);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:273",
                     "----------camera result count success real text %s", lv_label_get_text(labelNozzleCount[0]));
        }
        if (labelNozzleCount[1] != NULL) {
            lv_label_set_text_fmt(labelNozzleCount[1], "#83868B 失败次数: %d #", nozzleFailed);
            lv_obj_clear_flag(labelNozzleCount[1], LV_OBJ_FLAG_HIDDEN);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:279",
                     "----------camera result count success real text %s", lv_label_get_text(labelNozzleCount[1]));
        }
        if (labelNozzleHint != NULL) {
            lv_obj_add_flag(labelNozzleHint, LV_OBJ_FLAG_HIDDEN);
        }
        nozzlePassed = 0;
        RunCommand("nozzle_cam_power.sh off");
        char cmd2[128] = {0};
        snprintf(cmd2, sizeof(cmd2), "rm -rf %s/%s/*", FileManagerGetAiImagePath(), "flowdetect_img");
        char output2[512] = {0};
        if (!SystemCmdGetOutput(cmd2, output2, sizeof(output2))) {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:291", "system fail! res = %s\n", output2);
        }
        FinishTest();
    }
}

static void StartNozzleTest(void)
{
    if (systemState.nozzleCamera != 0) {
        testsDone |= 1;
        if (labelNozzleHint != NULL) {
            lv_label_set_text(labelNozzleHint, "喷头摄像头不受控制");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:308",
                     "----------camera test prompt real text %s", lv_label_get_text(labelNozzleHint));
            lv_obj_clear_flag(labelNozzleHint, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelNozzleResult != NULL) {
            lv_label_set_text(labelNozzleResult, "结果:#FF1030 不通过#");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:314",
                     "----------CameraTestPro camera result label real text %s", lv_label_get_text(labelNozzleResult));
        }
        testsPassed &= 0xfffffffe;
        FinishTest();
        return;
    }
    isNozzleTestOn = 1;
    nozzlePassed = 0;
    nozzleFailed = 0;
    nozzleTries = 0;
    testsDone &= 0xfffffffe;
    RunCommand("nozzle_cam_power.sh on");
    if (labelNozzleResult != NULL) {
        lv_label_set_text(labelNozzleResult, "结果:");
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:332",
                 "----------CameraTestPro camera result label real text %s", lv_label_get_text(labelNozzleResult));
    }
    if (labelNozzleCount[0] != NULL) {
        lv_obj_add_flag(labelNozzleCount[0], LV_OBJ_FLAG_HIDDEN);
    }
    if (labelNozzleCount[1] != NULL) {
        lv_obj_add_flag(labelNozzleCount[1], LV_OBJ_FLAG_HIDDEN);
    }
    if (labelNozzleHint != NULL) {
        lv_label_set_text(labelNozzleHint, "喷头摄像头拍照测试中...");
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:339",
                 "----------camera test prompt real text %s", lv_label_get_text(labelNozzleHint));
        lv_obj_clear_flag(labelNozzleHint, LV_OBJ_FLAG_HIDDEN);
    }
    if (buttonBack != NULL) {
        lv_obj_add_state(buttonBack, LV_STATE_DISABLED);
    }
    if (buttonNozzleStart != NULL) {
        lv_obj_add_state(buttonNozzleStart, LV_STATE_DISABLED);
    }
    lv_timer_pause(timerNozzle);
    lv_timer_set_period(timerNozzle, 2000);
    lv_timer_reset(timerNozzle);
    lv_timer_resume(timerNozzle);
}

static void ShowNozzleTest(lv_timer_t *timer)
{
    (void)timer;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:359", "-------photo test flag %d, num %d",
             isNozzleTestOn, nozzleTries);
    if (nozzleTries++ > 9) {
        lv_timer_pause(timerNozzle);
        nozzleTries = 0;
        return;
    }
    if (nozzleTries == 5 && systemState.nozzleCamera == 0) {
        isNozzleTestOn = 0;
        if (!isNozzleTestOn && !isCavityTestOn && buttonBack != NULL) {
            lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
        }
        if (buttonNozzleStart != NULL) {
            lv_obj_clear_state(buttonNozzleStart, LV_STATE_DISABLED);
        }
        if (labelNozzleHint != NULL) {
            lv_label_set_text(labelNozzleHint, "喷嘴摄像头不在线");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:383",
                     "----------camera not exist test prompt real text %s", lv_label_get_text(labelNozzleHint));
        }
        lv_timer_pause(timerNozzle);
        nozzleTries = 0;
        if (labelNozzleResult != NULL) {
            lv_label_set_text(labelNozzleResult, "结果: #FF1030 不通过#");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:390",
                     "----------camera state not exist reslut real text %s", lv_label_get_text(labelNozzleResult));
        }
        testsDone |= 1;
        testsPassed &= 0xfffffffe;
        FinishTest();
        RunCommand("nozzle_cam_power.sh off");
        return;
    }
    TakeNozzlePicture(nozzleTries);
}

static void SetAiDetect(int step)
{
    DisStartAiDetectTest(step);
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

static lv_obj_t *CreateTab(lv_obj_t *parent, lv_coord_t width, const lv_obj_t *previous)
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
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT,
                                 LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_USER_1);
    return button;
}

void ui_event_openCameraTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 1, "a");
    }
}

static void ShowCavityTest(lv_timer_t *timer)
{
    (void)timer;
    if (!isCavityTestOn) {
        testsDone |= 2;
        if (cavityPassed > 1) {
            if (labelCavityResult != NULL) {
                lv_label_set_text(labelCavityResult, "结果: #17CC5F 通过#");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:473",
                         "----------CameraTestPro camera result label real text %s",
                         lv_label_get_text(labelCavityResult));
            }
            testsPassed |= 2;
        } else {
            if (labelCavityResult != NULL) {
                lv_label_set_text(labelCavityResult, "结果:#FF1030 不通过#");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:483",
                         "----------CameraTestPro camera result label real text %s",
                         lv_label_get_text(labelCavityResult));
            }
            testsPassed &= 0xfffffffd;
        }
        if (labelCavityCount[0] != NULL) {
            lv_label_set_text_fmt(labelCavityCount[0], "#83868B 成功次数: %d #", cavityPassed);
            lv_obj_clear_flag(labelCavityCount[0], LV_OBJ_FLAG_HIDDEN);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:493",
                     "----------camera result count success real text %s", lv_label_get_text(labelCavityCount[0]));
        }
        if (labelCavityCount[1] != NULL) {
            lv_label_set_text_fmt(labelCavityCount[1], "#83868B 失败次数: %d #", 3 - cavityPassed);
            lv_obj_clear_flag(labelCavityCount[1], LV_OBJ_FLAG_HIDDEN);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:500",
                     "----------camera result count success real text %s", lv_label_get_text(labelCavityCount[1]));
        }
        if (labelCavityHint != NULL) {
            lv_obj_add_flag(labelCavityHint, LV_OBJ_FLAG_HIDDEN);
        }
        if (!isNozzleTestOn && !isCavityTestOn && buttonBack != NULL) {
            lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
        }
        if (buttonCavityStart != NULL) {
            lv_obj_clear_state(buttonCavityStart, LV_STATE_DISABLED);
        }
        lv_timer_pause(timerCavity);
        FinishTest();
    }
}

static void ui_event_buttonCavityStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.modelCamera == 0) {
            if (labelCavityHint != NULL) {
                lv_label_set_text(labelCavityHint, "腔体摄像头未开启");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:535",
                         "----------camera test prompt real text %s", lv_label_get_text(labelCavityHint));
                lv_obj_clear_flag(labelCavityHint, LV_OBJ_FLAG_HIDDEN);
            }
            if (labelCavityResult != NULL) {
                lv_label_set_text(labelCavityResult, "结果:#FF1030 不通过#");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:543",
                         "----------CameraTestPro camera result label real text %s",
                         lv_label_get_text(labelCavityResult));
            }
            testsDone |= 2;
            testsPassed &= 0xfffffffd;
            FinishTest();
            return;
        }
        cavityPassed = 0;
        pthread_t thread;
        if (pthread_create(&thread, NULL, TakeCavityPictures, &cavityPassed) != 0) {
            if (labelCavityHint != NULL) {
                lv_label_set_text(labelCavityHint, "腔体摄像头抓拍线程启动失败");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:562",
                         "----------camera test prompt real text %s", lv_label_get_text(labelCavityHint));
                lv_obj_clear_flag(labelCavityHint, LV_OBJ_FLAG_HIDDEN);
            }
            if (labelCavityResult != NULL) {
                lv_label_set_text(labelCavityResult, "结果:#FF1030 失败#");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:570",
                         "----------CameraTestPro camera result label real text %s",
                         lv_label_get_text(labelCavityResult));
            }
            testsDone |= 2;
            testsPassed &= 0xfffffffd;
            FinishTest();
            return;
        }
        isCavityTestOn = 1;
        testsDone &= 0xfffffffd;
        if (labelCavityResult != NULL) {
            lv_label_set_text(labelCavityResult, "结果:");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:587",
                     "----------CameraTestPro camera result label real text %s", lv_label_get_text(labelCavityResult));
        }
        if (labelCavityCount[0] != NULL) {
            lv_obj_add_flag(labelCavityCount[0], LV_OBJ_FLAG_HIDDEN);
        }
        if (labelCavityCount[1] != NULL) {
            lv_obj_add_flag(labelCavityCount[1], LV_OBJ_FLAG_HIDDEN);
        }
        if (labelCavityHint != NULL) {
            lv_label_set_text(labelCavityHint, "腔体摄像头拍照测试中...");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:599",
                     "----------camera test prompt real text %s", lv_label_get_text(labelCavityHint));
            lv_obj_clear_flag(labelCavityHint, LV_OBJ_FLAG_HIDDEN);
        }
        if (buttonBack != NULL) {
            lv_obj_add_state(buttonBack, LV_STATE_DISABLED);
        }
        if (buttonCavityStart != NULL) {
            lv_obj_add_state(buttonCavityStart, LV_STATE_DISABLED);
        }
        lv_timer_pause(timerCavity);
        lv_timer_set_period(timerCavity, 1000);
        lv_timer_reset(timerCavity);
        lv_timer_resume(timerCavity);
    }
}

static void ui_event_buttonNozzleStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED: {
        unsigned short number = (uintptr_t)lv_event_get_user_data(e);
        if (number == '0') {
            StartNozzleTest();
            break;
        }
        break;
    }
    default:
        break;
    }
}

static void ui_event_buttonTab(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    switch (code) {
    case LV_EVENT_CLICKED: {
        unsigned short which = (int)lv_event_get_user_data(e);
        lv_obj_add_state(target, LV_STATE_USER_1);
        signed char tab __attribute__((unused)) = which - '0';
        if (which != '0') {
            break;
        }
        lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_tabview_set_act(tabview, 0, LV_ANIM_OFF);
        break;
    }
    default:
        break;
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    char text[256] __attribute__((unused)) = {0};
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:699", "return\n");
        if (panelPage != NULL) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:701", "camera test close laser\n");
            SetAiDetect(0);
            lv_timer_pause(timerNozzle);
            lv_timer_pause(timerCavity);
            lv_obj_del(panelPage);
            panelPage = NULL;
            ForgetPage();
            RunCommand("nozzle_cam_power.sh off");
        }
    }
}

void ui_camera_flow_test_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:715", "ui_camera_flow_test_init\n");
    testsDone = 0;
    testsPassed = 0;
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBar = lv_obj_create(panelPage);
    lv_obj_set_size(panelBar, 800, 59);
    lv_obj_set_pos(panelBar, 0, 11);
    lv_obj_add_flag(panelBar, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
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
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:794", "----------camera flow pass btn text %s",
             textTestPassed);
    labelPass = CreateTestLabel(buttonPass, textTestPassed, lv_font25.font, lv_color_white(), 9, buttonPass, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:797",
             "----------camera flow pass btn result text %s", lv_label_get_text(labelPass));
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
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:812", "----------camera flow pass btn text %s",
             textTestFailed);
    labelFail = CreateTestLabel(buttonFail, textTestFailed, lv_font25.font, lv_color_white(), 9, buttonFail, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:815",
             "----------camera flow fail btn result text %s", lv_label_get_text(labelFail));
    lv_obj_add_state(buttonFail, LV_STATE_DISABLED);
    lv_obj_add_state(buttonPass, LV_STATE_DISABLED);
    lv_obj_add_flag(buttonPass, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(buttonFail, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(buttonPass, ui_event_buttonPass, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFail, ui_event_buttonFail, LV_EVENT_ALL, NULL);
    buttonTab = CreateTab(panelBar, 180, buttonBack);
    labelTab = CreateLabelAt(buttonTab, "摄像头检测", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0,
                             0);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:831",
             "----------camera detect btn result text %s", lv_label_get_text(labelTab));
    lineWidth[0] = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonBack);
    buttonFlowTab = CreateTab(panelBar, 150, buttonTab);
    lineWidth[1] = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonFlowTab) - lv_obj_get_width(buttonBack);
    panelLine = lv_obj_create(panelBar);
    lv_obj_set_size(panelLine, lineWidth[0], 2);
    lv_obj_set_pos(panelLine, 796 - lineWidth[0] + 2, 57);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLast, -23);
    panelContent = lv_obj_create(panelPage);
    lv_obj_set_width(panelContent, 800);
    lv_obj_set_height(panelContent, 410);
    lv_obj_set_align(panelContent, LV_ALIGN_BOTTOM_MID);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNozzle = lv_obj_create(panelContent);
    lv_obj_set_width(panelNozzle, 400);
    lv_obj_set_height(panelNozzle, 400);
    lv_obj_set_align(panelNozzle, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(panelNozzle, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(panelNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelNozzle, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNozzle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNozzle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzle, LV_BORDER_SIDE_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzleTitle = CreateLabelAt(panelNozzle, "喷头摄像头测试", lv_font28.font, lv_color_white(), LV_ALIGN_TOP_MID,
                                     panelNozzle, 0, 122);
    lv_obj_set_x(labelNozzleTitle, 20);
    lv_obj_set_y(labelNozzleTitle, 22);
    lv_obj_set_align(labelNozzleTitle, LV_ALIGN_TOP_LEFT);
    lv_obj_set_style_text_align(labelNozzleTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelNozzleTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzleHint = CreateLabelAt(panelNozzle, "请开启喷头摄像头拍照测试", lv_font25.font, lv_color_white(),
                                    LV_ALIGN_TOP_MID, panelNozzle, 0, 122);
    lv_obj_set_x(labelNozzleHint, 0);
    lv_obj_set_y(labelNozzleHint, 122);
    lv_obj_set_align(labelNozzleHint, LV_ALIGN_TOP_MID);
    lv_obj_set_style_text_align(labelNozzleHint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (unsigned int i = 0; i < sizeof(labelNozzleCount) / sizeof(labelNozzleCount[0]); i++) {
        labelNozzleCount[i] = CreateLabelAt(panelNozzle, "成功次数: 10", lv_font25.font, lv_color_white(),
                                            LV_ALIGN_TOP_LEFT, panelNozzle, 150, i * 45 + 98);
        lv_obj_add_flag(labelNozzleCount[i], LV_OBJ_FLAG_HIDDEN);
        lv_label_set_recolor(labelNozzleCount[i], 1);
        lv_obj_set_x(labelNozzleCount[i], 150);
        lv_obj_set_y(labelNozzleCount[i], i * 45 + 98);
        lv_obj_set_align(labelNozzleCount[i], LV_ALIGN_TOP_LEFT);
        lv_obj_set_style_text_align(labelNozzleCount[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    buttonNozzleStart = lv_btn_create(panelNozzle);
    lv_obj_set_size(buttonNozzleStart, 150, 50);
    lv_obj_align_to(buttonNozzleStart, panelNozzle, LV_ALIGN_BOTTOM_MID, 0, -22);
    lv_obj_add_flag(buttonNozzleStart, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonNozzleStart, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonNozzleStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonNozzleStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonNozzleStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonNozzleStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonNozzleStart, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonNozzleStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonNozzleStart, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonNozzleStart, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelNozzleStart = CreateLabelAt(buttonNozzleStart, "开始测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                                     buttonNozzleStart, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:939",
             "----------camera test start btn real text %s", lv_label_get_text(labelNozzleStart));
    labelNozzleResult = CreateLabelAt(panelNozzle, "结果:", lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID,
                                      panelNozzle, -20, 206);
    lv_obj_set_size(labelNozzleResult, 200, 80);
    lv_obj_set_style_text_align(labelNozzleResult, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelNozzleResult, 1);
    lv_obj_set_x(labelNozzleResult, 150);
    lv_obj_set_y(labelNozzleResult, 206);
    lv_obj_set_align(labelNozzleResult, LV_ALIGN_TOP_LEFT);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:950",
             "----------camera test result label real text %s", lv_label_get_text(labelNozzleResult));
    if (deviceModel == 1015) {
        lv_obj_add_flag(panelNozzle, LV_OBJ_FLAG_HIDDEN);
    }
    panelCavity = lv_obj_create(panelContent);
    lv_obj_set_width(panelCavity, 400);
    lv_obj_set_height(panelCavity, 400);
    if (deviceModel == 1015) {
        lv_obj_set_align(panelCavity, LV_ALIGN_TOP_MID);
    } else {
        lv_obj_set_align(panelCavity, LV_ALIGN_RIGHT_MID);
    }
    lv_obj_add_flag(panelCavity, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(panelCavity, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelCavity, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCavity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelCavity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCavity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelCavity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelCavity, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelCavity, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelCavity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (deviceModel != 1015) {
        lv_obj_set_style_border_side(panelCavity, LV_BORDER_SIDE_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    labelCavityTitle = CreateLabelAt(panelCavity, "腔体摄像头测试", lv_font28.font, lv_color_white(), LV_ALIGN_TOP_MID,
                                     panelCavity, 0, 122);
    lv_obj_set_x(labelCavityTitle, 20);
    lv_obj_set_y(labelCavityTitle, 22);
    if (deviceModel == 1015) {
        lv_obj_set_align(labelCavityTitle, LV_ALIGN_TOP_MID);
    } else {
        lv_obj_set_align(labelCavityTitle, LV_ALIGN_TOP_LEFT);
    }
    lv_obj_set_style_text_align(labelCavityTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelCavityTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCavityTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCavityHint = CreateLabelAt(panelCavity, "请开启腔体摄像头拍照测试", lv_font25.font, lv_color_white(),
                                    LV_ALIGN_TOP_MID, panelCavity, 0, 122);
    lv_obj_set_x(labelCavityHint, 0);
    lv_obj_set_y(labelCavityHint, 122);
    lv_obj_set_align(labelCavityHint, LV_ALIGN_TOP_MID);
    lv_obj_set_style_text_align(labelCavityHint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (unsigned int i = 0; i < sizeof(labelCavityCount) / sizeof(labelCavityCount[0]); i++) {
        labelCavityCount[i] = CreateLabelAt(panelCavity, "成功次数: 10", lv_font25.font, lv_color_white(),
                                            LV_ALIGN_TOP_LEFT, panelCavity, 150, i * 45 + 98);
        lv_obj_add_flag(labelCavityCount[i], LV_OBJ_FLAG_HIDDEN);
        lv_label_set_recolor(labelCavityCount[i], 1);
        lv_obj_set_x(labelCavityCount[i], 150);
        lv_obj_set_y(labelCavityCount[i], i * 45 + 98);
        lv_obj_set_align(labelCavityCount[i], LV_ALIGN_TOP_LEFT);
        lv_obj_set_style_text_align(labelCavityCount[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    buttonCavityStart = lv_btn_create(panelCavity);
    lv_obj_set_size(buttonCavityStart, 150, 50);
    if (deviceModel == 1015) {
        lv_obj_align_to(buttonCavityStart, panelCavity, LV_ALIGN_BOTTOM_MID, 0, -75);
    } else {
        lv_obj_align_to(buttonCavityStart, panelCavity, LV_ALIGN_BOTTOM_MID, 0, -22);
    }
    lv_obj_add_flag(buttonCavityStart, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonCavityStart, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonCavityStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCavityStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonCavityStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonCavityStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonCavityStart, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonCavityStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonCavityStart, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonCavityStart, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelCavityStart = CreateLabelAt(buttonCavityStart, "开始测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                                     buttonCavityStart, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:1049",
             "----------camera test start btn real text %s", lv_label_get_text(labelCavityStart));
    labelCavityResult = CreateLabelAt(panelCavity, "结果:", lv_font25.font, lv_color_white(), LV_ALIGN_TOP_LEFT,
                                      panelCavity, 150, 206);
    lv_obj_set_size(labelCavityResult, 200, 80);
    lv_obj_set_style_text_align(labelCavityResult, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelCavityResult, 1);
    lv_obj_set_x(labelCavityResult, 150);
    lv_obj_set_y(labelCavityResult, 206);
    lv_obj_set_align(labelCavityResult, LV_ALIGN_TOP_LEFT);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:1060",
             "----------camera test result label real text %s", lv_label_get_text(labelCavityResult));
    lv_obj_add_event_cb(buttonCavityStart, ui_event_buttonCavityStart, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonTab, ui_event_buttonTab, LV_EVENT_CLICKED, (void *)48);
    lv_obj_add_event_cb(buttonNozzleStart, ui_event_buttonNozzleStart, LV_EVENT_CLICKED, (void *)48);
    if (timerNozzle == NULL) {
        timerNozzle = lv_timer_create(ShowNozzleTest, 1000, NULL);
    }
    lv_timer_pause(timerNozzle);
    if (timerCavity == NULL) {
        timerCavity = lv_timer_create(ShowCavityTest, 1000, NULL);
    }
    lv_timer_pause(timerCavity);
    ReadLastState();
    if (systemState.nozzleCamera != 0) {
        RunCommand("nozzle_cam_power.sh off");
    }
}

static void ui_event_buttonPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_CAMERAS, TEST_PASSED);
        SaveTestResult(TEST_CAMERAS, TEST_PASSED);
    }
}

static void ui_event_buttonFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_CAMERAS, TEST_FAILED);
        SaveTestResult(TEST_CAMERAS, TEST_FAILED);
    }
}

static void ForgetPage(void)
{
    panelPage = NULL;
    tabview = NULL;
    unused1 = NULL;
    panelBar = NULL;
    unused2 = NULL;
    buttonBack = NULL;
    buttonPass = NULL;
    labelPass = NULL;
    buttonFail = NULL;
    labelFail = NULL;
    buttonFlowTab = NULL;
    unused3 = NULL;
    panelLine = NULL;
    labelLast = NULL;
    unused4 = NULL;
    panelContent = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    panelNozzle = NULL;
    labelNozzleTitle = NULL;
    labelNozzleHint = NULL;
    buttonNozzleStart = NULL;
    labelNozzleStart = NULL;
    labelNozzleResult = NULL;
    int count = 2;
    for (int i = 0; i < count; i++) {
        labelNozzleCount[i] = NULL;
    }
    panelCavity = NULL;
    labelCavityTitle = NULL;
    labelCavityHint = NULL;
    buttonCavityStart = NULL;
    labelCavityStart = NULL;
    labelCavityResult = NULL;
    count = 2;
    for (int i = 0; i < count; i++) {
        labelCavityCount[i] = NULL;
    }
    unused5 = NULL;
    unused6 = NULL;
    unused7 = NULL;
    labelFlow1 = NULL;
    labelFlow2 = NULL;
    labelFlow3 = NULL;
    labelFlow4 = NULL;
    labelFlow5 = NULL;
    labelFlowResult = NULL;
}

static void ShowLastState(TestResult state)
{
    if (panelPage == NULL || labelLast == NULL) {
        return;
    }
    if (state == TEST_PASSED) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#17CC5F %s#", "通过");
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
        struct json_object *cameraFlow = json_object_object_get(root, "CameraFlow");
        if (cameraFlow != NULL && json_object_is_type(cameraFlow, json_type_int)) {
            int state = json_object_get_int(cameraFlow);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}

static void *TakeCavityPictures(void *arg)
{
    unsigned char *passed = arg;
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "%s", "capture 0");
    char output[512] = {0};
    for (int i = 0; i <= 2; i++) {
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:1310",
                     "cavity camera capture cmd fail, res %s!!", output);
        } else if (output[0] == '0') {
            if (passed != NULL) {
                (*passed)++;
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:1316",
                     "cavity camera capture get img success recount=%s\n", output);
        } else {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c:1319",
                     "cavity camera capture return error, count %d !!", output);
        }
    }
    isCavityTestOn = 0;
    return NULL;
}

static void FinishTest(void)
{
    unsigned char wanted = 0;
    if (deviceModel == 1015) {
        wanted = 2;
    } else {
        wanted = 3;
    }
    if (wanted == (wanted & testsDone)) {
        if (wanted == (wanted & testsPassed)) {
            ShowTestResult(TEST_CAMERAS, TEST_PASSED);
            SaveTestResult(TEST_CAMERAS, TEST_PASSED);
        } else {
            ShowTestResult(TEST_CAMERAS, TEST_FAILED);
            SaveTestResult(TEST_CAMERAS, TEST_FAILED);
        }
        if (buttonBack != NULL) {
            lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
        }
    }
}
