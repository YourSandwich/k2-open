/* k1_horizontal_ui/ui_Screen_FactoryTest.c of display-server 1.1.8.0 (0x7d140-0x84810). GPLv3. */
#include "ui_Screen_FactoryTest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_Widgets.h"

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

enum {
    TEST_SCREEN,
    TEST_TOUCH,
    TEST_EEPROM,
    TEST_USB,
    TEST_MCUS,
    TEST_WIFI,
    TEST_ETHERNET,
    TEST_BEEPER,
    TEST_RS485,
    TEST_SYSTEM,
    TEST_COUNT
};
enum { RESULT_OPEN, RESULT_FAILED, RESULT_PASSED };
enum { TEXT_FAIL, TEXT_PASS, TEXT_AGAIN, TEXT_EMPTY };

typedef struct {
    char isPressed[5];
} Corners;

typedef struct {
    lv_canvas_t canvas;
    lv_draw_line_dsc_t line;
    lv_obj_t *cursor;
} TouchCanvas;

static void TouchCanvasConstructor(const lv_obj_class_t *class_p, lv_obj_t *obj);
static void TouchCanvasDestructor(const lv_obj_class_t *class_p, lv_obj_t *obj);
static void TouchCanvasEvent(const lv_obj_class_t *class_p, lv_event_t *e);

int results[TEST_COUNT] = {0};
static char *testTexts[25] = {"屏幕显示测试",
                              "触摸屏测试",
                              "EEPROM测试",
                              "USB接口测试",
                              "MCU通讯测试",
                              "WIFI测试",
                              "有线网口测试",
                              "蜂鸣器测试",
                              "RS485通讯测试",
                              "系统版本信息",
                              "亮度测试",
                              "风扇1",
                              "FAN",
                              "COOLFAN",
                              "LED",
                              "风扇2",
                              "热床加热",
                              "SET_PIN PIN=PA0 VALUE=",
                              "SET_PIN PIN=fan2 VALUE=",
                              "SET_PIN PIN=PB2 VALUE=",
                              "SET_PIN PIN=LED VALUE=",
                              "SET_PIN PIN=fan1 VALUE=",
                              "SET_PIN PIN=PB10 VALUE=",
                              "SET_PIN PIN=PC8 VALUE=",
                              "SET_PIN PIN=PC9 VALUE="};
static char *titleText = "工厂测试";
static char *autoText = "自动测试";
static char *buttonTexts[4] = {"失败", "通过", "重新测试", " "};
static char *playText = "播放";
static char *backText = "返回";
static char *clearText __attribute__((unused)) = "清除";
static char *filamentText __attribute__((unused)) = "断料检测";
static char *temperatureTexts[3] __attribute__((unused)) = {"热床温度", "腔体温度", "喷嘴温度"};
static char *noUdiskText = "未检测到U盘";
static char *capacityText = "容量";
static char *udiskText = "U盘已插入";
static char *stateTexts[2] __attribute__((unused)) = {"异常", "正常"};
static char *motorTexts[4] __attribute__((unused)) = {"X轴电机", "Y轴电机", "Z轴电机", "E轴电机"};
static char *loadCellText __attribute__((unused)) = "读取HX711";
static char *wifiRunningText = "WIFI检测中......";
static char *wifiTimeoutText = "WIFI检测超时,检测失败!";
static char *ethernetRunningText __attribute__((unused)) = "网口检测中......";
static char *ethernetFailText __attribute__((unused)) = "网口检测失败";
static char *ipText = "IP: ";
static char *speedText = "宽带模式: ";
static char *eepromRunningText = "EEPROM测试中......";
static char *eepromPassText = "EEPROM测试成功";
static char *eepromFailText = "EEPROM测试失败";
static char *systemTexts[6] = {"固件版本: ", "硬件版本: ", "设备型号: ", "DN号: ", "MAC: ", "存储空间: "};
static char *cameraTexts[2] = {"腔体摄像头不在线", "腔体摄像头在线"};
static char *boardTexts[2] = {"Belt版本:", "CFS版本:"};
static char *unknownBoardText = "未知";
static char *mcuTexts[3] = {"mcu0版本:", "noz0版本:", "extruder版本:"};
static char *unknownMcuText = "未知";
static lv_coord_t lastY = -32768;
lv_obj_t *ui_Screen_FactoryTest = NULL;
static lv_obj_t *labelTitle;
static lv_obj_t *labelAuto;
static lv_obj_t *switchAuto;
static lv_obj_t *buttonBack;
static void *unused1 __attribute__((unused));
static lv_obj_t *panelTests;
static lv_obj_t *panelTest[TEST_COUNT];
static lv_timer_t *timerNext;
static lv_obj_t *panelScreen;
static lv_obj_t *buttonScreenFail;
static lv_obj_t *buttonScreenPass;
static lv_obj_t *buttonScreenAgain;
static int screenStep;
static lv_obj_t *buttonScreenColor;
static lv_obj_t *panelTouch;
static lv_obj_t *buttonTouchFail;
static lv_obj_t *buttonCorner1;
static lv_obj_t *buttonCorner2;
static lv_obj_t *buttonCorner3;
static lv_obj_t *buttonCorner4;
static lv_obj_t *buttonCenter;
static lv_obj_t *labelTouch;
static lv_obj_t *buttonTouchPass;
static lv_obj_t *buttonTouchClear;
static lv_obj_t *panelEeprom;
static lv_obj_t *labelEeprom;
static lv_timer_t *timerEeprom;
static unsigned char eepromStep;
static void *unused2[13] __attribute__((unused));
static int isTempPageOpen;
static void *unused3[5] __attribute__((unused));
static lv_obj_t *labelBedTemp;
static lv_obj_t *labelBedUnit;
static lv_obj_t *labelChamberTemp;
static lv_obj_t *labelChamberUnit;
static lv_obj_t *panelUsb;
static lv_obj_t *labelUsb;
static lv_obj_t *buttonUsbFail;
static lv_obj_t *buttonUsbAgain;
static lv_obj_t *buttonUsbPass;
static lv_obj_t *labelUdisk;
static lv_obj_t *labelCamera;
static lv_obj_t *labelCapacity;
static lv_obj_t *labelCapacityName;
static lv_obj_t *panelMcus;
static lv_obj_t *labelMcus;
static lv_obj_t *buttonMcusFail;
static lv_obj_t *buttonMcusPass;
static lv_obj_t *labelMcuName[3];
static lv_obj_t *labelMcuVersion[3];
static void *unused4[8] __attribute__((unused));
static lv_obj_t *panelWifi;
static lv_obj_t *labelWifi;
static lv_timer_t *timerWifi;
static lv_obj_t *listNetworks;
static lv_timer_t *timerNetworks;
static lv_obj_t *panelEthernet;
static lv_obj_t *labelIp;
static lv_obj_t *labelSpeed;
static lv_timer_t *timerEthernet;
static lv_obj_t *buttonEthernetFail;
static lv_obj_t *buttonEthernetPass;
static lv_obj_t *panelBeeper;
static lv_obj_t *buttonBeeperFail;
static lv_obj_t *buttonBeeperPass;
static lv_obj_t *buttonBeeperPlay;
static lv_obj_t *panelRs485;
static lv_obj_t *labelRs485;
static lv_obj_t *labelBoardName[2];
static lv_obj_t *labelBoardVersion[2];
static lv_obj_t *buttonRs485Fail;
static lv_obj_t *buttonRs485Pass;
static lv_obj_t *buttonRs485Again;
static lv_obj_t *panelSystem;
static lv_obj_t *buttonSystemFail;
static lv_obj_t *buttonSystemPass;
static lv_obj_t *labelFirmware;
static lv_obj_t *labelHardware;
static lv_obj_t *labelModel;
static lv_obj_t *labelNumber;
static lv_obj_t *labelMac;
static lv_obj_t *labelStorage;
static uint32_t nextTick;
static int brightness;
static Corners corners;
static int wifiRounds;
static int networksRounds;
static int ethernetRounds;
static lv_coord_t lastX;
static lv_color_t drawBuffer[1536000];
static char boardVersions[2][256];

static const lv_obj_class_t touchCanvasClass = {
    .base_class = &lv_canvas_class,
    .constructor_cb = TouchCanvasConstructor,
    .destructor_cb = TouchCanvasDestructor,
    .event_cb = TouchCanvasEvent,
    .instance_size = sizeof(TouchCanvas),
};

static void ui_event_buttonReportBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        lv_obj_del(which);
        break;
    default:
        break;
    }
}

static void ShowReport(int station, int isPassed, struct json_object *uid, struct json_object *data, const char *name)
{
    (void)station;
    char number[100] = {0};
    if (name == NULL) {
        name = "";
    }
    struct json_object *root = json_object_from_file(FileManagerGetMachineProductionInfoPath());
    if (root != NULL) {
        struct json_object *productionSn = SystemCmdJsonGet(root, "productionSn", json_type_string);
        if (productionSn != NULL) {
            strcat(number, json_object_get_string(productionSn));
        }
        json_object_put(root);
    } else {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_FactoryTest.c:321", "no production info\n");
    }
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "ver", json_object_new_string(GetConfig().sysVersion));
    json_object_object_add(params, "dn", json_object_new_string(GetConfig().dn));
    json_object_object_add(params, "uid", uid);
    json_object_object_add(params, "ok", json_object_new_int(isPassed));
    json_object_object_add(params, "data", data);
    int flags = 28;
    const char *report = json_object_to_json_string_ext(params, flags);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:335", "reportStr; len = %d, str = %s", strlen(report),
             report);
    lv_obj_t *panel = lv_obj_create(lv_layer_top());
    lv_obj_set_align(panel, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panel, lv_obj_get_width(lv_layer_top()), lv_obj_get_height(lv_layer_top()));
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *qrcode = lv_qrcode_create(panel, lv_obj_get_height(lv_layer_top()), lv_color_hex(0xFFFFFF),
                                        lv_color_hex(0x000000));
    lv_obj_t *buttonBack = lv_btn_create(panel);
    lv_obj_align(buttonBack, LV_ALIGN_BOTTOM_RIGHT, -30, -30);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonReportBack, LV_EVENT_ALL, panel);
    lv_obj_t *labelBack = lv_label_create(buttonBack);
    lv_label_set_text(labelBack, "返回");
    lv_obj_set_style_text_font(labelBack, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelTest = lv_label_create(panel);
    lv_obj_align_to(labelTest, qrcode, LV_ALIGN_OUT_RIGHT_TOP, 30, 50);
    lv_label_set_text(labelTest, "检测项目：");
    lv_obj_set_style_text_font(labelTest, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelTest, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelName = lv_label_create(panel);
    lv_obj_align_to(labelName, labelTest, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    lv_obj_set_size(labelName, 250, 200);
    lv_label_set_text(labelName, name);
    lv_obj_set_style_text_font(labelName, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_qrcode_update(qrcode, report, strlen(report));
    json_object_put(params);
}

void SendGcode(const char *gcode)
{
    int len = strlen(gcode);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:376", "cmd=%s len=%d\n", gcode, len);
    SetPrinterItem(UI_SET_KLIPPER_CONSOLE_CMD, len, gcode);
}

static void StartNextTest(lv_timer_t *timer)
{
    int test = (int)timer->user_data;
    if (timer->last_run - nextTick >= 200) {
        lv_timer_del(timer);
        timerNext = NULL;
        if (test < TEST_SYSTEM) {
            if ((deviceModel == 1015 || deviceModel == 1017) && test == TEST_WIFI) {
                test++;
            }
            lv_event_send(panelTest[test + 1], LV_EVENT_CLICKED, NULL);
        } else if (test >= TEST_SYSTEM) {
            bool isOpen = false;
            for (int i = 0; i < TEST_COUNT; i++) {
                if ((deviceModel == 1015 || deviceModel == 1017) && i == TEST_ETHERNET) {
                    continue;
                }
                if (results[i] == RESULT_FAILED || results[i] == RESULT_OPEN) {
                    isOpen = true;
                }
            }
            struct json_object *uid = json_object_new_string("ZB-GY3");
            int isPassed = 0;
            if (isOpen) {
                isPassed = 0;
            } else {
                isPassed = 1;
            }
            struct json_object *data = json_object_new_object();
            json_object_object_add(data, "lcd", json_object_new_int(results[TEST_SCREEN] == RESULT_PASSED));
            json_object_object_add(data, "tp", json_object_new_int(results[TEST_TOUCH] == RESULT_PASSED));
            json_object_object_add(data, "e2", json_object_new_int(results[TEST_EEPROM] == RESULT_PASSED));
            json_object_object_add(data, "usb", json_object_new_int(results[TEST_USB] == RESULT_PASSED));
            json_object_object_add(data, "mcu", json_object_new_int(results[TEST_MCUS] == RESULT_PASSED));
            json_object_object_add(data, "wifi", json_object_new_int(results[TEST_WIFI] == RESULT_PASSED));
            if (deviceModel != 1015 && deviceModel != 1017) {
                json_object_object_add(data, "eth", json_object_new_int(results[TEST_ETHERNET] == RESULT_PASSED));
            }
            json_object_object_add(data, "buz", json_object_new_int(results[TEST_BEEPER] == RESULT_PASSED));
            json_object_object_add(data, "sys", json_object_new_int(results[TEST_SYSTEM] == RESULT_PASSED));
            json_object_object_add(data, "rs485", json_object_new_int(results[TEST_RS485] == RESULT_PASSED));
            ShowReport(101, isPassed, uid, data, "PCBA硬件检测");
        }
    }
}

static void EndTest(int test)
{
    if (timerNext == NULL && lv_obj_has_state(switchAuto, LV_STATE_CHECKED)) {
        timerNext = lv_timer_create(StartNextTest, 200, (void *)test);
        nextTick = lv_tick_get();
    }
}

static void SetBrightness(int percent)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:460", "set screen brightness = %d", percent);
    char output[32] = {0};
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), "%s %d", FileManagerGetBrightnessScript(), percent);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:465", "set screen brightness = %s", cmd);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_FactoryTest.c:468", "set screen value fail !!\n");
    }
}

static lv_obj_t *CreateLabelAt(lv_obj_t *parent, char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               lv_obj_t *base, lv_coord_t x, lv_coord_t y)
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

static lv_obj_t *CreateTestButton(lv_obj_t *parent, lv_coord_t width, lv_coord_t height, lv_color_t color,
                                  const char *text, lv_color_t textColor, lv_font_t *font,
                                  void (*callback)(lv_event_t *), void *data)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, width, height);
    lv_obj_set_style_bg_color(button, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(button, callback, LV_EVENT_ALL, data);
    if (text != NULL) {
        lv_obj_t *label = lv_label_create(button);
        lv_obj_center(label);
        lv_label_set_text(label, text);
        lv_obj_set_style_text_color(label, textColor, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    return button;
}

static void ShowResults(void)
{
    for (int i = 0; i <= 9; i++) {
        if (results[i] == RESULT_OPEN) {
            lv_obj_set_style_bg_color(panelTest[i], lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
        } else if (results[i] == RESULT_PASSED) {
            lv_obj_set_style_bg_color(panelTest[i], lv_color_hex(0x108020), LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_bg_color(panelTest[i], lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}

static void RaiseBrightness(lv_timer_t *timer)
{
    brightness += 20;
    SetBrightness(brightness);
    if (brightness > 99) {
        brightness = 0;
        screenStep = 0;
        lv_obj_set_style_bg_color(panelScreen, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(buttonScreenPass, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(buttonScreenFail, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(buttonScreenAgain, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(buttonScreenColor, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(buttonScreenColor, LV_OBJ_FLAG_CLICKABLE);
        if (timer != NULL) {
            lv_timer_del(timer);
        }
    }
}

static void ui_event_buttonScreenColor(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *panel __attribute__((unused)) = lv_event_get_user_data(e);
    if (code != LV_EVENT_CLICKED) {
        return;
    }
    switch (screenStep) {
    case 0:
        lv_obj_set_style_bg_color(panelScreen, lv_color_make(0, 255, 0), LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 1:
        lv_obj_set_style_bg_color(panelScreen, lv_color_make(0, 0, 255), LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 2:
        lv_obj_set_style_bg_color(panelScreen, lv_color_make(255, 255, 255), LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 3:
        lv_obj_set_style_bg_color(panelScreen, lv_color_make(0, 0, 0), LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 4:
        lv_obj_set_style_bg_color(panelScreen, lv_color_make(255, 255, 255), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_timer_create(RaiseBrightness, 500, NULL);
        lv_obj_clear_flag(buttonScreenColor, LV_OBJ_FLAG_CLICKABLE);
        break;
    default:
        break;
    }
    screenStep++;
}

static void ui_event_buttonScreenFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_SCREEN] = RESULT_FAILED;
        ShowResults();
        lv_obj_del_async(which);
        EndTest(TEST_SCREEN);
    }
}

static void ui_event_buttonScreenPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_SCREEN] = RESULT_PASSED;
        ShowResults();
        lv_obj_del_async(which);
        EndTest(TEST_SCREEN);
    }
}

static void ui_event_buttonScreenAgain(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_add_flag(buttonScreenPass, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(buttonScreenFail, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(buttonScreenAgain, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(buttonScreenColor, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(panelScreen, lv_color_make(255, 0, 0), LV_PART_MAIN | LV_STATE_DEFAULT);
        screenStep = 0;
    }
}

static void StartScreenTest(void)
{
    screenStep = 0;
    brightness = 0;
    brightness = 0;
    panelScreen = lv_obj_create(lv_scr_act());
    lv_obj_set_style_radius(panelScreen, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelScreen, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelScreen, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelScreen, 800, 480);
    lv_obj_clear_flag(panelScreen, LV_OBJ_FLAG_SCROLLABLE);
    buttonScreenPass = CreateTestButton(panelScreen, 130, 50, lv_color_hex(0x17CC5F), buttonTexts[TEXT_PASS],
                                        lv_color_white(), lv_font25.font, ui_event_buttonScreenPass, panelScreen);
    lv_obj_align_to(buttonScreenPass, panelScreen, LV_ALIGN_BOTTOM_MID, 0, -20);
    buttonScreenFail = CreateTestButton(panelScreen, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                        lv_color_white(), lv_font25.font, ui_event_buttonScreenFail, panelScreen);
    lv_obj_align_to(buttonScreenFail, buttonScreenPass, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    buttonScreenAgain = CreateTestButton(panelScreen, 130, 50, lv_color_hex(0x3000FF), buttonTexts[TEXT_AGAIN],
                                         lv_color_white(), lv_font25.font, ui_event_buttonScreenAgain, panelScreen);
    lv_obj_align_to(buttonScreenAgain, buttonScreenPass, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_add_flag(buttonScreenPass, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(buttonScreenFail, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(buttonScreenAgain, LV_OBJ_FLAG_HIDDEN);
    buttonScreenColor = CreateTestButton(panelScreen, 790, 470, lv_color_hex(0x3000FF), buttonTexts[TEXT_EMPTY],
                                         lv_color_white(), lv_font25.font, ui_event_buttonScreenColor, panelScreen);
    lv_obj_center(buttonScreenColor);
    lv_obj_set_style_bg_opa(buttonScreenColor, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelScreen, lv_color_make(255, 0, 0), LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void ui_event_buttonCornersFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_TOUCH] = RESULT_FAILED;
        ShowResults();
        lv_obj_del_async(which);
        EndTest(TEST_TOUCH);
    }
}

static void ui_event_buttonCorner(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    int which = (int)lv_event_get_user_data(e);
    char unused __attribute__((unused)) = 0;
    if (code == LV_EVENT_CLICKED) {
        lv_obj_set_style_bg_color(target, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(target, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        corners.isPressed[which] = 1;
        if (corners.isPressed[0] != 0 && corners.isPressed[1] != 0 && corners.isPressed[2] != 0 &&
            corners.isPressed[3] != 0 && corners.isPressed[4] != 0) {
            results[TEST_TOUCH] = RESULT_PASSED;
            ShowResults();
            lv_obj_del_async(panelTouch);
            EndTest(TEST_TOUCH);
        }
    }
}

void StartCornersTest(void)
{
    corners = (Corners){0};
    panelTouch = lv_obj_create(lv_scr_act());
    lv_obj_set_style_radius(panelTouch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTouch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTouch, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTouch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelTouch, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(panelTouch, 800, 480);
    buttonTouchFail = CreateTestButton(panelTouch, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                       lv_color_white(), lv_font25.font, ui_event_buttonCornersFail, panelTouch);
    lv_obj_align(buttonTouchFail, LV_ALIGN_BOTTOM_MID, 0, -10);
    buttonCorner1 = CreateTestButton(panelTouch, 70, 70, lv_color_hex(0xFF0010), NULL, lv_color_white(), lv_font25.font,
                                     ui_event_buttonCorner, NULL);
    lv_obj_set_style_radius(buttonCorner1, 32767, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCorner1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonCorner1, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonCorner1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(buttonCorner1, LV_ALIGN_TOP_LEFT, 5, 5);
    buttonCorner2 = CreateTestButton(panelTouch, 70, 70, lv_color_hex(0xFF0010), NULL, lv_color_white(), lv_font25.font,
                                     ui_event_buttonCorner, (void *)1);
    lv_obj_set_style_radius(buttonCorner2, 32767, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCorner2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonCorner2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonCorner2, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(buttonCorner2, LV_ALIGN_TOP_RIGHT, -5, 5);
    buttonCorner3 = CreateTestButton(panelTouch, 70, 70, lv_color_hex(0xFF0010), NULL, lv_color_white(), lv_font25.font,
                                     ui_event_buttonCorner, (void *)2);
    lv_obj_set_style_radius(buttonCorner3, 32767, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCorner3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonCorner3, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonCorner3, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(buttonCorner3, LV_ALIGN_BOTTOM_RIGHT, -5, -5);
    buttonCorner4 = CreateTestButton(panelTouch, 70, 70, lv_color_hex(0xFF0010), NULL, lv_color_white(), lv_font25.font,
                                     ui_event_buttonCorner, (void *)3);
    lv_obj_set_style_radius(buttonCorner4, 32767, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCorner4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonCorner4, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonCorner4, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(buttonCorner4, LV_ALIGN_BOTTOM_LEFT, 5, -5);
    buttonCenter = CreateTestButton(panelTouch, 70, 70, lv_color_hex(0xFF0010), NULL, lv_color_white(), lv_font25.font,
                                    ui_event_buttonCorner, (void *)4);
    lv_obj_set_style_radius(buttonCenter, 32767, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCenter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonCenter, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonCenter, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(buttonCenter, LV_ALIGN_CENTER, 0, 0);
}

static void TouchCanvasConstructor(const lv_obj_class_t *class_p, lv_obj_t *obj)
{
    (void)class_p;
    TouchCanvas *touch = (TouchCanvas *)obj;
    touch->canvas.dsc.header.always_zero = 0;
    touch->canvas.dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
    touch->canvas.dsc.header.h = 0;
    touch->canvas.dsc.header.w = 0;
    touch->canvas.dsc.data_size = 0;
    touch->canvas.dsc.data = NULL;
    lv_draw_line_dsc_init(&touch->line);
    touch->line.width = 3;
    touch->line.round_start = 1;
    touch->line.round_end = 1;
    touch->line.color = lv_color_black();
    touch->line.opa = LV_OPA_80;
    lv_img_set_src(obj, &touch->canvas.dsc);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    touch->cursor = lv_obj_create(obj);
    lv_obj_set_size(touch->cursor, 40, 40);
    lv_obj_set_style_bg_color(touch->cursor, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(touch->cursor, 127, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(touch->cursor, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(touch->cursor, LV_OBJ_FLAG_HIDDEN);
}

static void TouchCanvasDestructor(const lv_obj_class_t *class_p, lv_obj_t *obj)
{
    (void)class_p;
    TouchCanvas *touch = (TouchCanvas *)obj;
    lv_img_cache_invalidate_src(&touch->canvas.dsc);
}

static void TouchCanvasEvent(const lv_obj_class_t *class_p, lv_event_t *e)
{
    (void)class_p;
    lv_res_t result = lv_obj_event_base(&touchCanvasClass, e);
    if (result != LV_RES_OK) {
        return;
    }
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    TouchCanvas *touch = (TouchCanvas *)target;
    lv_obj_t *cursor = touch->cursor;
    if (code == LV_EVENT_PRESSING) {
        lv_indev_t *indev = lv_indev_get_act();
        if (indev == NULL) {
            return;
        }
        lv_point_t point;
        lv_indev_get_point(indev, &point);
        volatile int unused __attribute__((unused)) = 10;
        lv_obj_clear_flag(cursor, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(cursor, point.x - 15, point.y - 15);
        if (lastX == INT16_MIN || lastY == INT16_MIN) {
            lastX = point.x;
            lastY = point.y;
        } else {
            lv_point_t points[2];
            points[0].x = lastX;
            points[0].y = lastY;
            points[1].x = point.x;
            points[1].y = point.y;
            lastX = point.x;
            lastY = point.y;
            lv_canvas_draw_line(target, points, 2, &touch->line);
        }
    } else if (code == LV_EVENT_RELEASED) {
        lastX = INT16_MIN;
        lastY = INT16_MIN;
        lv_canvas_fill_bg((lv_obj_t *)touch, lv_color_white(), 255);
        lv_obj_add_flag(cursor, LV_OBJ_FLAG_HIDDEN);
    }
}

static lv_obj_t *CreateTouchCanvas(lv_obj_t *parent)
{
    lv_obj_t *canvas = lv_obj_class_create_obj(&touchCanvasClass, parent);
    lv_obj_class_init_obj(canvas);
    return canvas;
}

static void ui_event_buttonTouchFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_TOUCH] = RESULT_FAILED;
        ShowResults();
        lv_obj_del_async(which);
        panelUsb = NULL;
        EndTest(TEST_TOUCH);
    }
}

static void ui_event_buttonTouchPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_TOUCH] = RESULT_PASSED;
        ShowResults();
        lv_obj_del_async(which);
        panelUsb = NULL;
        EndTest(TEST_TOUCH);
    }
}

void ui_event_buttonTouchClear(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        lv_canvas_fill_bg(which, lv_color_white(), 255);
    }
}

static void StartTouchTest(void)
{
    lv_obj_t *canvas = CreateTouchCanvas(lv_scr_act());
    lv_canvas_set_buffer(canvas, drawBuffer, 800, 480, LV_IMG_CF_TRUE_COLOR);
    lv_canvas_fill_bg(canvas, lv_color_white(), 255);
    panelTouch = canvas;
    lv_obj_set_style_radius(panelTouch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTouch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTouch, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTouch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelTouch, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(panelTouch, 800, 480);
    labelTouch = CreateLabelAt(panelTouch, testTexts[TEST_TOUCH], lv_font25.font, lv_color_black(), LV_ALIGN_TOP_MID,
                               panelTouch, 0, 25);
    buttonTouchFail = CreateTestButton(panelTouch, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                       lv_color_white(), lv_font25.font, ui_event_buttonTouchFail, panelTouch);
    lv_obj_align_to(buttonTouchFail, buttonTouchClear, LV_ALIGN_BOTTOM_MID, -75, -10);
    buttonTouchPass = CreateTestButton(panelTouch, 130, 50, lv_color_hex(0x17CC5F), buttonTexts[TEXT_PASS],
                                       lv_color_white(), lv_font25.font, ui_event_buttonTouchPass, panelTouch);
    lv_obj_align_to(buttonTouchPass, buttonTouchClear, LV_ALIGN_BOTTOM_MID, 75, -10);
}

static bool IsEepromGood(void)
{
    char output[128] = {0};
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1190", "eeprom wirte cmd = %s",
             "i2cset -fy 1 0x57 0x00 0x77");
    if (!SystemCmdGetOutput("i2cset -fy 1 0x57 0x00 0x77", output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1194", "eeprom write fail !!\n");
        return 0;
    }
    __builtin_memset(output, 0, sizeof(output));
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1198", "eeprom read cmd = %s", "i2cget -fy 1 0x57 0x00");
    if (!SystemCmdGetOutput("i2cget -fy 1 0x57 0x00", output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1201", "eeprom read fail !!\n");
        return 0;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1204", "resBuf=%s\n", output);
    if (strstr(output, "77") == NULL) {
        return 0;
    }
    __builtin_memset(output, 0, sizeof(output));
    if (!SystemCmdGetOutput("i2cset -fy 1 0x57 0x00 0xff", output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1210", "eeprom erase fail !!\n");
        return 0;
    }
    __builtin_memset(output, 0, sizeof(output));
    if (!SystemCmdGetOutput("i2cget -fy 1 0x57 0x00", output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1217", "eeprom read fail !!\n");
        return 0;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1220", "resBuf=%s\n", output);
    if (strstr(output, "ff") == NULL) {
        return 0;
    }
    return 1;
}

static int TestEeprom(lv_timer_t *timer)
{
    void *panel = timer->user_data;
    if (eepromStep == 0) {
        bool isGood = IsEepromGood();
        if (isGood) {
            lv_label_set_text(labelEeprom, eepromPassText);
            lv_obj_set_size(labelEeprom, LV_SIZE_CONTENT, 50);
            results[TEST_EEPROM] = RESULT_PASSED;
            ShowResults();
        } else {
            lv_label_set_text(labelEeprom, eepromFailText);
            lv_obj_set_size(labelEeprom, LV_SIZE_CONTENT, 50);
            results[TEST_EEPROM] = RESULT_FAILED;
            ShowResults();
        }
    } else if (eepromStep > 1) {
        lv_obj_del_async(panel);
        lv_timer_del(timer);
        EndTest(TEST_EEPROM);
    }
    eepromStep++;
}

static void StartEepromTest(void)
{
    eepromStep = 0;
    panelEeprom = lv_obj_create(lv_layer_top());
    lv_obj_set_style_radius(panelEeprom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelEeprom, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(panelEeprom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelEeprom, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelEeprom, 800, 480);
    lv_obj_set_style_bg_opa(panelEeprom, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelEeprom = CreateLabelAt(panelEeprom, eepromRunningText, lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                                panelEeprom, 0, 0);
    lv_obj_set_size(labelEeprom, LV_SIZE_CONTENT, 50);
    timerEeprom = lv_timer_create((void *)TestEeprom, 1000, panelEeprom);
}

void FactoryTestShowFilament(char state)
{
    (void)state;
}

void FactoryTestShowBedTemp(int temp)
{
    if (isTempPageOpen == 0) {
        return;
    }
    char text[8] = {0};
    snprintf(text, sizeof(text), "%d", temp);
    lv_label_set_text(labelBedTemp, text);
    lv_obj_align_to(labelBedUnit, labelBedTemp, LV_ALIGN_OUT_RIGHT_MID, 10, -10);
}

void FactoryTestShowChamberTemp(int temp)
{
    if (isTempPageOpen == 0) {
        return;
    }
    char text[8] = {0};
    snprintf(text, sizeof(text), "%d", temp);
    lv_label_set_text(labelChamberTemp, text);
    lv_obj_align_to(labelChamberUnit, labelChamberTemp, LV_ALIGN_OUT_RIGHT_MID, 10, -10);
}

static void ui_event_buttonUsbFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_USB] = RESULT_FAILED;
        ShowResults();
        lv_obj_del_async(which);
        panelUsb = NULL;
        EndTest(TEST_USB);
    }
}

static void ui_event_buttonUsbPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_USB] = RESULT_PASSED;
        ShowResults();
        lv_obj_del_async(which);
        panelUsb = NULL;
        EndTest(TEST_USB);
    }
}

void FactoryTestShowCamera(int camera, int there)
{
    char text[128] = {0};
    if (camera == 0) {
        if (there == 0) {
            snprintf(text, sizeof(text), "%s", cameraTexts[0]);
        } else {
            snprintf(text, sizeof(text), "%s", cameraTexts[1]);
        }
        if (labelCamera != NULL) {
            lv_label_set_text(labelCamera, text);
        }
    }
}

void FactoryTestShowUdisk(void)
{
    if (panelUsb == NULL) {
        return;
    }
    char isGood = 0;
    char capacity[64] = {0};
    char text[128] = {0};
    int length = 0;
    CmdGetCameras();
    isGood = SystemCmdGetOutput("df -h | grep '/dev/sd' | awk '{print $2}'", capacity, sizeof(capacity));
    if (isGood != 0) {
        if (capacity[0] == 0) {
            length = snprintf(text + length, sizeof(text) - length, "%s", noUdiskText);
            snprintf(capacity, sizeof(capacity), "0");
        } else {
            length = snprintf(text + length, sizeof(text) - length, "%s", udiskText);
        }
    } else {
        length = snprintf(text + length, sizeof(text) - length, "%s", noUdiskText);
        snprintf(capacity, sizeof(capacity), "0");
    }
    lv_label_set_text(labelUdisk, text);
    lv_label_set_text(labelCapacity, capacity);
    lv_obj_align_to(labelCapacity, labelCapacityName, LV_ALIGN_OUT_RIGHT_MID, 25, 0);
}

static void ui_event_buttonUsbAgain(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *panel __attribute__((unused)) = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        FactoryTestShowUdisk();
    }
}

static void StartUsbTest(void)
{
    panelUsb = lv_obj_create(lv_scr_act());
    lv_obj_set_style_radius(panelUsb, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelUsb, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(panelUsb, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUsb, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelUsb, 800, 480);
    labelUsb = CreateLabelAt(panelUsb, testTexts[TEST_USB], lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID,
                             panelUsb, 0, 25);
    lv_obj_set_size(labelUsb, 300, 50);
    lv_obj_align_to(labelUsb, panelUsb, LV_ALIGN_TOP_MID, 0, 25);
    lv_obj_set_style_text_align(labelUsb, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonUsbFail = CreateTestButton(panelUsb, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                     lv_color_white(), lv_font25.font, ui_event_buttonUsbFail, panelUsb);
    lv_obj_align_to(buttonUsbFail, panelUsb, LV_ALIGN_BOTTOM_MID, -130, -20);
    buttonUsbAgain = CreateTestButton(panelUsb, 130, 50, lv_color_hex(0x3000FF), buttonTexts[TEXT_AGAIN],
                                      lv_color_white(), lv_font25.font, ui_event_buttonUsbAgain, panelMcus);
    lv_obj_align_to(buttonUsbAgain, buttonUsbFail, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    buttonUsbPass = CreateTestButton(panelUsb, 130, 50, lv_color_hex(0x17CC5F), buttonTexts[TEXT_PASS],
                                     lv_color_white(), lv_font25.font, ui_event_buttonUsbPass, panelUsb);
    lv_obj_align_to(buttonUsbPass, buttonUsbAgain, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    labelCamera = CreateLabelAt(panelUsb, cameraTexts[0], lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID, panelUsb,
                                280, -80);
    labelUdisk = CreateLabelAt(panelUsb, noUdiskText, lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID, panelUsb,
                               280, -40);
    labelCapacityName = CreateLabelAt(panelUsb, capacityText, lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID,
                                      panelUsb, 280, 10);
    labelCapacity = CreateLabelAt(panelUsb, "0", lv_font25.font, lv_color_white(), LV_ALIGN_OUT_RIGHT_MID, panelUsb, 25,
                                  0);
    lv_obj_align_to(labelCapacity, labelCapacityName, LV_ALIGN_OUT_RIGHT_MID, 25, 0);
    FactoryTestShowUdisk();
}

static void ShowMcuVersions(void)
{
    const char *keys[3] __attribute__((unused)) = {"mcu0", "noz0", "extruder"};
    char buffers[3][256] = {0};
    char *versions[3] = {buffers[0], buffers[1], buffers[2]};
    struct json_object *root = json_object_from_file(FileManagerGetMcuVersionPath());
    if (root != NULL) {
        struct json_object *mcu = json_object_object_get(root, "mcu0");
        if (mcu != NULL) {
            struct json_object *version = json_object_object_get(mcu, "version");
            if (version != NULL && json_object_get_string_len(version) > 0) {
                strcat(versions[0], json_object_get_string(version));
                lv_label_set_text(labelMcuVersion[0], versions[0]);
            } else {
                strcpy(versions[0], unknownMcuText);
                lv_label_set_text(labelMcuVersion[0], versions[0]);
            }
        } else {
            strcpy(versions[0], unknownMcuText);
            lv_label_set_text(labelMcuVersion[0], versions[0]);
        }
        struct json_object *nozzle = json_object_object_get(root, "noz0");
        if (nozzle != NULL) {
            struct json_object *version = json_object_object_get(nozzle, "version");
            if (version != NULL && json_object_get_string_len(version) > 0) {
                strcat(versions[1], json_object_get_string(version));
                lv_label_set_text(labelMcuVersion[1], versions[1]);
            } else {
                strcpy(versions[1], unknownMcuText);
                lv_label_set_text(labelMcuVersion[1], versions[1]);
            }
        } else {
            strcpy(versions[1], unknownMcuText);
            lv_label_set_text(labelMcuVersion[1], versions[1]);
        }
        struct json_object *extruder = json_object_object_get(root, "extruder");
        if (extruder != NULL) {
            struct json_object *version = json_object_object_get(extruder, "version");
            if (version != NULL && json_object_get_string_len(version) > 0) {
                strcat(versions[2], json_object_get_string(version));
                lv_label_set_text(labelMcuVersion[2], versions[2]);
            } else {
                strcpy(versions[2], unknownMcuText);
                lv_label_set_text(labelMcuVersion[2], versions[2]);
            }
        } else {
            strcpy(versions[2], unknownMcuText);
            lv_label_set_text(labelMcuVersion[2], versions[2]);
        }
        json_object_put(root);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1824", "query MCU version end\n");
    } else {
        for (int i = 0; i < 3; i++) {
            strcpy(versions[i], "未知");
            lv_label_set_text(labelMcuVersion[i], versions[i]);
        }
        logcImpl(2, "k1_horizontal_ui/ui_Screen_FactoryTest.c:1832", "no get MCU version info\n");
    }
    if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
        lv_label_set_text(labelMcuVersion[2], "");
    }
}

static void ui_event_buttonMcusFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_MCUS] = RESULT_FAILED;
        ShowResults();
        lv_obj_del_async(which);
        panelMcus = NULL;
        EndTest(TEST_MCUS);
    }
}

static void ui_event_buttonMcusPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_MCUS] = RESULT_PASSED;
        ShowResults();
        lv_obj_del_async(which);
        panelMcus = NULL;
        EndTest(TEST_MCUS);
    }
}

void ui_event_buttonReadWeight(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *panel __attribute__((unused)) = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        SendGcode("READ_HX711");
    }
}

static void StartMcusTest(void)
{
    panelMcus = lv_obj_create(lv_scr_act());
    lv_obj_set_style_radius(panelMcus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelMcus, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(panelMcus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelMcus, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelMcus, 800, 480);
    labelMcus = CreateLabelAt(panelMcus, testTexts[TEST_MCUS], lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID,
                              panelMcus, 0, 25);
    lv_obj_set_size(labelMcus, 400, 50);
    lv_obj_set_style_text_align(labelMcus, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelMcus, panelMcus, LV_ALIGN_TOP_MID, 0, 25);
    buttonMcusFail = CreateTestButton(panelMcus, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                      lv_color_white(), lv_font25.font, ui_event_buttonMcusFail, panelMcus);
    lv_obj_align_to(buttonMcusFail, panelMcus, LV_ALIGN_BOTTOM_MID, -75, -20);
    buttonMcusPass = CreateTestButton(panelMcus, 130, 50, lv_color_hex(0x17CC5F), buttonTexts[TEXT_PASS],
                                      lv_color_white(), lv_font25.font, ui_event_buttonMcusPass, panelMcus);
    lv_obj_align_to(buttonMcusPass, buttonMcusFail, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    for (int i = 0; i <= 2; i++) {
        labelMcuName[i] = CreateLabelAt(panelMcus, mcuTexts[i], lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                                        panelMcus, -50, -50);
        lv_obj_set_size(labelMcuName[i], 200, 50);
        lv_obj_align_to(labelMcuName[i], panelMcus, LV_ALIGN_LEFT_MID, 150, i * 70 - 60);
        lv_obj_set_style_text_align(labelMcuName[i], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelMcuVersion[i] = CreateLabelAt(panelMcus, " ", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, panelMcus,
                                           -50, -50);
        lv_obj_set_size(labelMcuVersion[i], 400, 50);
        lv_obj_align_to(labelMcuVersion[i], labelMcuName[i], LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        lv_obj_set_style_text_align(labelMcuVersion[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
        lv_label_set_text(labelMcuName[2], "");
        lv_label_set_text(labelMcuVersion[2], "");
    }
    ShowMcuVersions();
}

static void EndWifiTest(lv_timer_t *timer)
{
    networksRounds++;
    void *panel = timer->user_data;
    if ((unsigned int)networksRounds > 4) {
        lv_obj_del_async(panel);
        panelWifi = NULL;
        networksRounds = 0;
        lv_timer_del(timer);
        EndTest(TEST_WIFI);
    }
}

static void WaitForNetworks(lv_timer_t *timer)
{
    wifiRounds++;
    void *panel = timer->user_data;
    if ((unsigned int)wifiRounds > 13) {
        lv_obj_del_async(panel);
        panelWifi = NULL;
        wifiRounds = 0;
        lv_timer_del(timer);
        EndTest(TEST_WIFI);
    } else if ((unsigned int)wifiRounds > 10) {
        lv_label_set_text(labelWifi, wifiTimeoutText);
        lv_obj_align(labelWifi, LV_ALIGN_CENTER, 0, 0);
        results[TEST_WIFI] = RESULT_FAILED;
        ShowResults();
    }
}

static lv_obj_t *AddNetwork(lv_obj_t *list, char *name)
{
    if (panelWifi == NULL) {
        return NULL;
    }
    lv_obj_t *panel = lv_obj_create(list);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(panel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_black(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panel, lv_pct(100), 50);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *image = lv_img_create(panel);
    lv_img_set_src(image, &ui_img_FactoryTest_34x26);
    lv_obj_set_width(image, LV_SIZE_CONTENT);
    lv_obj_set_height(image, LV_SIZE_CONTENT);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(image, LV_ALIGN_RIGHT_MID, -28, 0);
    lv_obj_t *label = CreateLabelAt(panel, name, lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID, panel, 0, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(label, lv_pct(80), 50);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 15, 10);
    return panel;
}

void FactoryTestShowNetworks(char *list, int length)
{
    if (panelWifi == NULL || length <= 0) {
        return;
    }
    char name[60];
    char type[10] = {0};
    char distance[10] = {0};
    char unused1 __attribute__((unused)) = 0;
    char count = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2166", "factory test wifi get data : %s", list);
    char *part = strtok(list, "\t");
    memset(settingsNetworks, 0, sizeof(settingsNetworks));
    count = 0;
    while (part != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2172", "factory test wifi single wifi data : %s,%d", part,
                 count);
        char unused2 __attribute__((unused)) = 0;
        int fields = sscanf(part, "%[^\013]\013%[^\013]\013%[^\013]", name, type, distance);
        if (fields <= 2) {
            logcImpl(3, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2177",
                     "factory test wifi explain the wifi data error,result count:%d", fields);
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2180", "factory test wifi single wifi name : %s", name);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2181", "factory test wifi single wifi type : %s", type);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2182", "factory test wifi single wifi dis : %s",
                 distance);
        if (count > 99) {
            return;
        }
        switch (type[0]) {
        case '2':
            AddNetwork(listNetworks, name);
            count++;
            break;
        case '1':
            AddNetwork(listNetworks, name);
            count++;
            break;
        case '0':
            AddNetwork(listNetworks, name);
            count++;
            break;
        }
        part = strtok(NULL, "\t");
    }
    lv_obj_clear_flag(listNetworks, LV_OBJ_FLAG_HIDDEN);
    timerNetworks = lv_timer_create(EndWifiTest, 500, panelWifi);
    lv_timer_ready(timerNetworks);
    lv_timer_pause(timerWifi);
    lv_timer_del(timerWifi);
    results[TEST_WIFI] = RESULT_PASSED;
    ShowResults();
}

static void StartWifiTest(void)
{
    int unused __attribute__((unused)) = 0;
    wifiRounds = 0;
    panelWifi = lv_obj_create(lv_layer_top());
    lv_obj_set_style_radius(panelWifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelWifi, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(panelWifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelWifi, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelWifi, 800, 480);
    lv_obj_set_style_bg_opa(panelWifi, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelWifi = CreateLabelAt(panelWifi, wifiRunningText, lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, panelWifi,
                              0, 0);
    timerWifi = lv_timer_create(WaitForNetworks, 500, panelWifi);
    listNetworks = lv_list_create(panelWifi);
    lv_obj_set_style_bg_color(listNetworks, lv_color_hex(0x42BDFA), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(listNetworks, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(listNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(listNetworks, lv_pct(85), lv_pct(80));
    lv_obj_set_style_pad_row(listNetworks, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(listNetworks, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(listNetworks, LV_OBJ_FLAG_HIDDEN);
    CmdGetNetworks();
}

static void ui_event_buttonEthernetFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_ETHERNET] = RESULT_FAILED;
        ShowResults();
        lv_obj_del_async(which);
        panelEthernet = NULL;
        lv_timer_del(timerEthernet);
        EndTest(TEST_ETHERNET);
    }
}

static void ui_event_buttonEthernetPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_ETHERNET] = RESULT_PASSED;
        ShowResults();
        lv_obj_del_async(which);
        panelEthernet = NULL;
        lv_timer_del(timerEthernet);
        EndTest(TEST_ETHERNET);
    }
}

static void ShowEthernet(void)
{
    if (panelEthernet == NULL) {
        return;
    }
    char isGood = 0;
    LV_UNUSED(isGood);
    char address[128] = {0};
    char speed[128] = {0};
    isGood = SystemCmdGetOutput("ifconfig eth0 | grep 'inet ' | sed s/^.*addr//g | sed s/Bcast.*$//g", address,
                                sizeof(address));
    char *colon = strchr(address, ':');
    if (colon != NULL) {
        lv_label_set_text_fmt(labelIp, "IP:%s", &colon[1]);
        lv_obj_align_to(labelIp, panelEthernet, LV_ALIGN_CENTER, 0, -30);
        results[TEST_ETHERNET] = RESULT_PASSED;
    } else {
        lv_label_set_text_fmt(labelIp, "IP:");
        lv_obj_align_to(labelIp, panelEthernet, LV_ALIGN_CENTER, 0, -30);
    }
    isGood = SystemCmdGetOutput("cat /sys/class/net/eth0/speed", speed, sizeof(speed));
    lv_label_set_text_fmt(labelSpeed, "%s %s", speedText, speed);
    lv_obj_align_to(labelSpeed, labelIp, LV_ALIGN_OUT_BOTTOM_MID, 0, 30);
}

static void RefreshEthernet(lv_timer_t *timer)
{
    ethernetRounds++;
    void *panel __attribute__((unused)) = timer->user_data;
    ShowEthernet();
}

static void StartEthernetTest(void)
{
    int unused1 __attribute__((unused)) = 0;
    char unused2 __attribute__((unused)) = 0;
    char unused3[128] __attribute__((unused)) = {0};
    ethernetRounds = 0;
    panelEthernet = lv_obj_create(lv_layer_top());
    lv_obj_set_style_radius(panelEthernet, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelEthernet, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(panelEthernet, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelEthernet, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelEthernet, 800, 480);
    lv_obj_set_style_bg_opa(panelEthernet, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelIp = CreateLabelAt(panelEthernet, ipText, lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, panelEthernet, 0,
                            -30);
    lv_obj_set_size(labelIp, LV_SIZE_CONTENT, 50);
    labelSpeed = CreateLabelAt(panelEthernet, speedText, lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                               panelEthernet, 0, 0);
    lv_obj_align_to(labelSpeed, labelIp, LV_ALIGN_OUT_BOTTOM_MID, 0, 30);
    buttonEthernetFail = CreateTestButton(panelEthernet, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                          lv_color_white(), lv_font25.font, ui_event_buttonEthernetFail, panelEthernet);
    lv_obj_align_to(buttonEthernetFail, panelEthernet, LV_ALIGN_BOTTOM_MID, -75, -20);
    buttonEthernetPass = CreateTestButton(panelEthernet, 130, 50, lv_color_hex(0x17CC5F), buttonTexts[TEXT_PASS],
                                          lv_color_white(), lv_font25.font, ui_event_buttonEthernetPass, panelEthernet);
    lv_obj_align_to(buttonEthernetPass, buttonEthernetFail, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    timerEthernet = lv_timer_create(RefreshEthernet, 500, panelEthernet);
    if (deviceModel == 1015 || deviceModel == 1017) {
        lv_obj_add_flag(panelEthernet, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_buttonBeeperFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_BEEPER] = RESULT_FAILED;
        ShowResults();
        lv_obj_del_async(which);
        panelBeeper = NULL;
        EndTest(TEST_BEEPER);
    }
}

static void ui_event_buttonBeeperPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_BEEPER] = RESULT_PASSED;
        ShowResults();
        lv_obj_del_async(which);
        panelBeeper = NULL;
        EndTest(TEST_BEEPER);
    }
}

static void ui_event_buttonBeeperPlay(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *panel __attribute__((unused)) = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        system("/usr/bin/beep.sh 2");
    }
}

static void StartBeeperTest(void)
{
    int unused1 __attribute__((unused)) = 0;
    char unused2 __attribute__((unused)) = 0;
    char unused3[128] __attribute__((unused)) = {0};
    panelBeeper = lv_obj_create(lv_layer_top());
    lv_obj_set_style_radius(panelBeeper, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelBeeper, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(panelBeeper, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBeeper, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelBeeper, 800, 480);
    lv_obj_set_style_bg_opa(panelBeeper, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBeeperFail = CreateTestButton(panelBeeper, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                        lv_color_white(), lv_font25.font, ui_event_buttonBeeperFail, panelBeeper);
    lv_obj_align_to(buttonBeeperFail, panelBeeper, LV_ALIGN_BOTTOM_MID, -75, -20);
    buttonBeeperPass = CreateTestButton(panelBeeper, 130, 50, lv_color_hex(0x17CC5F), buttonTexts[TEXT_PASS],
                                        lv_color_white(), lv_font25.font, ui_event_buttonBeeperPass, panelBeeper);
    lv_obj_align_to(buttonBeeperPass, buttonBeeperFail, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    buttonBeeperPlay = CreateTestButton(panelBeeper, 130, 50, lv_color_hex(0x17CC5F), playText, lv_color_white(),
                                        lv_font25.font, ui_event_buttonBeeperPlay, panelBeeper);
    lv_obj_align_to(buttonBeeperPlay, panelBeeper, LV_ALIGN_CENTER, 0, 0);
}

static void ShowBoardVersions(void)
{
    int i = 0;
    const char *keys[2] = {"Belts", "CFSs"};
    char *versions[2] = {boardVersions[0], boardVersions[1]};
    struct json_object *root = json_object_from_file(FileManagerGet485McuVersionPath());
    if (root != NULL) {
        for (i = 0; i < 1; i++) {
            struct json_object *boards = json_object_object_get(root, keys[i]);
            if (boards != NULL && json_object_get_type(boards) == json_type_array) {
                int count = json_object_array_length(boards);
                memset(versions[i], 0, 256);
                for (int j = 0; j < count; j++) {
                    struct json_object *board = json_object_array_get_idx(boards, j);
                    struct json_object *version = json_object_object_get(board, "version");
                    if (version != NULL && json_object_get_string_len(version) > 0) {
                        strncat(versions[i], json_object_get_string(version), 256);
                        if (j < count - 1) {
                            strcat(versions[i], ", ");
                        }
                    } else {
                        strcpy(versions[i], unknownBoardText);
                    }
                }
                lv_label_set_text(labelBoardVersion[i], versions[i]);
            } else {
                strcpy(versions[i], unknownBoardText);
                lv_label_set_text(labelBoardVersion[i], versions[i]);
            }
        }
    } else {
        for (i = 0; i < 1; i++) {
            strcpy(versions[i], "未知");
            lv_label_set_text(labelBoardVersion[i], versions[i]);
        }
        logcImpl(2, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2562", "no get RS485 version info\n");
    }
    json_object_put(root);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2566", "query MCU version end\n");
}

static void ui_event_buttonRs485(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *currentTarget = lv_event_get_current_target(e);
    lv_obj_t *parent = lv_obj_get_parent(currentTarget);
    char which = (int)lv_event_get_user_data(e);
    int isFailed = 0;
    if (code == LV_EVENT_CLICKED) {
        printf("rs485 item test clicked data:%c\n", which);
        switch (which) {
        case 'R':
            ShowBoardVersions();
            break;
        case 'B':
            results[TEST_RS485] = RESULT_FAILED;
            isFailed = 1;
            /* fall through */
        case 'P':
            if (isFailed == 0) {
                results[TEST_RS485] = RESULT_PASSED;
            }
            ShowResults();
            lv_obj_del_async(parent);
            EndTest(TEST_RS485);
        }
    }
}

static void StartRs485Test(void)
{
    panelRs485 = lv_obj_create(lv_scr_act());
    lv_obj_set_style_radius(panelRs485, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRs485, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelRs485, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelRs485, 800, 480);
    lv_obj_clear_flag(panelRs485, LV_OBJ_FLAG_SCROLLABLE);
    labelRs485 = CreateLabelAt(panelRs485, testTexts[TEST_RS485], lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID,
                               panelRs485, 0, 25);
    lv_obj_set_size(labelRs485, 400, 50);
    lv_obj_set_style_text_align(labelRs485, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelRs485, panelRs485, LV_ALIGN_TOP_MID, 0, 25);
    buttonRs485Pass = CreateTestButton(panelRs485, 130, 50, lv_color_hex(0x17CC5F), buttonTexts[TEXT_PASS],
                                       lv_color_white(), lv_font25.font, ui_event_buttonRs485, (void *)'P');
    lv_obj_align_to(buttonRs485Pass, panelRs485, LV_ALIGN_BOTTOM_MID, 0, -20);
    buttonRs485Fail = CreateTestButton(panelRs485, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                       lv_color_white(), lv_font25.font, ui_event_buttonRs485, (void *)'B');
    lv_obj_align_to(buttonRs485Fail, buttonRs485Pass, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    buttonRs485Again = CreateTestButton(panelRs485, 130, 50, lv_color_hex(0x3000FF), buttonTexts[TEXT_AGAIN],
                                        lv_color_white(), lv_font25.font, ui_event_buttonRs485, (void *)'R');
    lv_obj_align_to(buttonRs485Again, buttonRs485Pass, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    int i = 0;
    for (i = 0; i <= 0; i++) {
        labelBoardName[i] = CreateLabelAt(panelRs485, boardTexts[i], lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                                          panelRs485, -50, -50);
        lv_obj_set_size(labelBoardName[i], 200, 50);
        lv_obj_align_to(labelBoardName[i], panelRs485, LV_ALIGN_LEFT_MID, 150, i * 70 - 20);
        lv_obj_set_style_text_align(labelBoardName[i], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelBoardVersion[i] = CreateLabelAt(panelRs485, " ", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                                             panelRs485, -50, -50);
        lv_obj_set_size(labelBoardVersion[i], 400, 50);
        lv_obj_align_to(labelBoardVersion[i], labelBoardName[i], LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        lv_obj_set_style_text_align(labelBoardVersion[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    ShowBoardVersions();
}

static void ui_event_buttonSystemFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_SYSTEM] = RESULT_FAILED;
        ShowResults();
        lv_obj_del_async(which);
        panelSystem = NULL;
        EndTest(TEST_SYSTEM);
    }
}

static void ui_event_buttonSystemPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *which = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        results[TEST_SYSTEM] = RESULT_PASSED;
        ShowResults();
        lv_obj_del_async(which);
        panelSystem = NULL;
        EndTest(TEST_SYSTEM);
    }
}

static void StartSystemTest(void)
{
    char text[128] = {0};
    panelSystem = lv_obj_create(lv_layer_top());
    lv_obj_set_style_radius(panelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelSystem, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(panelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSystem, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelSystem, 800, 480);
    lv_obj_set_style_bg_opa(panelSystem, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonSystemFail = CreateTestButton(panelSystem, 130, 50, lv_color_hex(0xFF0010), buttonTexts[TEXT_FAIL],
                                        lv_color_white(), lv_font25.font, ui_event_buttonSystemFail, panelSystem);
    lv_obj_align_to(buttonSystemFail, panelSystem, LV_ALIGN_BOTTOM_MID, -75, -20);
    buttonSystemPass = CreateTestButton(panelSystem, 130, 50, lv_color_hex(0x17CC5F), buttonTexts[TEXT_PASS],
                                        lv_color_white(), lv_font25.font, ui_event_buttonSystemPass, panelSystem);
    lv_obj_align_to(buttonSystemPass, buttonSystemFail, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    SystemConfig config = GetConfig();
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2719", "fw_version = %s\n", config.fwVersion);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2720", "hw_version = %s\n", config.hwVersion);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2721", "model = %d\n", config.model);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2722", "device_sn = %d\n", config.dn);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_FactoryTest.c:2723", "device_mac = %d\n", config.deviceMac);
    GetPrinterItem(UI_GET_DEVICE_ALL_INFO, 1, "\0");
    char hardwareVersion[64] = {0};
    SystemCmdGetOutput("/usr/bin/get_sn_mac.sh board", hardwareVersion, sizeof(hardwareVersion));
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s %s", systemTexts[0], config.sysVersion);
    labelFirmware = CreateLabelAt(panelSystem, text, lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID, panelEthernet,
                                  0, 0);
    lv_obj_align_to(labelFirmware, panelSystem, LV_ALIGN_TOP_MID, -70, 50);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s %s", systemTexts[1], hardwareVersion);
    labelHardware = CreateLabelAt(panelSystem, text, lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID, panelEthernet,
                                  0, 0);
    lv_obj_align_to(labelHardware, labelFirmware, LV_ALIGN_LEFT_MID, 0, 50);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s %s", systemTexts[2], config.modelStr);
    labelModel = CreateLabelAt(panelSystem, text, lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID, panelEthernet, 0,
                               0);
    lv_obj_align_to(labelModel, labelHardware, LV_ALIGN_LEFT_MID, 0, 50);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s %s", systemTexts[3], config.dn);
    labelNumber = CreateLabelAt(panelSystem, text, lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID, panelEthernet,
                                0, 0);
    lv_obj_align_to(labelNumber, labelModel, LV_ALIGN_LEFT_MID, 0, 50);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s %s", systemTexts[4], config.deviceMac);
    labelMac = CreateLabelAt(panelSystem, text, lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID, panelEthernet, 0,
                             0);
    lv_obj_align_to(labelMac, labelNumber, LV_ALIGN_LEFT_MID, 0, 50);
    memset(text, 0, sizeof(text));
    float storage = 0.0f;
    storage = (float)atof(machineInfo.storageTotal);
    storage = storage / 1024.0f;
    snprintf(text, sizeof(text), "%s %.1fGB", systemTexts[5], storage);
    labelStorage = CreateLabelAt(panelSystem, text, lv_font25.font, lv_color_white(), LV_ALIGN_LEFT_MID, panelEthernet,
                                 0, 0);
    lv_obj_align_to(labelStorage, labelMac, LV_ALIGN_LEFT_MID, 0, 50);
}

static void ui_event_panelTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int which = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        switch (which) {
        case TEST_SCREEN:
            StartScreenTest();
            break;
        case TEST_TOUCH:
            StartTouchTest();
            break;
        case TEST_EEPROM:
            StartEepromTest();
            break;
        case TEST_USB:
            StartUsbTest();
            break;
        case TEST_MCUS:
            StartMcusTest();
            break;
        case TEST_WIFI:
            StartWifiTest();
            break;
        case TEST_ETHERNET:
            StartEthernetTest();
            break;
        case TEST_BEEPER:
            StartBeeperTest();
            break;
        case TEST_RS485:
            StartRs485Test();
            break;
        case TEST_SYSTEM:
            StartSystemTest();
        }
    }
}

void FactoryTestLoad(void)
{
    if (ui_Screen_FactoryTest != NULL) {
        lv_disp_load_scr(ui_Screen_FactoryTest);
    }
    CmdGetFans();
    CmdGetLight();
    CmdGetWifi();
    CmdGetPrintState();
    system("nozzle_cam_power.sh on");
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        FactoryTestControl(1);
    }
}

void ui_Screen_FactoryTest_screen_init(void)
{
    int i = 0;
    ui_Screen_FactoryTest = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_FactoryTest, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen_FactoryTest, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_FactoryTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(ui_Screen_FactoryTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui_Screen_FactoryTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = CreateLabelAt(ui_Screen_FactoryTest, titleText, lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID,
                               ui_Screen_FactoryTest, 0, 25);
    buttonBack = CreateTestButton(ui_Screen_FactoryTest, 130, 50, lv_color_hex(0x17CC5F), backText, lv_color_white(),
                                  lv_font25.font, ui_event_buttonBack, NULL);
    switchAuto = lv_switch_create(ui_Screen_FactoryTest);
    lv_obj_add_state(switchAuto, LV_STATE_CHECKED);
    lv_obj_set_size(switchAuto, 80, 40);
    lv_obj_set_style_bg_color(switchAuto, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_align_to(switchAuto, ui_Screen_FactoryTest, LV_ALIGN_TOP_RIGHT, -20, 25);
    labelAuto = CreateLabelAt(ui_Screen_FactoryTest, autoText, lv_font25.font, lv_color_white(), LV_ALIGN_OUT_LEFT_MID,
                              switchAuto, -10, 0);
    lv_obj_set_style_text_align(labelAuto, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTests = lv_obj_create(ui_Screen_FactoryTest);
    lv_obj_set_style_pad_top(panelTests, 50, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTests, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelTests, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTests, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelTests, 800, 400);
    lv_obj_set_flex_flow(panelTests, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_flex_main_place(panelTests, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(panelTests, 40, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(panelTests, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_layout(panelTests, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(panelTests, ui_Screen_FactoryTest, LV_ALIGN_BOTTOM_MID, 0, 0);
    for (i = 0; i <= 9; i++) {
        char col_pos = i % 3;
        char row_pos = i / 3;
        panelTest[i] = lv_obj_create(panelTests);
        lv_obj_set_style_border_color(panelTest[i], lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_size(panelTest[i], 110, 120);
        lv_obj_set_style_pad_all(panelTest[i], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(panelTest[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panelTest[i], 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panelTest[i], lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_grid_cell(panelTest[i], LV_GRID_ALIGN_CENTER, col_pos, 1, LV_GRID_ALIGN_CENTER, row_pos, 1);
        lv_obj_set_style_border_side(panelTest[i], LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(panelTest[i], lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_add_event_cb(panelTest[i], ui_event_panelTest, LV_EVENT_CLICKED, (void *)i);
        lv_obj_t *label = lv_label_create(panelTest[i]);
        lv_label_set_text_fmt(label, "%s", testTexts[i]);
        lv_obj_set_size(label, 110, LV_SIZE_CONTENT);
        lv_obj_set_style_text_font(label, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_color(label, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_center(label);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        if ((deviceModel == 1015 || deviceModel == 1017) && i == TEST_ETHERNET) {
            lv_obj_add_flag(panelTest[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    BlockSideBar(1);
}
