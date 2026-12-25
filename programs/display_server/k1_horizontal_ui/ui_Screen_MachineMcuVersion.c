/* k1_horizontal_ui/ui_Screen_MachineMcuVersion.c of display-server 1.1.8.0 (0xa3cc0-0xa8678). GPLv3. */
#include "ui_Screen_MachineMcuVersion.h"

#include <stdio.h>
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
#include "ui_Screen_MachineTest.h"

static void *unused1 __attribute__((unused));
static lv_obj_t *panelPage;
static lv_obj_t *panelList;
static lv_obj_t *buttonMotors;
static lv_obj_t *labelMotors;
static lv_obj_t *panelMotors;
static lv_obj_t *labelMotorsTitle;
static lv_obj_t *labelMotorVersion[4];
static lv_obj_t *labelMotorsResult;
static lv_obj_t *buttonMcus;
static lv_obj_t *labelMcus;
static lv_obj_t *panelMcus;
static lv_obj_t *labelMcuName[3];
static lv_obj_t *labelMcuVersion[3];
static lv_obj_t *labelMcusResult;
static lv_obj_t *buttonBelts;
static lv_obj_t *labelBelts;
static lv_obj_t *panelBelts;
static lv_obj_t *labelBeltsTitle;
static lv_obj_t *labelBeltVersion[2];
static lv_obj_t *labelBeltsResult;
static lv_obj_t *buttonRfid;
static lv_obj_t *labelRfid;
static lv_obj_t *panelRfid;
static lv_obj_t *labelRfidTitle;
static lv_obj_t *labelRfidVersion;
static lv_obj_t *labelRfidResult;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *labelLast;
static lv_obj_t *labelPass;
static lv_obj_t *buttonPass;
static lv_obj_t *labelFail;
static lv_obj_t *buttonFail;
static unsigned char shownPanels;
static unsigned char motorCount;
static unsigned char rfidCount;
static unsigned char beltCount;
static unsigned char mcuCount;
static int unusedCount __attribute__((unused)) = 1;
static char mcuNames[3][40] = {"(下位机主板) mcu0版本:", "(喷头主板) noz0版本:", "(挤出机电机主板) extruder版本:"};

static void ForgetPage(void);
static void ReadLastState(void);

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

static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, 160, 59);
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

void AskLaserVersion(void)
{
    DisStartLaserTest(9);
}

void MachineMcuVersionShowLaser(const char *version)
{
    if (panelPage == NULL || version == NULL) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:149", "laser version=%s\n", version);
}

static void ShowMcuVersions(void)
{
    if (panelPage == NULL) {
        return;
    }
    struct json_object *root = json_object_from_file(FileManagerGetMcuVersionPath());
    if (root != NULL) {
        struct json_object *mcu = json_object_object_get(root, "mcu0");
        if (mcu != NULL) {
            const char *text = NULL;
            struct json_object *version = json_object_object_get(mcu, "version");
            text = json_object_get_string(version);
            if (text != NULL && labelMcuVersion[0] != NULL) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:168", "mcu0 version=%s\n", text);
                lv_label_set_text_fmt(labelMcuVersion[0], "%s", text);
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:170", "----mcu0 version label real text %s",
                         lv_label_get_text(labelMcuVersion[0]));
                if (*text != '\0') {
                    mcuCount++;
                }
            }
        }
        struct json_object *nozzle = json_object_object_get(root, "noz0");
        if (nozzle != NULL) {
            const char *text = NULL;
            struct json_object *version = json_object_object_get(nozzle, "version");
            text = json_object_get_string(version);
            if (text != NULL && labelMcuVersion[1] != NULL) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:181", "noz0 version=%s\n", text);
                lv_label_set_text_fmt(labelMcuVersion[1], "%s", text);
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:183", "----noz0 version label real text %s",
                         lv_label_get_text(labelMcuVersion[1]));
                if (*text != '\0') {
                    mcuCount++;
                }
            }
        }
        struct json_object *extruder = json_object_object_get(root, "extruder");
        if (extruder != NULL) {
            const char *text = NULL;
            struct json_object *version = json_object_object_get(extruder, "version");
            text = json_object_get_string(version);
            if (text != NULL && labelMcuVersion[2] != NULL) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:194", "extrude version=%s\n", text);
                lv_label_set_text_fmt(labelMcuVersion[2], "%s", text);
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:196",
                         "----extrude version label real text %s", lv_label_get_text(labelMcuVersion[2]));
                if (*text != '\0') {
                    mcuCount++;
                }
            }
        }
    }
}

static void ShowBoardVersions(void)
{
    struct json_object *root = json_object_from_file(FileManagerGet485McuVersionPath());
    if (root != NULL) {
        struct json_object *motors = json_object_object_get(root, "Motors");
        if (motors != NULL && json_object_get_type(motors) == json_type_array) {
            int count = json_object_array_length(motors);
            for (int i = 0; i < count; i++) {
                char text[256] = {0};
                struct json_object *item = json_object_array_get_idx(motors, i);
                struct json_object *version = json_object_object_get(item, "version");
                const char *motorVersion = json_object_get_string(version);
                struct json_object *addr = json_object_object_get(item, "addr");
                const char *motorAddress = json_object_get_string(addr);
                if (motorVersion != NULL && motorAddress != NULL && labelMotorVersion[i] != NULL) {
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:224",
                             "motorsVerStr = %s, motorsAddrStr = %s\n", motorVersion, motorAddress);
                    sprintf(text, "#FFFFFF %s ##17CC5F  %s#", motorVersion, motorAddress);
                    lv_label_set_text_fmt(labelMotorVersion[i], "%s", text);
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:227",
                             "----motors_xyz version %d result label real text %s", i,
                             lv_label_get_text(labelMotorVersion[i]));
                    if (*motorVersion != '\0' && *motorAddress != '\0') {
                        motorCount++;
                    }
                }
            }
        }
        struct json_object *belts = json_object_object_get(root, "Belts");
        if (belts != NULL && json_object_get_type(belts) == json_type_array) {
            int count = json_object_array_length(belts);
            for (int i = 0; i < count; i++) {
                char text[256] = {0};
                struct json_object *item = json_object_array_get_idx(belts, i);
                struct json_object *version = json_object_object_get(item, "version");
                const char *beltVersion = json_object_get_string(version);
                struct json_object *addr = json_object_object_get(item, "addr");
                const char *beltAddress = json_object_get_string(addr);
                if (beltVersion != NULL && beltAddress != NULL && labelBeltVersion[i] != NULL) {
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:248",
                             "beltsVerStr = %s, beltsAddrStr = %s\n", beltVersion, beltAddress);
                    sprintf(text, "#FFFFFF %s ##17CC5F  %s#", beltVersion, beltAddress);
                    lv_label_set_text_fmt(labelBeltVersion[i], "%s", text);
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:251",
                             "----belts version %d result label real text %s", i,
                             lv_label_get_text(labelBeltVersion[i]));
                    if (*beltVersion != '\0' && *beltAddress != '\0') {
                        beltCount++;
                    }
                }
            }
        }
        struct json_object *rfids = json_object_object_get(root, "RFIDs");
        if (rfids != NULL && json_object_get_type(rfids) == json_type_array) {
            int count = json_object_array_length(rfids);
            for (int i = 0; i < count; i++) {
                char text[256] = {0};
                struct json_object *item = json_object_array_get_idx(rfids, i);
                struct json_object *version = json_object_object_get(item, "version");
                const char *rfidVersion = json_object_get_string(version);
                struct json_object *addr = json_object_object_get(item, "addr");
                const char *rfidAddress = json_object_get_string(addr);
                if (rfidVersion != NULL && rfidAddress != NULL && labelRfidVersion != NULL) {
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:271",
                             "rfidVerStr = %s, rfidAddrStr = %s\n", rfidVersion, rfidAddress);
                    sprintf(text, "#FFFFFF %s ##17CC5F  %s#", rfidVersion, rfidAddress);
                    lv_label_set_text_fmt(labelRfidVersion, "%s", text);
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:274",
                             "----rfid version %d result label real text %s", i, lv_label_get_text(labelRfidVersion));
                    if (*rfidVersion != '\0' && *rfidAddress != '\0') {
                        rfidCount++;
                    }
                }
            }
        }
    }
    json_object_put(root);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:284", "query MCU version end\n");
}

static void ui_event_page(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        unsigned short button = (uintptr_t)lv_event_get_user_data(e);
        switch (button) {
        case 'M': {
            lv_obj_clear_flag(panelMotors, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelMcus, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelBelts, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelRfid, LV_OBJ_FLAG_HIDDEN);
            shownPanels |= 1;
            int motorsWanted = 0;
            if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
                motorsWanted = 2;
            } else {
                motorsWanted = 4;
            }
            if (motorsWanted <= motorCount) {
                if (labelMotorsResult != NULL) {
                    lv_label_set_text_fmt(labelMotorsResult, "结果: #108020 %s #", "通过");
                }
                if (buttonMotors != NULL) {
                    lv_obj_set_style_bg_color(buttonMotors, lv_color_hex(0x108020), LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            } else {
                if (labelMotorsResult != NULL) {
                    lv_label_set_text_fmt(labelMotorsResult, "结果: #FF1030 %s #", "不通过");
                }
                if (buttonMotors != NULL) {
                    lv_obj_set_style_bg_color(buttonMotors, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            }
            break;
        }
        case 'N':
            lv_obj_add_flag(panelMotors, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelMcus, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelBelts, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelRfid, LV_OBJ_FLAG_HIDDEN);
            shownPanels |= 2;
            if (mcuCount > 2) {
                if (labelMcusResult != NULL) {
                    lv_label_set_text_fmt(labelMcusResult, "结果: #108020 %s #", "通过");
                }
                if (buttonMcus != NULL) {
                    lv_obj_set_style_bg_color(buttonMcus, lv_color_hex(0x108020), LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            } else {
                if (labelMcusResult != NULL) {
                    lv_label_set_text_fmt(labelMcusResult, "结果: #FF1030 %s #", "不通过");
                }
                if (buttonMcus != NULL) {
                    lv_obj_set_style_bg_color(buttonMcus, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            }
            break;
        case 'B': {
            lv_obj_add_flag(panelMotors, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelMcus, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelBelts, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelRfid, LV_OBJ_FLAG_HIDDEN);
            shownPanels |= 4;
            int beltsWanted = 0;
            if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
                beltsWanted = 0;
            } else {
                beltsWanted = 2;
            }
            if (beltsWanted <= beltCount) {
                if (labelBeltsResult != NULL) {
                    lv_label_set_text_fmt(labelBeltsResult, "结果: #108020 %s #", "通过");
                }
                if (buttonBelts != NULL) {
                    lv_obj_set_style_bg_color(buttonBelts, lv_color_hex(0x108020), LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            } else {
                if (labelBeltsResult != NULL) {
                    lv_label_set_text_fmt(labelBeltsResult, "结果: #FF1030 %s #", "不通过");
                }
                if (buttonBelts != NULL) {
                    lv_obj_set_style_bg_color(buttonBelts, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            }
            break;
        }
        case 'F': {
            lv_obj_add_flag(panelMotors, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelMcus, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelBelts, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelRfid, LV_OBJ_FLAG_HIDDEN);
            shownPanels |= 8;
            int rfidWanted = 0;
            if (deviceModel == 1015 || deviceModel == 1017) {
                rfidWanted = 0;
            } else {
                rfidWanted = 1;
            }
            if (rfidWanted <= rfidCount) {
                if (labelRfidResult != NULL) {
                    lv_label_set_text_fmt(labelRfidResult, "结果: #108020 %s #", "通过");
                }
                if (buttonRfid != NULL) {
                    lv_obj_set_style_bg_color(buttonRfid, lv_color_hex(0x108020), LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            } else {
                if (labelRfidResult != NULL) {
                    lv_label_set_text_fmt(labelRfidResult, "结果: #FF1030 %s #", "不通过");
                }
                if (buttonRfid != NULL) {
                    lv_obj_set_style_bg_color(buttonRfid, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            }
            break;
        }
        case 'R':
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:419", "return\n");
            if (panelPage != NULL) {
                lv_obj_del(panelPage);
                panelPage = NULL;
                shownPanels = 0;
                ForgetPage();
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:425", "ui_machine_mcu_version finished\n");
            }
            break;
        default:
            break;
        }
        logcImpl(
            1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:431",
            "test_mcu_all:%d,belt_mcu_ver_count=%d,moter_mcu_ver_count=%d,mcus_ver_count=%d,rfid_mcu_ver_count=%d\n",
            shownPanels, beltCount, motorCount, mcuCount, rfidCount);
        unsigned char allPanels = 0;
        if (deviceModel == 1015) {
            allPanels = 3;
        } else if (deviceModel == 1017) {
            allPanels = 3;
        } else if (deviceModel == 1014) {
            allPanels = 11;
        } else {
            allPanels = 15;
        }
        if ((shownPanels & 15) == allPanels) {
            if (deviceModel == 1015 || deviceModel == 1017) {
                if (motorCount > 1 && mcuCount > 2) {
                    ShowTestResult(TEST_MCU_VERSIONS, TEST_PASSED);
                    SaveTestResult(TEST_MCU_VERSIONS, TEST_PASSED);
                } else {
                    ShowTestResult(TEST_MCU_VERSIONS, TEST_FAILED);
                    SaveTestResult(TEST_MCU_VERSIONS, TEST_FAILED);
                }
            } else if (deviceModel == 1014) {
                if (motorCount > 1 && mcuCount > 2 && rfidCount != 0) {
                    ShowTestResult(TEST_MCU_VERSIONS, TEST_PASSED);
                    SaveTestResult(TEST_MCU_VERSIONS, TEST_PASSED);
                } else {
                    ShowTestResult(TEST_MCU_VERSIONS, TEST_FAILED);
                    SaveTestResult(TEST_MCU_VERSIONS, TEST_FAILED);
                }
            } else {
                if (beltCount > 1 && motorCount > 3 && mcuCount > 2 && rfidCount != 0) {
                    ShowTestResult(TEST_MCU_VERSIONS, TEST_PASSED);
                    SaveTestResult(TEST_MCU_VERSIONS, TEST_PASSED);
                } else {
                    ShowTestResult(TEST_MCU_VERSIONS, TEST_FAILED);
                    SaveTestResult(TEST_MCU_VERSIONS, TEST_FAILED);
                }
            }
            if (buttonBack != NULL) {
                lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
            }
        }
    }
}

static void ui_event_buttonPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_MCU_VERSIONS, TEST_PASSED);
        SaveTestResult(TEST_MCU_VERSIONS, TEST_PASSED);
    }
}

static void ui_event_buttonFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_MCU_VERSIONS, TEST_FAILED);
        SaveTestResult(TEST_MCU_VERSIONS, TEST_FAILED);
    }
}

void ui_machine_mcu_version_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:529", "ui_machine_mcu_version_init\n");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "a");
    shownPanels = 0;
    motorCount = 0;
    rfidCount = 0;
    beltCount = 0;
    mcuCount = 0;
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelList = lv_obj_create(panelPage);
    lv_obj_set_size(panelList, 800, 420);
    lv_obj_set_style_bg_color(panelList, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelList, 38, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelList, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_flex_main_place(panelList, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(panelList, 40, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(panelList, 30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_layout(panelList, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelList, LV_ALIGN_TOP_MID, 0, 100);
    buttonMotors = lv_btn_create(panelList);
    lv_obj_set_size(buttonMotors, 180, 60);
    lv_obj_align_to(buttonMotors, panelList, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(buttonMotors, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonMotors, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonMotors, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonMotors, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonMotors, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonMotors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonMotors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonMotors, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonMotors, lv_color_hex(0x7A92AC), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonMotors, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonMotors, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelMotors = CreateTestLabel(buttonMotors, "Motors版本", lv_font25.font, lv_color_white(), 9, buttonMotors, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:582", "----motors xyz btn real text %s",
             lv_label_get_text(labelMotors));
    panelMotors = lv_obj_create(panelPage);
    lv_obj_set_size(panelMotors, 800, 320);
    lv_obj_add_flag(panelMotors, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(panelMotors, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelMotors, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelMotors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelMotors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelMotors, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelMotors, 38, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelMotors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelMotors, LV_ALIGN_BOTTOM_MID, 0, 0);
    labelMotorsTitle = CreateTestLabel(panelMotors, "MotorXYZ版本:", lv_font25.font, lv_color_hex(0x1BBACB), 1,
                                       panelMotors, 0, 20);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:597", "----motors xyz version title label real text %s",
             lv_label_get_text(labelMotorsTitle));
    for (int i = 0; (unsigned int)i <= 3; i++) {
        labelMotorVersion[i] = CreateTestLabel(panelMotors, " ", lv_font25.font, lv_color_white(), 9, panelMotors, 0,
                                               0);
        lv_obj_set_size(labelMotorVersion[i], 400, 50);
        lv_label_set_recolor(labelMotorVersion[i], 1);
        lv_obj_align_to(labelMotorVersion[i], labelMotorsTitle, LV_ALIGN_OUT_RIGHT_MID, 10, i * 50 + 10);
        lv_obj_set_style_text_align(labelMotorVersion[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    labelMotorsResult = lv_label_create(panelMotors);
    lv_label_set_text(labelMotorsResult, "结果：");
    lv_obj_set_size(labelMotorsResult, 200, 32);
    lv_obj_set_style_text_font(labelMotorsResult, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelMotorsResult, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelMotorsResult, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelMotorsResult, 1);
    lv_obj_set_align(labelMotorsResult, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_y(labelMotorsResult, -20);
    buttonMcus = lv_btn_create(panelList);
    lv_obj_set_size(buttonMcus, 120, 60);
    lv_obj_align_to(buttonMcus, panelList, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(buttonMcus, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonMcus, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonMcus, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonMcus, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonMcus, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonMcus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonMcus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonMcus, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonMcus, lv_color_hex(0x7A92AC), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonMcus, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonMcus, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelMcus = CreateTestLabel(buttonMcus, "MCU版本", lv_font25.font, lv_color_white(), 9, buttonMcus, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:636", "----mcus btn real text %s",
             lv_label_get_text(labelMcus));
    panelMcus = lv_obj_create(panelPage);
    lv_obj_set_size(panelMcus, 800, 320);
    lv_obj_add_flag(panelMcus, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(panelMcus, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelMcus, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelMcus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelMcus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelMcus, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelMcus, 38, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelMcus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelMcus, LV_ALIGN_BOTTOM_MID, 0, 0);
    labelMcusResult = lv_label_create(panelMcus);
    lv_label_set_text(labelMcusResult, "结果：");
    lv_obj_set_size(labelMcusResult, 200, 32);
    lv_obj_set_style_text_font(labelMcusResult, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelMcusResult, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelMcusResult, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelMcusResult, 1);
    lv_obj_set_align(labelMcusResult, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_y(labelMcusResult, -20);
    for (int i = 0; (unsigned int)i <= 2; i++) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:662", "----mcus version item text %s", mcuNames[i]);
        labelMcuName[i] = CreateTestLabel(panelMcus, mcuNames[i], lv_font25.font, lv_color_hex(0x1BBACB), 9, panelMcus,
                                          -100, -50);
        lv_obj_set_size(labelMcuName[i], 355, 50);
        lv_obj_align_to(labelMcuName[i], panelMcus, LV_ALIGN_LEFT_MID, -30, i * 70 - 106);
        lv_obj_set_style_text_align(labelMcuName[i], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:668", "----mcus version item real text %s",
                 lv_label_get_text(labelMcuName[i]));
        labelMcuVersion[i] = CreateTestLabel(panelMcus, " ", lv_font25.font, lv_color_white(), 9, panelMcus, -60, -50);
        lv_obj_set_size(labelMcuVersion[i], 400, 50);
        lv_obj_align_to(labelMcuVersion[i], labelMcuName[i], LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        lv_obj_set_style_text_align(labelMcuVersion[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_recolor(labelMcuVersion[i], 1);
    }
    buttonBelts = lv_btn_create(panelList);
    lv_obj_set_size(buttonBelts, 110, 60);
    if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
        lv_obj_add_flag(buttonBelts, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_align_to(buttonBelts, panelList, LV_ALIGN_CENTER, 0, 0);
    }
    lv_obj_add_flag(buttonBelts, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBelts, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBelts, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBelts, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBelts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBelts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBelts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonBelts, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonBelts, lv_color_hex(0x7A92AC), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonBelts, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonBelts, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelBelts = CreateTestLabel(buttonBelts, "Belts版本", lv_font25.font, lv_color_white(), 9, buttonBelts, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:704", "----belts version btn real text %s",
             lv_label_get_text(labelBelts));
    panelBelts = lv_obj_create(panelPage);
    lv_obj_set_size(panelBelts, 800, 320);
    lv_obj_add_flag(panelBelts, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(panelBelts, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBelts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBelts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBelts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBelts, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBelts, 38, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBelts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelBelts, LV_ALIGN_BOTTOM_MID, 0, 0);
    labelBeltsResult = lv_label_create(panelBelts);
    lv_label_set_text(labelBeltsResult, "结果：");
    lv_obj_set_size(labelBeltsResult, 200, 32);
    lv_obj_set_style_text_font(labelBeltsResult, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBeltsResult, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBeltsResult, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelBeltsResult, 1);
    lv_obj_set_align(labelBeltsResult, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_y(labelBeltsResult, -20);
    labelBeltsTitle = CreateTestLabel(panelBelts, "Belts版本:", lv_font25.font, lv_color_hex(0x1BBACB), 1, panelMotors,
                                      0, 20);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:728", "----belts version title real text %s",
             lv_label_get_text(labelBeltsTitle));
    for (int i = 0; (unsigned int)i <= 1; i++) {
        labelBeltVersion[i] = CreateTestLabel(panelBelts, " ", lv_font25.font, lv_color_white(), 9, panelBelts, 0, 0);
        lv_obj_set_size(labelBeltVersion[i], 400, 50);
        lv_label_set_recolor(labelBeltVersion[i], 1);
        lv_obj_align_to(labelBeltVersion[i], labelBeltsTitle, LV_ALIGN_OUT_RIGHT_MID, 10, i * 50 + 10);
        lv_obj_set_style_text_align(labelBeltVersion[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    buttonRfid = lv_btn_create(panelList);
    lv_obj_set_size(buttonRfid, 110, 60);
    if (deviceModel == 1015 || deviceModel == 1017) {
        lv_obj_add_flag(buttonRfid, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_align_to(buttonRfid, panelList, LV_ALIGN_CENTER, 0, 0);
    }
    lv_obj_add_flag(buttonRfid, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonRfid, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonRfid, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRfid, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRfid, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonRfid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonRfid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonRfid, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonRfid, lv_color_hex(0x7A92AC), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonRfid, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonRfid, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelRfid = CreateTestLabel(buttonRfid, "Rfid版本", lv_font25.font, lv_color_white(), 9, buttonRfid, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:765", "----rfid version btn real text %s",
             lv_label_get_text(labelRfid));
    panelRfid = lv_obj_create(panelPage);
    lv_obj_set_size(panelRfid, 800, 300);
    lv_obj_add_flag(panelRfid, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(panelRfid, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRfid, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelRfid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRfid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelRfid, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelRfid, 38, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRfid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelRfid, LV_ALIGN_BOTTOM_MID, 0, 0);
    labelRfidResult = lv_label_create(panelRfid);
    lv_label_set_text(labelRfidResult, "结果：");
    lv_obj_set_size(labelRfidResult, 200, 32);
    lv_obj_set_style_text_font(labelRfidResult, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRfidResult, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRfidResult, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelRfidResult, 1);
    lv_obj_set_align(labelRfidResult, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_y(labelRfidResult, -20);
    labelRfidTitle = CreateTestLabel(panelRfid, "Rfid版本:", lv_font25.font, lv_color_hex(0x1BBACB), 1, panelMotors, 0,
                                     20);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:790", "----rfid version title real text %s",
             lv_label_get_text(labelRfidTitle));
    labelRfidVersion = CreateTestLabel(panelRfid, " ", lv_font25.font, lv_color_white(), 20, labelRfidTitle, 10, 0);
    lv_label_set_recolor(labelRfidVersion, 1);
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
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLast, -23);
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
    buttonTab = CreateTab(panelBar, buttonBack);
    labelTab = CreateLabelAt(buttonTab, "MCU版本", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0, 0);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    int w2 = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonBack);
    panelLine = lv_obj_create(panelBar);
    lv_obj_set_size(panelLine, w2, 2);
    lv_obj_set_pos(panelLine, 796 - w2 + 2, 57);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPass = lv_btn_create(panelBar);
    lv_obj_set_size(buttonPass, 130, 50);
    lv_obj_align_to(buttonPass, panelBar, LV_ALIGN_TOP_RIGHT, -20, 20);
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
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:875", "----pass btn text %s", textTestPassed);
    labelPass = CreateTestLabel(buttonPass, textTestPassed, lv_font25.font, lv_color_white(), 9, buttonPass, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:878", "----pass btn real text %s",
             lv_label_get_text(labelPass));
    buttonFail = lv_btn_create(panelPage);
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
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:893", "----fail btn text %s", textTestFailed);
    labelFail = CreateTestLabel(buttonFail, textTestFailed, lv_font25.font, lv_color_white(), 9, buttonFail, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:896", "----fail btn real text %s",
             lv_label_get_text(labelFail));
    lv_obj_add_state(buttonFail, LV_STATE_DISABLED);
    lv_obj_add_state(buttonPass, LV_STATE_DISABLED);
    lv_obj_add_flag(buttonFail, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(buttonPass, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(buttonMotors, ui_event_page, LV_EVENT_CLICKED, (void *)77);
    lv_obj_add_event_cb(buttonMcus, ui_event_page, LV_EVENT_CLICKED, (void *)78);
    lv_obj_add_event_cb(buttonBelts, ui_event_page, LV_EVENT_CLICKED, (void *)66);
    lv_obj_add_event_cb(buttonRfid, ui_event_page, LV_EVENT_CLICKED, (void *)70);
    lv_obj_add_event_cb(buttonBack, ui_event_page, LV_EVENT_CLICKED, (void *)82);
    lv_obj_add_event_cb(buttonPass, ui_event_buttonPass, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonFail, ui_event_buttonFail, LV_EVENT_CLICKED, NULL);
    ShowBoardVersions();
    ShowMcuVersions();
    ReadLastState();
}

static void ForgetPage(void)
{
    panelPage = NULL;
    panelList = NULL;
    buttonMotors = NULL;
    labelMotors = NULL;
    panelMotors = NULL;
    labelMotorsTitle = NULL;
    int count = 4;
    for (int i = 0; i < count; i++) {
        labelMotorVersion[i] = NULL;
    }
    buttonMcus = NULL;
    labelMcus = NULL;
    panelMcus = NULL;
    count = 3;
    for (int i = 0; i < count; i++) {
        labelMcuName[i] = NULL;
    }
    count = 3;
    for (int i = 0; i < count; i++) {
        labelMcuVersion[i] = NULL;
    }
    buttonBelts = NULL;
    labelBelts = NULL;
    panelBelts = NULL;
    labelBeltsTitle = NULL;
    count = 2;
    for (int i = 0; i < count; i++) {
        labelBeltVersion[i] = NULL;
    }
    buttonRfid = NULL;
    labelRfid = NULL;
    panelRfid = NULL;
    labelRfidTitle = NULL;
    labelRfidVersion = NULL;
    panelBar = NULL;
    buttonBack = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    panelLine = NULL;
    labelMotorsResult = NULL;
    labelMcusResult = NULL;
    labelBeltsResult = NULL;
    labelRfidResult = NULL;
    labelLast = NULL;
    labelPass = NULL;
    buttonPass = NULL;
    labelFail = NULL;
    buttonFail = NULL;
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
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineMcuVersion.c:1064", "mcu version can not find,result: %d", 0);
        ShowLastState(TEST_OPEN);
        return;
    }
    struct json_object *root = json_object_from_file(FileManagerGetMachineTestInfoPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *mcuVer = json_object_object_get(root, "McuVer");
        if (mcuVer != NULL && json_object_is_type(mcuVer, json_type_int)) {
            int state = json_object_get_int(mcuVer);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}
