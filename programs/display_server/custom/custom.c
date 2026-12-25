/* What the program knows about its printer.
 * display-server 1.1.8.0's custom/custom.c (0x43b60-0x44bd0), 1:1 reference. GPLv3. */
#include "custom.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "logc.h"
#include "multiColor.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "SystemCmd.h"
#include "ui.h"
#include "ui_Screen_Widgets.h"

int deviceModel = 1003;
void *customUnused1 = NULL;
bool isFirstStart = 0;
bool customUnused2 = 0;
bool customUnused3 = 0;
bool customUnused4 = 0;
void *customUnused5 = NULL;
bool isModel1008 = 0;
bool isModel1009 = 0;
bool isModel1007 = 0;
bool isModel1013 = 0;
bool isModel1014 = 0;
bool isModel1015 = 0;
bool isModel1017 = 0;
bool isModel1016 = 0;
bool isModel1018 = 0;
bool hasCfs = 0;
bool customUnused6 = 0;
int checkUpdateFlag = 0;
bool hasBeltTension = 0;
bool customUnused7 = 0;
bool customUnused8 = 0;
bool customUnused9 = 0;
void *customUnused10[2] = {0};
bool customUnused11 = 0;
bool customUnused12 = 0;
bool customUnused13 = 0;
bool isXHomed = 0;
bool isYHomed = 0;
bool isZHomed = 0;
bool customUnused14 = 0;
bool customUnused15 = 0;
SystemState systemState = {0};
AiState aiState = {0};
MachineInfo machineInfo = {0};
CloudUser cloudUser = {0};
UiStart uiStart = {0};
static char unused17[204] __attribute__((unused));
static bool factoryTestRead;
static bool factoryTest;
static bool machineTestRead;
static bool machineTest;
static bool beltTestRead;
static bool beltTest;
static lv_monkey_t *monkeyTest;

/* the button of ShowTestReport's page */
static void CloseReport(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *page = lv_event_get_user_data(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        if (page != NULL) {
            lv_obj_del(page);
        }
        break;
    default:
        break;
    }
}

/* a test of the factory as a QR code for its scanner; nothing calls it */
void ShowTestReport(int id, struct json_object *result, const char *test)
{
    char serial[100] = {0};
    if (result == NULL) {
        result = json_object_new_object();
    }
    if (test == NULL) {
        test = "";
    }
    struct json_object *production = json_object_from_file(FileManagerGetMachineProductionInfoPath());
    if (production != NULL) {
        struct json_object *number = SystemCmdJsonGet(production, "productionSn", json_type_string);
        if (number != NULL) {
            strcat(serial, json_object_get_string(number));
        }
        json_object_put(production);
    } else {
        logcImpl(2, "custom/custom.c:244", "no production info\n");
    }
    struct json_object *report = json_object_new_object();
    json_object_object_add(report, "sn", json_object_new_string(serial));
    json_object_object_add(report, "dn", json_object_new_string(GetConfig().dn));
    json_object_object_add(report, "id", json_object_new_int(id));
    json_object_object_add(report, "result", result);
    int flags = JSON_C_TO_STRING_NOZERO | JSON_C_TO_STRING_PRETTY_TAB | JSON_C_TO_STRING_NOSLASHESCAPE;
    const char *text = json_object_to_json_string_ext(report, flags);
    logcImpl(1, "custom/custom.c:255", "reportStr; len = %d, str = %s", strlen(text), text);
    lv_obj_t *page = lv_obj_create(lv_layer_top());
    lv_obj_set_align(page, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_pad_all(page, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(page, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(page, lv_obj_get_width(lv_layer_top()), lv_obj_get_height(lv_layer_top()));
    lv_obj_t *qrcode = lv_qrcode_create(page, lv_obj_get_height(lv_layer_top()), lv_color_hex(0xFFFFFF),
                                        lv_color_hex(0x000000));
    lv_obj_t *back = lv_btn_create(page);
    lv_obj_align(back, LV_ALIGN_BOTTOM_RIGHT, -30, -30);
    lv_obj_add_event_cb(back, CloseReport, LV_EVENT_ALL, page);
    lv_obj_t *backLabel = lv_label_create(back);
    lv_label_set_text(backLabel, "返回");
    lv_obj_set_style_text_font(backLabel, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(page);
    lv_obj_align_to(title, qrcode, LV_ALIGN_OUT_RIGHT_TOP, 30, 50);
    lv_label_set_text(title, "检测项目：");
    lv_obj_set_style_text_font(title, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *name = lv_label_create(page);
    lv_obj_align_to(name, title, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    lv_obj_set_size(name, 250, 200);
    lv_label_set_text(name, test);
    lv_obj_set_style_text_font(name, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(name, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_qrcode_update(qrcode, text, strlen(text));
    json_object_put(report);
}

void CustomInit(UiStart start)
{
    isFirstStart = start.firstStart;
    deviceModel = start.model;
    if (deviceModel == 1008) {
        deviceModel = 1004;
        isModel1008 = true;
    } else if (deviceModel == 1007) {
        deviceModel = 1003;
        isModel1007 = true;
    } else if (deviceModel == 1009) {
        deviceModel = 1004;
        isModel1009 = true;
    } else if (deviceModel == 1013) {
        isModel1013 = true;
        hasCfs = true;
        hasBeltTension = true;
    } else if (deviceModel == 1016) {
        isModel1016 = true;
        hasCfs = true;
        hasBeltTension = true;
    } else if (deviceModel == 1014) {
        isModel1014 = true;
        hasCfs = true;
    } else if (deviceModel == 1015) {
        isModel1015 = true;
        hasCfs = true;
    } else if (deviceModel == 1017) {
        isModel1017 = true;
        hasCfs = true;
    } else if (deviceModel == 1018) {
        isModel1018 = true;
        hasCfs = true;
        hasBeltTension = true;
    }
    checkUpdateFlag = start.upgradeRemind;
    uiStart.firstStart = start.firstStart;
    uiStart.agreePrivacy = start.agreePrivacy;
    uiStart.upgradeRemind = start.upgradeRemind;
    uiStart.isQuarterTurned = start.isQuarterTurned;
    uiStart.model = start.model;
    uiStart.serverOption = start.serverOption;
    uiStart.zDirection = start.zDirection;
    switch (deviceModel - 1000) {
    case 3:
        MyStyleInit();
        UiInit(start);
        break;
    case 4:
        MyStyleInit();
        UiInit(start);
        break;
    case 13:
    case 14:
    case 15:
    case 17:
    case 18:
        MyStyleInit();
        UiInit(start);
        break;
    case 16:
        MyStyleInit();
        UiInit(start);
        break;
    default:
        MyStyleInit();
        UiInit(start);
        break;
    case 2:
        break;
    }
    logcImpl(1, "custom/custom.c:391", "UI init open the screen light");
    SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 1, "2");
}

bool IsFactoryTest(void)
{
    if (!factoryTestRead) {
        factoryTestRead = true;
        if (access(FileManagerGetTmpFactoryTestPath(), F_OK) == 0) {
            factoryTest = true;
        } else {
            factoryTest = false;
        }
    }
    return factoryTest;
}

bool IsMachineTest(void)
{
    if (!machineTestRead) {
        machineTestRead = true;
        if (access(FileManagerGetTmpMachineTestPath(), F_OK) == 0) {
            machineTest = true;
        } else {
            machineTest = false;
        }
    }
    return machineTest;
}

bool IsMachineBeltTest(void)
{
    if (!beltTestRead) {
        beltTestRead = true;
        if (access(FileManagerGetTmpMachineBeltTestPath(), F_OK) == 0) {
            beltTest = true;
        } else {
            beltTest = false;
        }
    }
    return beltTest;
}

bool IsPrintActive(void)
{
    if (systemState.printState == 1 || systemState.printState == 2) {
        return true;
    }
    return false;
}

bool IsPrintIdle(void)
{
    if (systemState.printState == 0 || systemState.printState == 3 || systemState.printState == 4 ||
        systemState.printState == 5) {
        return true;
    }
    return false;
}

bool IsPrintPaused(void)
{
    if (systemState.printState == 2) {
        return true;
    }
    return false;
}

static void EndMonkeyTest(lv_timer_t *timer)
{
    lv_monkey_t *test = timer->user_data;
    if (test != NULL) {
        lv_monkey_set_enable(test, false);
        logcImpl(1, "custom/custom.c:498", "Monkey test completed");
        ErrorInfo info = {0};
        snprintf(info.title, sizeof(info.title), "%s", "Monkey test");
        snprintf(info.text, sizeof(info.text), "%s", "Monkey test completed");
        snprintf(info.buttons[0], sizeof(info.buttons[0]), "%s", "OK");
        info.code = 0;
        ShowErrorMsgbox(info);
    }
    lv_timer_del(timer);
}

void StartMonkeyTest(void)
{
    char path[4096] = {0};
    snprintf(path, sizeof(path), "%s/%s/%s/%s", FileManagerGetMntExUDISKPath(), "/cxsw_auto_test", "/ui",
             "monkey_test_config");
    if (access(path, F_OK) != 0) {
        logcImpl(1, "custom/custom.c:530", "Monkey config file not found: %s", path);
        return;
    }
    int duration = 0;
    int min = 0;
    int max = 0;
    struct json_object *config = json_object_from_file(path);
    if (config != NULL) {
        struct json_object *range = SystemCmdJsonGet(config, "period_range", json_type_object);
        if (range != NULL) {
            struct json_object *least = SystemCmdJsonGet(range, "min", json_type_int);
            if (least != NULL) {
                min = json_object_get_int(least);
            }
            struct json_object *most = SystemCmdJsonGet(range, "max", json_type_int);
            if (most != NULL) {
                max = json_object_get_int(most);
            }
        }
        struct json_object *length = SystemCmdJsonGet(config, "duration", json_type_int);
        if (length != NULL) {
            duration = json_object_get_int(length);
        }
    }
    lv_monkey_config_t settings;
    if (duration > 0 && min > 0 && max > 0) {
        if (monkeyTest != NULL) {
            if (lv_monkey_get_enable(monkeyTest)) {
                logcImpl(1, "custom/custom.c:563", "Monkey test already running");
                ShowMsgbox("Monkey test already running", NULL, 1000, lv_layer_top());
                return;
            }
            lv_monkey_del(monkeyTest);
            monkeyTest = NULL;
        }
        lv_monkey_config_init(&settings);
        settings.type = LV_INDEV_TYPE_POINTER;
        settings.period_range.min = min;
        settings.period_range.max = max;
        monkeyTest = lv_monkey_create(&settings);
        lv_monkey_set_enable(monkeyTest, true);
        lv_timer_create(EndMonkeyTest, duration * 60000, monkeyTest);
        system("killall -9 Monitor");
    } else {
        logcImpl(1, "custom/custom.c:589", "Invalid monkey test configuration: duration=%d, min=%d, max=%d", duration, min,
                 max);
    }
}
