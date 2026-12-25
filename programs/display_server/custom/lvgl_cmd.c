/* Moves, heats and prints by order: the commands and questions of the pages, one function per button or value. Each
 * writes a short text for one item of SetPrinter or GetPrinter.
 * display-server 1.1.8.0's lvgl_cmd.c (0x44bd0-0x477c8), 1:1 reference. GPLv3. */
#include "lvgl_cmd.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "logc.h"
#include "return_nothing.h"

/* Called without a prototype, as stock does: its code hands the arguments over from the last to the first. */
int GetPrinter();
int SetPrinter();
int SetPrinterBuzzer();
int SendFaultText();

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

static void AskPrinter(GetItem item, size_t length, const char *data)
{
    GetPrinter(item, length, data);
}

static void OrderPrinter(SetItem item, size_t length, const char *data)
{
    SetPrinter(item, length, data);
}

void CmdTouchTone(void)
{
    SetPrinterBuzzer(1);
}

int CmdSend(unsigned char item, const char *data, int length, bool set)
{
    logcImpl(1, "custom/lvgl_cmd.c:144", "ui cmd %0x, data %s, is set %d", item, data, set);
    if (set) {
        OrderPrinter(item, length, data);
    } else {
        AskPrinter(item, length, data);
    }
}

void CmdMatchColors(const char *pairs)
{
    CmdSend(UI_SET_MULTI_COLOR_COX_MATCH_CMD, pairs, strlen(pairs) + 1, true);
}

void CmdSetHeaterTemp(unsigned short temp, bool bed)
{
    char text[10] = {0};
    sprintf(text, "%c%d", bed ? '2' : '1', temp);
    CmdSend(UI_SET_HEATING_TARGET_TEMP, text, strlen(text) + 1, true);
}

void CmdSetChamberTemp(unsigned short temp)
{
    char text[10] = {0};
    sprintf(text, "%c%d", '3', temp);
    CmdSend(UI_SET_HEATING_TARGET_TEMP, text, strlen(text) + 1, true);
}

void CmdSetModelFan(unsigned char percent)
{
    if (percent > 100) {
        percent = 100;
    }
    char text[10] = {0};
    sprintf(text, "00\t%d", percent);
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdSetCaseFan(unsigned char percent)
{
    if (percent > 100) {
        percent = 100;
    }
    char text[10] = {0};
    sprintf(text, "01\t%d", percent);
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdSetAuxiliaryFan(unsigned char percent)
{
    if (percent > 100) {
        percent = 100;
    }
    char text[10] = {0};
    sprintf(text, "02\t%d", percent);
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdSetLight(bool on)
{
    char text[3] = {0};
    sprintf(text, "1%c", on ? '1' : '0');
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdMoveAxis(unsigned int axis, bool plus, float distance, int feedrate)
{
    if (axis == 0 || axis > 4) {
        return;
    }
    char text[20] = {0};
    if (axis == 4) {
        sprintf(text, "E%c%.3f F%d", plus ? '+' : '-', distance, feedrate);
        CmdSend(UI_SET_IN_AND_OUT_MATERIAL, text, strlen(text) + 1, true);
    } else {
        if (axis == 1) {
            sprintf(text, "X%.3f F%d", distance, feedrate);
        } else if (axis == 2) {
            sprintf(text, "Y%.3f F%d", distance, feedrate);
        } else if (axis == 3) {
            sprintf(text, "Z%.3f F%d", distance, feedrate);
        }
        CmdSend(UI_SET_CONTROL_AXIS_MOVE, text, strlen(text) + 1, true);
    }
}

void CmdMoveExtruder(bool plus, float distance, int feedrate)
{
    char text[20] = {0};
    sprintf(text, "E%c%.3f F%d", plus ? '+' : '-', distance, feedrate);
    CmdSend(UI_SET_CONTROL_AXIS_MOVE, text, strlen(text) + 1, true);
}

void CmdHome(bool x, bool y, bool z)
{
    if (!x && !y && !z) {
        return;
    }
    char text[2] = {0};
    if (x && y && z) {
        text[0] = 'H';
    } else if (x && y) {
        text[0] = 'A';
    } else if (x) {
        text[0] = 'C';
    } else if (y) {
        text[0] = 'D';
    } else {
        text[0] = 'B';
    }
    CmdSend(UI_SET_CONTROL_AXIS_MOVE, text, strlen(text) + 1, true);
}

void CmdStartPrint(unsigned short id, int list, unsigned char calibrate)
{
    char text[12] = {0};
    switch (list) {
    case 1:
        snprintf(text, sizeof(text), "11\t%d\t%c", id, calibrate ? '1' : '0');
        break;
    case 2:
        snprintf(text, sizeof(text), "11\t%d\t%c", id, calibrate ? '1' : '0');
        break;
    case 3:
        snprintf(text, sizeof(text), "21\t%d\t%c", id, calibrate ? '1' : '0');
        break;
    default:
        break;
    }
    CmdSend(UI_SET_START_PRINT_FILE, text, strlen(text) + 1, true);
}

void CmdPausePrint(void)
{
    char text[2] = "2";
    CmdSend(UI_SET_PRINT_CONTROL, text, 2, true);
}

void CmdStopPrint(void)
{
    char text[2] = "1";
    CmdSend(UI_SET_PRINT_CONTROL, text, 2, true);
}

void CmdResumePrint(void)
{
    char text[2] = "3";
    CmdSend(UI_SET_PRINT_CONTROL, text, 2, true);
}

void CmdResumeAfterPowerLoss(void)
{
    char text[2] = "4";
    CmdSend(UI_SET_PRINT_CONTROL, text, 2, true);
}

void CmdStopAfterPowerLoss(void)
{
    char text[2] = "5";
    CmdSend(UI_SET_PRINT_CONTROL, text, 2, true);
}

int CmdSetZOffset(float offset)
{
    char text[10] = {0};
    sprintf(text, "%.3f", offset);
    CmdSend(UI_SET_DEV_AXIS_RECOUP_DATA, text, strlen(text) + 1, true);
    return 1;
}

void CmdMeasureBed(void)
{
    char text[2] = "2";
    CmdSend(UI_SET_LEVELING_CONTROL, text, strlen(text) + 1, true);
}

void CmdSetPrintSpeed(unsigned short percent)
{
    char text[10] = {0};
    sprintf(text, "%d", percent);
    CmdSend(UI_SET_PRINT_DOUBLE_SPEED, text, strlen(text) + 1, true);
}

void CmdSetPrintFlow(unsigned short percent)
{
    char text[10] = {0};
    sprintf(text, "%d", percent);
    CmdSend(UI_SET_PRINT_FLOW_PARA, text, strlen(text) + 1, true);
}

void CmdQuitScreenSaver(void)
{
    char text[2] = "1";
    CmdSend(UI_SET_DEVICE_STATE_PUSH, text, 2, true);
}

void CmdSetVideoInterval(unsigned char seconds)
{
    char text[8] = {0};
    sprintf(text, "3%d", seconds);
    CmdSend(UI_SET_CAMERA_PARAMETERS, text, strlen(text) + 1, true);
}

void CmdSetVideoFrameRate(int frames)
{
    char text[8] = {0};
    sprintf(text, "4%d", frames);
    CmdSend(UI_SET_CAMERA_PARAMETERS, text, strlen(text) + 1, true);
}

void CmdSetVideoSwitch(bool on)
{
    char text[3] = {0};
    sprintf(text, "1%c", on ? '1' : '0');
    CmdSend(UI_SET_CAMERA_PARAMETERS, text, strlen(text) + 1, true);
}

void CmdSetVideoLocation(unsigned char location)
{
    char text[3] = {0};
    sprintf(text, "2%c", location);
    CmdSend(UI_SET_CAMERA_PARAMETERS, text, strlen(text) + 1, true);
}

void CmdSaveParameters(void)
{
    char text[2] = "f";
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, 2, true);
}

void CmdSetLanguage(int language)
{
    char text[10] = {0};
    snprintf(text, sizeof(text), "%d", language);
    CmdSend(UI_SET_SYSTEM_LANGUAGE, text, strlen(text) + 1, true);
}

void CmdMotorsOff(void)
{
    char text[3] = "d0";
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, 3, true);
}

void CmdSetAiSwitch(bool on)
{
    if (on) {
        char text[3] = "11";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    } else {
        char text[3] = "10";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    }
}

void CmdSetAiFlowCheck(bool on)
{
    if (on) {
        char text[3] = "51";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    } else {
        char text[3] = "50";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    }
}

void CmdSetAiFlowCalibration(bool on)
{
    if (on) {
        char text[3] = "71";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    } else {
        char text[3] = "70";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    }
}

void CmdSetBedWait(bool on)
{
    if (on) {
        char text[3] = "u1";
        CmdSend(UI_SET_DEVICE_STATE_PUSH, text, 3, true);
    } else {
        char text[3] = "u0";
        CmdSend(UI_SET_DEVICE_STATE_PUSH, text, 3, true);
    }
}

void CmdSetAiPausePrint(bool on)
{
    if (on) {
        char text[3] = "31";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    } else {
        char text[3] = "30";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    }
}

void CmdSetAiFirstLayer(bool on)
{
    if (on) {
        char text[3] = "41";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    } else {
        char text[3] = "40";
        CmdSend(UI_SET_AI_CONTROL_PARA, text, 3, true);
    }
}

void CmdSetCfsFilamentDetect(bool on)
{
    char text[3] = {0};
    text[0] = '0';
    text[1] = on ? '1' : '0';
    CmdSend(UI_SET_MATERIAL_BOX_CONFIG, text, 3, true);
}

void CmdSetCfsCheckOnStart(bool on)
{
    char text[3] = {0};
    text[0] = '1';
    text[1] = on ? '1' : '0';
    CmdSend(UI_SET_MATERIAL_BOX_CONFIG, text, 3, true);
}

void CmdSetCfsCapacityUpdate(bool on)
{
    char text[3] = {0};
    text[0] = '2';
    text[1] = on ? '1' : '0';
    CmdSend(UI_SET_MATERIAL_BOX_CONFIG, text, 3, true);
}

void CmdSetCfsAutoRefill(bool on)
{
    char text[3] = {0};
    text[0] = '3';
    text[1] = on ? '1' : '0';
    CmdSend(UI_SET_MATERIAL_BOX_CONFIG, text, 3, true);
}

void CmdClearFault(void)
{
    char text[3] = "10";
    CmdSend(UI_SET_ERRORCODE_HANDLE, text, 3, true);
}

void CmdClearFaultCode(unsigned short code)
{
    char text[8] = {0};
    snprintf(text, sizeof(text), "2%d", code);
    CmdSend(UI_SET_ERRORCODE_HANDLE, text, strlen(text) + 1, true);
}

void CmdSendFaultText(int code, const char *text)
{
    SendFaultText(code, text);
}

void CmdRestart(int what)
{
    char text[2] = {0};
    switch (what) {
    case 1:
        text[0] = '1';
        break;
    case 2:
        text[0] = '2';
        break;
    case 3:
        text[0] = '3';
        break;
    case 4:
        text[0] = '4';
        break;
    case 5:
        text[0] = '5';
        break;
    default:
        text[0] = '3';
        break;
    }
    if (strlen(text) != 0) {
        CmdSend(UI_SET_RESTART_KLIPPER, text, 2, true);
    }
}

void CmdStartBeltTension(void)
{
    char text[2] = "f";
    CmdSend(UI_SET_DEVICE_STATE_PUSH, text, 2, true);
}

void CmdEnableCfs(bool on)
{
    char text[3] = {0};
    text[0] = 'g';
    text[1] = on ? '1' : '0';
    CmdSend(UI_SET_DEVICE_STATE_PUSH, text, 3, true);
}

void CmdUpgradeBoxesFromUsb(unsigned char boxes)
{
    char text[4] = {0};
    sprintf(text, "6%x", boxes);
    CmdSend(UI_SET_START_DEVICE_UPGRADE, text, strlen(text) + 1, true);
}

void CmdUpgradeBoxesOnline(unsigned char boxes)
{
    char text[4] = {0};
    sprintf(text, "5%x", boxes);
    CmdSend(UI_SET_START_DEVICE_UPGRADE, text, strlen(text) + 1, true);
}

void CmdSetQuietMode(signed char on)
{
    char text[4] = {0};
    sprintf(text, "l%d", (unsigned char)on);
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdClearMaintenance(const char *group, const char *item)
{
    if (group == NULL || *group == '\0') {
        return;
    }
    if (item == NULL || *item == '\0') {
        return;
    }
    char text[128] = {0};
    snprintf(text, sizeof(text), "n%s\t%s\t0", group, item);
    logcImpl(1, "custom/lvgl_cmd.c:599", "clear maintenance item : %s", text);
    CmdSend(UI_SET_DEVICE_STATE_PUSH, text, strlen(text) + 1, true);
}

void CmdSetNozzleDiameter(float diameter)
{
    char text[8] = {0};
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation" /* stock leaves room for six characters of the number */
    snprintf(text, sizeof(text), "o%f", diameter);
#pragma GCC diagnostic pop
    CmdSend(UI_SET_DEVICE_STATE_PUSH, text, strlen(text) + 1, true);
}

void CmdSetAgreePrivacy(unsigned char agree)
{
    char text[4] = {0};
    snprintf(text, sizeof(text), "q%d", agree);
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdSetDataCollect(unsigned char on)
{
    char text[4] = {0};
    snprintf(text, sizeof(text), "s%d", on);
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdCalibrateZAxes(void)
{
    char text[2] = "v";
    CmdSend(UI_SET_DEVICE_STATE_PUSH, text, strlen(text) + 1, true);
}

void CmdSetSmartLight(bool on)
{
    char text[4] = {0};
    sprintf(text, "t%c", on ? '1' : '0');
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdUpgradeOnline(void)
{
    char text[4] = "1";
    CmdSend(UI_SET_START_DEVICE_UPGRADE, text, strlen(text) + 1, true);
}

void CmdSetDarkUpgrade(bool on)
{
    char text[4] = {0};
    sprintf(text, "u%c", on ? '1' : '0');
    CmdSend(UI_SET_DEVICE_CONFIG_STATE, text, strlen(text) + 1, true);
}

void CmdSetAutoDry(unsigned char box, unsigned char chamber)
{
    char text[12] = {0};
    sprintf(text, "4%d\t%d", box, chamber);
    CmdSend(UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL, text, strlen(text) + 1, true);
}

void CmdStartDry(unsigned char box, unsigned char chamber, unsigned short temp, int time)
{
    char text[60] = {0};
    sprintf(text, "3%d\t%d\t%d\t%d", box, chamber, temp, time);
    CmdSend(UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL, text, strlen(text) + 1, true);
}

void CmdChangeDry(unsigned char box, unsigned char chamber, unsigned short temp, int time)
{
    char text[60] = {0};
    sprintf(text, "6%d\t%d\t%d\t%d", box, chamber, temp, time);
    CmdSend(UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL, text, strlen(text) + 1, true);
}

void CmdStopDry(unsigned char box, unsigned char chamber)
{
    char text[12] = {0};
    sprintf(text, "5%d\t%d", box, chamber);
    CmdSend(UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL, text, strlen(text) + 1, true);
}

void CmdGetTemps(void)
{
    CmdSend(UI_GET_CUR_HOTEND_BED_TEMP, NULL, 0, false);
}

void CmdGetFans(void)
{
    char text[2] = "0";
    CmdSend(UI_GET_DEVICE_CONFIG_STATE, text, 2, false);
}

void CmdGetQuietMode(void)
{
    char text[2] = "l";
    CmdSend(UI_GET_DEVICE_CONFIG_STATE, text, 2, false);
}

void CmdGetFanSpeeds(void)
{
    char text[2] = "8";
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 2, false);
}

void CmdGetLight(void)
{
    char text[2] = "1";
    CmdSend(UI_GET_DEVICE_CONFIG_STATE, text, 2, false);
}

void CmdGetWifi(void)
{
    char text[2] = "1";
    CmdSend(UI_GET_CURRENT_WIFI_INFO, text, 2, false);
}

void CmdGetPrintState(void)
{
    char text[2] = "0";
    CmdSend(UI_GET_CURRENT_PRINT_STATE, text, 2, false);
}

void CmdGetPrintProgress(void)
{
    char text[2] = "1";
    CmdSend(UI_GET_CURRENT_PRINT_STATE, text, 2, false);
}

void CmdListFiles(bool local)
{
    char text[10] = {0};
    snprintf(text, sizeof(text), "10\t%c\t2", local ? 'A' : 'B');
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

void CmdListParentFolder(unsigned char sort)
{
    char text[10] = {0};
    snprintf(text, sizeof(text), "10\tC\t%d", sort);
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

void CmdListFolder(unsigned short id, unsigned char sort)
{
    char text[16] = {0};
    snprintf(text, sizeof(text), "10\t%d\t%d", id, sort);
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

void CmdListSorted(unsigned char sort)
{
    char text[8] = {0};
    snprintf(text, sizeof(text), "10\tD\t%d", sort);
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

int CmdGetFiles(unsigned short first, unsigned char count)
{
    if (count == 0) {
        RETURN_NOTHING;
    }
    if (first == 0) {
        first = 1;
    }
    char text[16] = {0};
    snprintf(text, sizeof(text), "11\t%03d\t%03d", first, first + count - 1);
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

void CmdListPrintedFiles(void)
{
    char text[3] = "20";
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, 3, false);
}

void CmdGetPrintedFiles(unsigned short first, unsigned char count)
{
    if (count == 0) {
        return;
    }
    if (first == 0) {
        first = 1;
    }
    char text[12] = {0};
    snprintf(text, sizeof(text), "21\t%03d\t%03d", first, first + count - 1);
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

void CmdGetFileDetails(unsigned short id)
{
    if (id == 0) {
        return;
    }
    char text[10] = {0};
    snprintf(text, sizeof(text), "12\t%d", id);
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

int CmdGetZOffset(void)
{
    CmdSend(UI_GET_DEV_AXIS_RECOUP_DATA, NULL, 0, false);
}

void CmdGetPrintFlow(void)
{
    CmdSend(UI_GET_PRINT_FLOW_PARA, NULL, 0, false);
}

void CmdGetPrintSpeed(void)
{
    CmdSend(UI_GET_PRINT_DOUBLE_SPEED, NULL, 0, false);
}

void CmdGetCameras(void)
{
    char text[2] = "5";
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 2, false);
}

void CmdListVideos(void)
{
    char text[3] = "30";
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, 3, false);
}

void CmdGetVideos(unsigned short first, unsigned char count)
{
    if (count == 0) {
        return;
    }
    if (first == 0) {
        first = 1;
    }
    char text[12] = {0};
    snprintf(text, sizeof(text), "31\t%03d\t%03d", first, first + count - 1);
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

void CmdGetVideoInterval(void)
{
    char text[2] = "3";
    CmdSend(UI_GET_CAMERA_PARAMETERS, text, 2, false);
}

void CmdGetVideoFrameRate(void)
{
    char text[2] = "4";
    CmdSend(UI_GET_CAMERA_PARAMETERS, text, 2, false);
}

void CmdGetVideoSwitch(void)
{
    char text[2] = "1";
    CmdSend(UI_GET_CAMERA_PARAMETERS, text, 2, false);
}

void CmdGetVideoLocation(void)
{
    char text[2] = "2";
    CmdSend(UI_GET_CAMERA_PARAMETERS, text, 2, false);
}

void CmdGetHomedAxes(void)
{
    CmdSend(UI_GET_HOME_AXES_STATE, NULL, 0, false);
}

void CmdGetCurrentPrint(void)
{
    char text[3] = "15";
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, 3, false);
}

void CmdGetMaterialState(void)
{
    char text[2] = "7";
    CmdSend(UI_GET_DEVICE_CONFIG_STATE, text, 2, false);
}

void CmdGetLanguage(void)
{
    CmdSend(UI_GET_CURRENT_LANGUAGE, NULL, 0, false);
}

void CmdGetServiceCode(void)
{
    char text[2] = "2";
    CmdSend(UI_GET_CXY_BINDING_QRCODE, text, 2, false);
}

void CmdGetBindingCode(void)
{
    char text[2] = "1";
    CmdSend(UI_GET_CXY_BINDING_QRCODE, text, 2, false);
}

void CmdGetAiSettings(void)
{
    char text[2] = "1";
    CmdSend(UI_GET_AI_CONTROL_PARA, text, 2, false);
}

void CmdGetNothing1(void)
{
}

void CmdGetNothing2(void)
{
}

void CmdGetCfsFilamentDetect(void)
{
    char text[2] = "0";
    CmdSend(UI_GET_MATERIAL_BOX_CONFIG, text, 2, false);
}

void CmdGetCfsCheckOnStart(void)
{
    char text[2] = "1";
    CmdSend(UI_GET_MATERIAL_BOX_CONFIG, text, 2, false);
}

void CmdGetCfsCapacityUpdate(void)
{
    char text[2] = "2";
    CmdSend(UI_GET_MATERIAL_BOX_CONFIG, text, 2, false);
}

void CmdGetCfsAutoRefill(void)
{
    char text[2] = "3";
    CmdSend(UI_GET_MATERIAL_BOX_CONFIG, text, 2, false);
}

void CmdGetCfs(void)
{
    char text[2] = "e";
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 2, false);
}

void CmdGetCfsSensors(unsigned char boxes)
{
    char text[8] = {0};
    sprintf(text, "p%x", boxes);
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 8, false);
}

void CmdAskBinding(void)
{
    char text[2] = "r";
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 2, false);
}

void CmdGetBoxUpgradeUsb(unsigned char boxes)
{
    char text[4] = {0};
    sprintf(text, "6%x", boxes);
    logcImpl(1, "custom/lvgl_cmd.c:958", "cfs usb upgrade %s", text);
    CmdSend(UI_GET_DEVICE_UPGRADE_INFO, text, strlen(text) + 1, false);
}

void CmdGetBoxUpgradeOnline(unsigned char boxes)
{
    char text[4] = {0};
    sprintf(text, "5%x", boxes);
    logcImpl(1, "custom/lvgl_cmd.c:966", "cfs ota upgrade %s", text);
    CmdSend(UI_GET_DEVICE_UPGRADE_INFO, text, strlen(text) + 1, false);
}

void CmdGetMaintenance(void)
{
    char text[2] = "n";
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 2, false);
}

void CmdGetNozzleDiameter(void)
{
    char text[2] = "o";
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 2, false);
}

void CmdGetFileScan(void)
{
    char text[2] = "d";
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 2, false);
}

void CmdListSortedBy(unsigned char sort)
{
    char text[8] = {0};
    snprintf(text, sizeof(text), "10\tD\t%c", sort);
    CmdSend(UI_GET_DEV_GCODE_FILE_PATH, text, strlen(text) + 1, false);
}

void CmdGetWifiState(void)
{
    char text[2] = "1";
    CmdSend(UI_GET_CURRENT_WIFI_INFO, text, 2, false);
}

void CmdGetNetworks(void)
{
    char text[2] = "2";
    CmdSend(UI_GET_CURRENT_WIFI_INFO, text, 2, false);
}

void CmdGetBedWait(void)
{
    char text[2] = "u";
    CmdSend(UI_GET_DEVICE_STATE_PUSH, text, 2, false);
}

void CmdGetSmartLight(void)
{
    char text[2] = "t";
    CmdSend(UI_GET_DEVICE_CONFIG_STATE, text, 2, false);
}

void CmdGetDarkUpgrade(void)
{
    char text[2] = "u";
    CmdSend(UI_GET_DEVICE_CONFIG_STATE, text, 2, false);
}
