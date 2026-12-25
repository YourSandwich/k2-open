/* k1_horizontal_ui/ui_Screen_MachineTest.c of display-server 1.1.8.0 (0xb802c-0xbc608). GPLv3. */
#include "ui_Screen_MachineTest.h"

#include <stdio.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "logc.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "ui_Screen_HotBedManualAdjust.h"
#include "ui_Screen_LaserPressureTest.h"
#include "ui_Screen_LaserTest.h"
#include "ui_Screen_MachineAxisTwistPres.h"
#include "ui_Screen_MachineBeltAutoTension.h"
#include "ui_Screen_MachineBeltMdl.h"
#include "ui_Screen_MachineCameraFlowDetect.h"
#include "ui_Screen_MachineCleanNozzle.h"
#include "ui_Screen_MachineCutDubug.h"
#include "ui_Screen_MachineErrorRecords.h"
#include "ui_Screen_MachineMcuVersion.h"
#include "ui_Screen_MachineNozzlePressure.h"
#include "ui_Screen_MachinePrintRecordsTest.h"
#include "ui_Screen_MachineRFID_Test.h"
#include "ui_Screen_MachineScanGunSnNum.h"
#include "ui_Screen_MachineSwitchAxisZ.h"
#include "ui_Screen_Widgets.h"

// what has to pass before the records are cleared and the serial number is read
#define FIRST_TESTS                                                                                                    \
    (1 << TEST_MCU_VERSIONS | 1 << TEST_BELTS | 1 << TEST_CUTTER | 1 << TEST_CAMERAS | 1 << TEST_AXIS_Z |              \
     1 << TEST_BELT_TENSION | 1 << TEST_RFID)

const char textTestFailed[] = "失败";
const char textTestPassed[] = "通过";
lv_obj_t *ui_Screen_MachineTest = NULL;
static lv_obj_t *panelTests;
static void *unused1[2] __attribute__((unused));
static lv_obj_t *buttonCameras;
static lv_obj_t *labelCameras;
static lv_obj_t *buttonLeave;
static lv_obj_t *labelLeave;
static void *unused2[2] __attribute__((unused));
static lv_obj_t *buttonMcuVersions;
static lv_obj_t *labelMcuVersions;
static void *unused3[2] __attribute__((unused));
static lv_obj_t *buttonSerialNumber;
static lv_obj_t *labelSerialNumber;
static void *unused4[2] __attribute__((unused));
static lv_obj_t *buttonBelts;
static lv_obj_t *labelBelts;
static lv_obj_t *buttonCutter;
static lv_obj_t *labelCutter;
static lv_obj_t *buttonNozzlePressure;
static lv_obj_t *labelNozzlePressure;
static void *unused5[2] __attribute__((unused));
static lv_obj_t *buttonClearRecords;
static lv_obj_t *labelClearRecords;
static void *unused6[2] __attribute__((unused));
static lv_obj_t *buttonCleanNozzle;
static lv_obj_t *labelCleanNozzle;
static lv_obj_t *buttonBedLevelling;
static lv_obj_t *labelBedLevelling;
static lv_obj_t *buttonStrainGauges;
static lv_obj_t *labelStrainGauges;
static lv_obj_t *buttonAxisZ;
static lv_obj_t *labelAxisZ;
static lv_obj_t *buttonBeltTension;
static lv_obj_t *labelBeltTension;
static lv_obj_t *buttonRfid;
static lv_obj_t *labelRfid;
static lv_obj_t *buttonPrintRecords;
static lv_obj_t *labelPrintRecords;
static lv_obj_t *buttonErrorRecords;
static lv_obj_t *labelErrorRecords;
static unsigned short testsPassed;

static void EnableLastSteps(char isEnabled);

lv_obj_t *CreateTestLabel(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color,
                          unsigned char align, const lv_obj_t *base, int x, int y)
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

void ui_event_laserTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_laser_test_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonCameras(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_camera_flow_test_init(ui_Screen_MachineTest);
    }
}

void ui_event_laserFlowTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_laser_flow_test_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonMcuVersions(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_mcu_version_init(ui_Screen_MachineTest);
    }
}

static void ClearRecords(void)
{
    PlayTouchTone(1);
    char cmd[256] = {0};
    char output[256] = {0};
    snprintf(cmd, sizeof(cmd), "rm -rf %s", FileManagerGetUserDataNotDeletedPath());
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineTest.c:164", "delete user data file fail !!\n");
        CloseSelftestMsgbox();
        ShowMsgbox("删除失败", NULL, 1000, lv_scr_act());
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineTest.c:170", "delete user data file success !!\n");
        CloseSelftestMsgbox();
        ShowMsgbox("删除成功", NULL, 1000, lv_scr_act());
    }
}

static void CloseQuestion(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void ui_event_buttonClearRecords(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        void (*actions[2])(void) = {CloseQuestion, ClearRecords};
        ShowSelftestMsgbox("温馨提示", "是否要清除使用记录", "取消", "确认", actions);
    }
}

static void ui_event_buttonSerialNumber(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_scan_gun_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonBelts(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_belt_mdl_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonCutter(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_cut_debug_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonNozzlePressure(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_nozzle_pressure_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonBedLevelling(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_hot_bed_manual_adjust_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonStrainGauges(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_axiswist_pres_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonCleanNozzle(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_clean_nozzle_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonAxisZ(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_switch_axis_z_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonBeltTension(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_belt_auto_tension_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonRfid(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (deviceModel == 1015 || deviceModel == 1017) {
            MachineRFID_TestReset();
        }
        ui_rfid_test_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonPrintRecords(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_print_records_init(ui_Screen_MachineTest);
    }
}

static void ui_event_buttonErrorRecords(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ui_machine_error_records_init(ui_Screen_MachineTest);
    }
}

static void ColorButton(lv_obj_t *button, TestResult result)
{
    if (button == NULL) {
        return;
    }
    lv_color_t color = lv_color_hex(0x50535A);
    switch (result) {
    case TEST_PASSED:
        color = lv_color_hex(0x108020);
        break;
    case TEST_FAILED:
        color = lv_color_hex(0xFF1030);
        break;
    default:
        break;
    }
    lv_obj_set_style_bg_color(button, color, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void ShowTestResult(MachineTestItem test, TestResult result)
{
    lv_obj_t *button = NULL;
    switch (test) {
    case TEST_MCU_VERSIONS:
        button = buttonMcuVersions;
        break;
    case TEST_BED_LEVELLING:
        button = buttonBedLevelling;
        break;
    case TEST_BELTS:
        button = buttonBelts;
        break;
    case TEST_CUTTER:
        button = buttonCutter;
        break;
    case TEST_CAMERAS:
        button = buttonCameras;
        break;
    case TEST_NOZZLE_PRESSURE:
        button = buttonNozzlePressure;
        break;
    case TEST_STRAIN_GAUGES:
        button = buttonStrainGauges;
        break;
    case TEST_AXIS_Z:
        button = buttonAxisZ;
        break;
    case TEST_BELT_TENSION:
        button = buttonBeltTension;
        break;
    case TEST_RFID:
        button = buttonRfid;
        break;
    case TEST_PRINT_RECORDS:
        button = buttonPrintRecords;
        break;
    case TEST_CLEAN_NOZZLE:
        button = buttonCleanNozzle;
        break;
    default:
        break;
    }
    ColorButton(button, result);
    if (test <= TEST_CLEAN_NOZZLE) {
        testsPassed = result == TEST_PASSED ? 1 << test | testsPassed : testsPassed & ~(1 << test);
    }
    if ((testsPassed & FIRST_TESTS) == FIRST_TESTS) {
        EnableLastSteps(1);
    } else {
        EnableLastSteps(0);
    }
}

static void ReadLastState(void)
{
    ShowTestResult(TEST_MCU_VERSIONS, TEST_OPEN);
    ShowTestResult(TEST_BED_LEVELLING, TEST_OPEN);
    ShowTestResult(TEST_BELTS, TEST_OPEN);
    ShowTestResult(TEST_CUTTER, TEST_OPEN);
    ShowTestResult(TEST_CAMERAS, TEST_OPEN);
    ShowTestResult(TEST_NOZZLE_PRESSURE, TEST_OPEN);
    ShowTestResult(TEST_STRAIN_GAUGES, TEST_OPEN);
    ShowTestResult(TEST_AXIS_Z, TEST_OPEN);
    ShowTestResult(TEST_BELT_TENSION, TEST_OPEN);
    ShowTestResult(TEST_RFID, TEST_OPEN);
    ShowTestResult(TEST_PRINT_RECORDS, TEST_OPEN);
    ShowTestResult(TEST_CLEAN_NOZZLE, TEST_OPEN);
    if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
        ShowTestResult(TEST_BELTS, TEST_PASSED);
        ShowTestResult(TEST_BELT_TENSION, TEST_PASSED);
        ShowTestResult(TEST_AXIS_Z, TEST_PASSED);
    }
    if (deviceModel == 1017) {
        ShowTestResult(TEST_CAMERAS, TEST_PASSED);
        ShowTestResult(TEST_RFID, TEST_PASSED);
    }
    if (access(FileManagerGetMachineTestInfoPath(), F_OK) != 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineTest.c:434", "---------file : %s not exist",
                 FileManagerGetMachineTestInfoPath());
        return;
    }
    struct json_object *root = json_object_from_file(FileManagerGetMachineTestInfoPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *mcuVer = json_object_object_get(root, "McuVer");
        if (mcuVer != NULL && json_object_is_type(mcuVer, json_type_int)) {
            int result = json_object_get_int(mcuVer);
            ShowTestResult(0, result);
        }
        struct json_object *manualBed = json_object_object_get(root, "ManualBed");
        if (manualBed != NULL && json_object_is_type(manualBed, json_type_int)) {
            int result = json_object_get_int(manualBed);
            ShowTestResult(1, result);
        }
        struct json_object *belt = json_object_object_get(root, "Belt");
        if (belt != NULL && json_object_is_type(belt, json_type_int)) {
            int result = json_object_get_int(belt);
            ShowTestResult(2, result);
        }
        struct json_object *cutter = json_object_object_get(root, "Cutter");
        if (cutter != NULL && json_object_is_type(cutter, json_type_int)) {
            int result = json_object_get_int(cutter);
            ShowTestResult(3, result);
        }
        struct json_object *cameraFlow = json_object_object_get(root, "CameraFlow");
        if (cameraFlow != NULL && json_object_is_type(cameraFlow, json_type_int)) {
            int result = json_object_get_int(cameraFlow);
            ShowTestResult(4, result);
        }
        struct json_object *nozzlePressure = json_object_object_get(root, "NozzlePressure");
        if (nozzlePressure != NULL && json_object_is_type(nozzlePressure, json_type_int)) {
            int result = json_object_get_int(nozzlePressure);
            ShowTestResult(5, result);
        }
        struct json_object *strainGauge = json_object_object_get(root, "StrainGauge");
        if (strainGauge != NULL && json_object_is_type(strainGauge, json_type_int)) {
            int result = json_object_get_int(strainGauge);
            ShowTestResult(6, result);
        }
        struct json_object *axisZ = json_object_object_get(root, "AxisZ");
        if (axisZ != NULL && json_object_is_type(axisZ, json_type_int)) {
            int result = json_object_get_int(axisZ);
            ShowTestResult(7, result);
        }
        struct json_object *beltAutoTension = json_object_object_get(root, "BeltAutoTension");
        if (beltAutoTension != NULL && json_object_is_type(beltAutoTension, json_type_int)) {
            int result10 = json_object_get_int(beltAutoTension);
            ShowTestResult(8, result10);
        }
        struct json_object *rFID = json_object_object_get(root, "RFID");
        if (rFID != NULL && json_object_is_type(rFID, json_type_int)) {
            int result11 = json_object_get_int(rFID);
            ShowTestResult(9, result11);
        }
        struct json_object *printRecords = json_object_object_get(root, "PrintRecords");
        if (printRecords != NULL && json_object_is_type(printRecords, json_type_int)) {
            int result12 = json_object_get_int(printRecords);
            ShowTestResult(10, result12);
        }
        struct json_object *cleanNozzle = json_object_object_get(root, "CleanNozzle");
        if (cleanNozzle != NULL && json_object_is_type(cleanNozzle, json_type_int)) {
            int result13 = json_object_get_int(cleanNozzle);
            ShowTestResult(11, result13);
        }
        if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
            ShowTestResult(TEST_BELTS, TEST_PASSED);
            ShowTestResult(TEST_BELT_TENSION, TEST_PASSED);
            ShowTestResult(TEST_AXIS_Z, TEST_PASSED);
        }
        if (deviceModel == 1017) {
            ShowTestResult(TEST_CAMERAS, TEST_PASSED);
            ShowTestResult(TEST_RFID, TEST_PASSED);
        }
        json_object_put(root);
    }
    return;
}

int SaveTestResult(MachineTestItem test, TestResult result)
{
    signed char ret = -1;
    if (access(FileManagerGetProduceInfoPath(), F_OK) != 0) {
        char cmd[256] = {0};
        char output[256] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", FileManagerGetProduceInfoPath());
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineTest.c:541", "create factory product data dir fail !!\n");
            return ret;
        }
    }
    bool isChanged = false;
    struct json_object *root = json_object_from_file(FileManagerGetMachineTestInfoPath());
    if (root == NULL) {
        root = json_object_new_object();
        isChanged = true;
    }
    if (root == NULL) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineTest.c:558", "create machine test info file root obj fail !!\n");
        return ret;
    }
    const char *name = NULL;
    switch (test) {
    case TEST_MCU_VERSIONS:
        name = "McuVer";
        break;
    case TEST_BED_LEVELLING:
        name = "ManualBed";
        break;
    case TEST_BELTS:
        name = "Belt";
        break;
    case TEST_CUTTER:
        name = "Cutter";
        break;
    case TEST_CAMERAS:
        name = "CameraFlow";
        break;
    case TEST_NOZZLE_PRESSURE:
        name = "NozzlePressure";
        break;
    case TEST_STRAIN_GAUGES:
        name = "StrainGauge";
        break;
    case TEST_AXIS_Z:
        name = "AxisZ";
        break;
    case TEST_BELT_TENSION:
        name = "BeltAutoTension";
        break;
    case TEST_RFID:
        name = "RFID";
        break;
    case TEST_PRINT_RECORDS:
        name = "PrintRecords";
        break;
    case TEST_CLEAN_NOZZLE:
        name = "CleanNozzle";
    default:
        break;
    }
    signed char number = result;
    if (name != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineTest.c:608", "---------key %s, value %d", name, number);
        struct json_object *item = json_object_object_get(root, name);
        if (item != NULL) {
            json_object_set_int(item, number);
        } else {
            json_object_object_add(root, name, json_object_new_int(number));
        }
        ret = 0;
        isChanged = true;
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineTest.c:623", "---------not find item %d", test);
    }
    if (isChanged) {
        json_object_to_file_ext(FileManagerGetMachineTestInfoPath(), root, 2);
        ret = 1;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineTest.c:630", "--------save change");
    }
    json_object_put(root);
    return ret;
}

void MachineTestLoad(void)
{
    if (ui_Screen_MachineTest != NULL) {
        EnableLastSteps(0);
        testsPassed = 0;
        ReadLastState();
        lv_disp_load_scr(ui_Screen_MachineTest);
    }
}

static void LeaveMachineTest(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
    char text[8] = {0};
    snprintf(text, sizeof(text), "%d", 6);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY_SERVER, 356, text, sizeof(text));
    unsigned int size = 24;
    SendMessageToServer(&frame, size);
    FactoryTestControl(3);
}

static void ui_event_buttonLeave(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        void (*actions[2])(void) = {CloseQuestion, LeaveMachineTest};
        ShowSelftestMsgbox("温馨提示", "确定要退出整机测试吗？", "取消", "确认", actions);
    }
}

void ui_Screen_MachineTest_screen_init(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineTest.c:673", "ui_machine_test_init");
    testsPassed = 0;
    int firstTests = 0;
    int unused __attribute__((unused)) = 0;
    ui_Screen_MachineTest = lv_obj_create(NULL);
    lv_obj_set_size(ui_Screen_MachineTest, 800, 480);
    lv_obj_clear_flag(ui_Screen_MachineTest, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen_MachineTest, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_MachineTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(ui_Screen_MachineTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui_Screen_MachineTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_MachineTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(ui_Screen_MachineTest, LV_ALIGN_CENTER, 0, 0);
    panelTests = lv_obj_create(ui_Screen_MachineTest);
    lv_obj_set_size(panelTests, 800, 280);
    lv_obj_set_style_bg_color(panelTests, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTests, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelTests, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTests, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (!IsMachineBeltTest()) {
        lv_obj_set_style_pad_all(panelTests, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_top(panelTests, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(panelTests, 25, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_flow(panelTests, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_style_flex_main_place(panelTests, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_row(panelTests, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_column(panelTests, 24, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_layout(panelTests, LV_LAYOUT_FLEX, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(panelTests, LV_ALIGN_TOP_MID, 0, 0);
    }
    if (!IsMachineBeltTest()) {
        firstTests++;
        buttonMcuVersions = lv_btn_create(panelTests);
        lv_obj_set_size(buttonMcuVersions, 170, 56);
        lv_obj_align_to(buttonMcuVersions, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonMcuVersions, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonMcuVersions, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonMcuVersions, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonMcuVersions, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonMcuVersions, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonMcuVersions, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonMcuVersions, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonMcuVersions, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonMcuVersions, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonMcuVersions, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonMcuVersions, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelMcuVersions = CreateTestLabel(buttonMcuVersions, "MCU版本", lv_font25.font, lv_color_white(), 9,
                                           buttonMcuVersions, 0, 0);
    }
    if (!IsMachineBeltTest()) {
        buttonAxisZ = lv_btn_create(panelTests);
        lv_obj_set_size(buttonAxisZ, 170, 56);
        lv_obj_align_to(buttonAxisZ, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonAxisZ, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonAxisZ, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonAxisZ, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonAxisZ, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonAxisZ, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonAxisZ, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonAxisZ, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonAxisZ, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonAxisZ, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonAxisZ, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonAxisZ, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_align_to(buttonAxisZ, buttonMcuVersions, LV_ALIGN_OUT_LEFT_MID, -80, -60);
        lv_obj_add_flag(buttonAxisZ, LV_OBJ_FLAG_HIDDEN);
        labelAxisZ = CreateTestLabel(buttonAxisZ, "Z轴测试", lv_font25.font, lv_color_white(), 9, buttonAxisZ, 0, 0);
        if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1018) {
            firstTests++;
            lv_obj_clear_flag(buttonAxisZ, LV_OBJ_FLAG_HIDDEN);
        }
    }
    buttonBelts = lv_btn_create(panelTests);
    lv_obj_set_size(buttonBelts, 170, 56);
    lv_obj_add_flag(buttonBelts, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBelts, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBelts, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBelts, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBelts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBelts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBelts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonBelts, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonBelts, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonBelts, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonBelts, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    if (!IsMachineBeltTest()) {
        lv_obj_align_to(buttonBelts, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_align_to(buttonBelts, buttonMcuVersions, LV_ALIGN_OUT_LEFT_MID, -80, -60);
        lv_obj_add_flag(buttonBelts, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_align_to(buttonBelts, panelTests, LV_ALIGN_TOP_MID, 0, 20);
    }
    labelBelts = CreateTestLabel(buttonBelts, "皮带张紧校准", lv_font25.font, lv_color_white(), 9, buttonBelts, 0, 0);
    if (!IsMachineBeltTest()) {
        buttonBeltTension = lv_btn_create(panelTests);
        lv_obj_set_size(buttonBeltTension, 170, 56);
        lv_obj_align_to(buttonBeltTension, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonBeltTension, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonBeltTension, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonBeltTension, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonBeltTension, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonBeltTension, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonBeltTension, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonBeltTension, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonBeltTension, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonBeltTension, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonBeltTension, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonBeltTension, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_align_to(buttonBeltTension, buttonMcuVersions, LV_ALIGN_OUT_LEFT_MID, -80, -60);
        lv_obj_add_flag(buttonBeltTension, LV_OBJ_FLAG_HIDDEN);
        labelBeltTension = CreateTestLabel(buttonBeltTension, "皮带自动张紧", lv_font25.font, lv_color_white(), 9,
                                           buttonBeltTension, 0, 0);
        if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1018) {
            lv_obj_clear_flag(buttonBelts, LV_OBJ_FLAG_HIDDEN);
            firstTests++;
            lv_obj_clear_flag(buttonBeltTension, LV_OBJ_FLAG_HIDDEN);
            firstTests++;
        }
    }
    if (!IsMachineBeltTest()) {
        firstTests++;
        buttonCutter = lv_btn_create(panelTests);
        lv_obj_set_size(buttonCutter, 170, 56);
        lv_obj_align_to(buttonCutter, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonCutter, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonCutter, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonCutter, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonCutter, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonCutter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonCutter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonCutter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonCutter, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonCutter, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonCutter, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonCutter, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_align_to(buttonCutter, buttonMcuVersions, LV_ALIGN_OUT_LEFT_MID, -80, -60);
        labelCutter = CreateTestLabel(buttonCutter, "切刀调试", lv_font25.font, lv_color_white(), 9, buttonCutter, 0,
                                      0);
    }
    if (!IsMachineBeltTest()) {
        firstTests++;
        buttonCameras = lv_btn_create(panelTests);
        lv_obj_set_size(buttonCameras, 170, 56);
        lv_obj_align_to(buttonCameras, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonCameras, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonCameras, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonCameras, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonCameras, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonCameras, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonCameras, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonCameras, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonCameras, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonCameras, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonCameras, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonCameras, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_align_to(buttonCameras, buttonMcuVersions, LV_ALIGN_OUT_TOP_MID, 0, -60);
        labelCameras = CreateTestLabel(buttonCameras, "摄像头检测", lv_font25.font, lv_color_white(), 9, buttonCameras,
                                       0, 0);
        if (deviceModel == 1017) {
            lv_obj_add_flag(buttonCameras, LV_OBJ_FLAG_HIDDEN);
            firstTests--;
        }
    }
    if (!IsMachineBeltTest()) {
        firstTests++;
        buttonRfid = lv_btn_create(panelTests);
        lv_obj_set_size(buttonRfid, 170, 56);
        lv_obj_align_to(buttonRfid, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonRfid, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonRfid, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonRfid, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonRfid, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonRfid, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonRfid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonRfid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonRfid, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonRfid, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonRfid, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonRfid, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelRfid = CreateTestLabel(buttonRfid, "RFID检测", lv_font25.font, lv_color_white(), 9, buttonRfid, 0, 0);
        if (deviceModel == 1017) {
            lv_obj_add_flag(buttonRfid, LV_OBJ_FLAG_HIDDEN);
            firstTests--;
        }
    }
    if (!IsMachineBeltTest()) {
        buttonCleanNozzle = lv_btn_create(panelTests);
        lv_obj_set_size(buttonCleanNozzle, 170, 56);
        lv_obj_align_to(buttonCleanNozzle, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonCleanNozzle, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonCleanNozzle, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonCleanNozzle, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonCleanNozzle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonCleanNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonCleanNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonCleanNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonCleanNozzle, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonCleanNozzle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonCleanNozzle, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonCleanNozzle, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelCleanNozzle = CreateTestLabel(buttonCleanNozzle, "喷嘴清洁", lv_font25.font, lv_color_white(), 9,
                                           buttonCleanNozzle, 0, 0);
    }
    if (!IsMachineBeltTest()) {
        buttonBedLevelling = lv_btn_create(panelTests);
        lv_obj_set_size(buttonBedLevelling, 170, 56);
        lv_obj_align_to(buttonBedLevelling, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonBedLevelling, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonBedLevelling, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonBedLevelling, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonBedLevelling, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonBedLevelling, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonBedLevelling, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonBedLevelling, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonBedLevelling, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonBedLevelling, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonBedLevelling, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonBedLevelling, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelBedLevelling = CreateTestLabel(buttonBedLevelling, "热床手动调节", lv_font25.font, lv_color_white(), 9,
                                            buttonBedLevelling, 0, 0);
    }
    if (!IsMachineBeltTest()) {
        buttonPrintRecords = lv_btn_create(panelTests);
        lv_obj_set_size(buttonPrintRecords, 170, 56);
        lv_obj_align_to(buttonPrintRecords, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonPrintRecords, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonPrintRecords, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonPrintRecords, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonPrintRecords, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonPrintRecords, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonPrintRecords, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonPrintRecords, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonPrintRecords, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonPrintRecords, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonPrintRecords, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonPrintRecords, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelPrintRecords = CreateTestLabel(buttonPrintRecords, "云打印记录", lv_font25.font, lv_color_white(), 9,
                                            buttonPrintRecords, 0, 0);
    }
    if (!IsMachineBeltTest()) {
        buttonNozzlePressure = lv_btn_create(panelTests);
        lv_obj_set_size(buttonNozzlePressure, 170, 56);
        lv_obj_align_to(buttonNozzlePressure, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonNozzlePressure, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonNozzlePressure, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonNozzlePressure, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonNozzlePressure, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonNozzlePressure, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonNozzlePressure, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonNozzlePressure, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonNozzlePressure, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonNozzlePressure, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonNozzlePressure, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonNozzlePressure, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_align_to(buttonNozzlePressure, buttonMcuVersions, LV_ALIGN_OUT_LEFT_MID, -80, -60);
        labelNozzlePressure = CreateTestLabel(buttonNozzlePressure, "喷头压力测试", lv_font25.font, lv_color_white(), 9,
                                              buttonNozzlePressure, 0, 0);
    }
    if (!IsMachineBeltTest()) {
        buttonStrainGauges = lv_btn_create(panelTests);
        lv_obj_set_size(buttonStrainGauges, 170, 56);
        lv_obj_align_to(buttonStrainGauges, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonStrainGauges, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonStrainGauges, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonStrainGauges, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonStrainGauges, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonStrainGauges, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonStrainGauges, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonStrainGauges, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonStrainGauges, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonStrainGauges, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonStrainGauges, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonStrainGauges, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_align_to(buttonStrainGauges, buttonMcuVersions, LV_ALIGN_OUT_LEFT_MID, -80, -60);
        labelStrainGauges = CreateTestLabel(buttonStrainGauges, "应变片测试", lv_font25.font, lv_color_white(), 9,
                                            buttonStrainGauges, 0, 0);
    }
    if (!IsMachineBeltTest()) {
        buttonErrorRecords = lv_btn_create(panelTests);
        lv_obj_set_size(buttonErrorRecords, 170, 56);
        lv_obj_align_to(buttonErrorRecords, panelTests, LV_ALIGN_CENTER, 0, 0);
        lv_obj_add_flag(buttonErrorRecords, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonErrorRecords, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonErrorRecords, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonErrorRecords, lv_color_hex(0x108020), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonErrorRecords, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonErrorRecords, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonErrorRecords, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonErrorRecords, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonErrorRecords, lv_color_hex(0x108020), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonErrorRecords, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonErrorRecords, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelErrorRecords = CreateTestLabel(buttonErrorRecords, "错误历史", lv_font25.font, lv_color_white(), 9,
                                            buttonErrorRecords, 0, 0);
    }
    buttonLeave = lv_btn_create(ui_Screen_MachineTest);
    lv_obj_set_size(buttonLeave, 170, 56);
    lv_obj_align_to(buttonLeave, ui_Screen_MachineTest, LV_ALIGN_BOTTOM_MID, 0, -13);
    lv_obj_add_flag(buttonLeave, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonLeave, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonLeave, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLeave, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLeave, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonLeave, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonLeave, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonLeave, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonLeave, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonLeave, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonLeave, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelLeave = CreateTestLabel(buttonLeave, "退出整机测试", lv_font25.font, lv_color_white(), 9, buttonLeave, 0, 0);
    if (!IsMachineBeltTest()) {
        char text[200] = {0};
        snprintf(text, sizeof(text), "以上测试通过前%d项后，方可进行使用记录清除和SN号录入。", firstTests);
        lv_obj_t *labelNote __attribute__((unused)) = CreateTestLabel(
            ui_Screen_MachineTest, text, lv_font25.font, lv_color_white(), 2, ui_Screen_MachineTest, 0, 285);
        lv_obj_t *panel = lv_obj_create(ui_Screen_MachineTest);
        lv_obj_set_size(panel, 780, 2);
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x4E4F53), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 395);
    }
    if (!IsMachineBeltTest()) {
        buttonClearRecords = lv_btn_create(ui_Screen_MachineTest);
        lv_obj_set_size(buttonClearRecords, 170, 56);
        lv_obj_add_flag(buttonClearRecords, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonClearRecords, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonClearRecords, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonClearRecords, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonClearRecords, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonClearRecords, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonClearRecords, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonClearRecords, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonClearRecords, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonClearRecords, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonClearRecords, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelClearRecords = CreateTestLabel(buttonClearRecords, "清除使用记录", lv_font25.font, lv_color_white(), 9,
                                            buttonClearRecords, 0, 0);
        lv_obj_align_to(buttonClearRecords, ui_Screen_MachineTest, LV_ALIGN_BOTTOM_LEFT, 198, -100);
    }
    if (!IsMachineBeltTest()) {
        buttonSerialNumber = lv_btn_create(ui_Screen_MachineTest);
        lv_obj_set_size(buttonSerialNumber, 196, 56);
        lv_obj_add_flag(buttonSerialNumber, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_clear_flag(buttonSerialNumber, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(buttonSerialNumber, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonSerialNumber, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonSerialNumber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonSerialNumber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_spread(buttonSerialNumber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(buttonSerialNumber, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(buttonSerialNumber, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(buttonSerialNumber, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(buttonSerialNumber, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_align_to(buttonSerialNumber, ui_Screen_MachineTest, LV_ALIGN_BOTTOM_RIGHT, -198, -100);
        labelSerialNumber = CreateTestLabel(buttonSerialNumber, "SN号录入与绑定", lv_font25.font, lv_color_white(), 9,
                                            buttonSerialNumber, 0, 0);
    }
    if (!IsMachineBeltTest()) {
        if (buttonCameras != NULL) {
            lv_obj_add_event_cb(buttonCameras, ui_event_buttonCameras, LV_EVENT_CLICKED, NULL);
        }
        lv_obj_add_event_cb(buttonMcuVersions, ui_event_buttonMcuVersions, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(buttonSerialNumber, ui_event_buttonSerialNumber, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(buttonCutter, ui_event_buttonCutter, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(buttonNozzlePressure, ui_event_buttonNozzlePressure, LV_EVENT_CLICKED, NULL);
    }
    lv_obj_add_event_cb(buttonLeave, ui_event_buttonLeave, LV_EVENT_CLICKED, NULL);
    if (buttonBelts != NULL) {
        lv_obj_add_event_cb(buttonBelts, ui_event_buttonBelts, LV_EVENT_CLICKED, NULL);
    }
    if (!IsMachineBeltTest()) {
        lv_obj_add_event_cb(buttonClearRecords, ui_event_buttonClearRecords, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(buttonBedLevelling, ui_event_buttonBedLevelling, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(buttonCleanNozzle, ui_event_buttonCleanNozzle, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(buttonStrainGauges, ui_event_buttonStrainGauges, LV_EVENT_CLICKED, NULL);
        if (buttonAxisZ != NULL) {
            lv_obj_add_event_cb(buttonAxisZ, ui_event_buttonAxisZ, LV_EVENT_CLICKED, NULL);
        }
        if (buttonBeltTension != NULL) {
            lv_obj_add_event_cb(buttonBeltTension, ui_event_buttonBeltTension, LV_EVENT_CLICKED, NULL);
        }
        if (buttonRfid != NULL) {
            lv_obj_add_event_cb(buttonRfid, ui_event_buttonRfid, LV_EVENT_CLICKED, NULL);
        }
        lv_obj_add_event_cb(buttonPrintRecords, ui_event_buttonPrintRecords, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(buttonErrorRecords, ui_event_buttonErrorRecords, LV_EVENT_CLICKED, NULL);
    }
    BlockSideBar(1);
    EnableLastSteps(0);
}

static void EnableLastSteps(char isEnabled)
{
    if (!IsMachineBeltTest()) {
        lv_obj_add_state(buttonClearRecords, LV_STATE_DISABLED);
        lv_obj_add_state(buttonSerialNumber, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(buttonSerialNumber, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonClearRecords, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (isEnabled != 0) {
            lv_obj_clear_state(buttonClearRecords, LV_STATE_DISABLED);
            lv_obj_clear_state(buttonSerialNumber, LV_STATE_DISABLED);
            lv_obj_set_style_bg_color(buttonSerialNumber, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_color(buttonClearRecords, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}
