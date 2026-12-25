/* Commands from the screen, the app and the LAN page turned into gcode: moves, temperatures, fans, calibrations, the
 * CFS. master-server 1.1.8.0's Control/PrintfManager.c (0x53bc8-0x5f0b0), 1:1 reference in stock's function order.
 * GPLv3. */
#define _GNU_SOURCE
#include "PrintfManager.h"

#include <json-c/json.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "AiMode.h"
#include "AppFuncModule.h"
#include "AppPrint.h"
#include "ConfigAnl.h"
#include "Controller.h"
#include "DataTrackingCfs.h"
#include "FileManager.h"
#include "GcodEmetadata.h"
#include "GcodeCmdResAnl.h"
#include "MasterServer.pb-c.h"
#include "MaterialDetect.h"
#include "MsgSend.h"
#include "PrintControl.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "logc.h"
#include "multiColor.h"

static unsigned int laserCalibrationAsker;

static void SetQuitMaterialResult(int progress);

static int PercentToPwm(int fan, int percent)
{
    (void)fan;
    if (percent == 0) {
        return 0;
    }
    if (percent == 100) {
        return 255;
    }
    return (int)((double)percent / 100.0 * 255.0);
}

static void StopTempHeating(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:77", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:81", "stop temp heating");
    ProtobufCBinaryData data = {0};
    data.data = (uint8_t *)"M108";
    data.len = 4;
    PrintControlQueueGcode(1011, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void ReturnHome(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:100", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:104", "return hone");
    if (request->has_cmdstr) {
        ShareStateSetDeviceStatus(7);
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "%s %s", "G28", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1012, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:117", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void ControlXyzMove(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:132", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:136", "control xyz move");
    if (request->has_cmdstr) {
        char text[256] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[512] = {0};
        snprintf(gcode, sizeof(gcode),
                 "SAVE_GCODE_STATE NAME=myMoveState\n G91\n G0 %s\n M400\n RESTORE_GCODE_STATE NAME=myMoveState", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1015, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:148", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void AssistLevelMove(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:162", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:166", "assist level move");
    if (request->has_cmdstr) {
        char text[256] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[512] = {0};
        DeviceState state = ShareStateGetDeviceState();
        if (state.homed.x == 0 || state.homed.y == 0 || state.homed.z == 0) {
            strcat(gcode, "G28\n ");
        }
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation" /* stock leaves room for 256, not for the whole of text */
        snprintf(&gcode[strlen(gcode)], 256, "G0 Z10 F7800\n G0 %s F7800\n G0 Z0 F7800", text);
#pragma GCC diagnostic pop
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1016, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:181", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetAxisRecoup(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:197", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:201", "set Axis Recoup");
    if (request->has_cmdstr) {
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        int homed = ShareStateGetDeviceState().homed.z;
        char gcode[512] = {0};
        if (homed != 0 && AppPrintGetDevMode() == 0) {
            snprintf(gcode, sizeof(gcode),
                     "G0 Z0 F600\n M400\n SET_GCODE_OFFSET Z_ADJUST=%s MOVE=%d\n Z_OFFSET_APPLY_PROBE", text, homed);
        } else {
            snprintf(gcode, sizeof(gcode), "SET_GCODE_OFFSET Z_ADJUST=%s MOVE=%d\n Z_OFFSET_APPLY_PROBE", text, homed);
        }
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1017, msg->origin);
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetHomeOffset(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:235", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    logcImpl(1, "Control/PrintfManager.c:240", "set home offset");
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M206", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
    } else {
        data.data = (uint8_t *)"M206";
        data.len = 4;
    }
    PrintControlQueueGcode(1019, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetSaveConfig(MsgFrame *msg)
{
    logcImpl(1, "Control/PrintfManager.c:269", "Set Save config");
    char *gcode = "CXSAVE_CONFIG";
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 1048, msg->origin);
}

static void SetMotorLock(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:287", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    logcImpl(1, "Control/PrintfManager.c:292", "Set Motor Lock");
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M17", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
    } else {
        data.data = (uint8_t *)"M17";
        data.len = 3;
    }
    PrintControlQueueGcode(1020, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetMotorUnlock(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:323", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:327", "Set Motor Unlock");
    char gcode[256] = {0};
    strcat(gcode, "M84");
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 1021, msg->origin);
    mutable_type_data__free_unpacked(request, NULL);
}

static void SetNozzleTemp(MsgFrame *msg)
{
    Extruder *request = extruder__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:348", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:352", "Set Nozzle Temp");
    char known = 0;
    char gcode[256] = {0};
    if (request->has_extruder) {
        snprintf(gcode, sizeof(gcode), "%s S%d", "M104", request->extruder);
        known = 1;
    } else {
        logcImpl(2, "Control/PrintfManager.c:361", "Error control instruction\n");
    }
    if (known != 0) {
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1022, msg->origin);
    }
    extruder__free_unpacked(request, NULL);
}

static void SetBedTemp(MsgFrame *msg)
{
    HeaterBed *request = heater_bed__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:382", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:386", "Set bed Temp");
    char known = 0;
    char gcode[256] = {0};
    if (request->has_heater_bed) {
        snprintf(gcode, sizeof(gcode), "%s S%d", "M140", request->heater_bed);
        known = 1;
    } else if (request->has_heater_bed_0) {
        snprintf(gcode, sizeof(gcode), "SET_HEATER_TEMPERATURE HEATER=heater_bed_0 TARGET=%d", request->heater_bed_0);
        known = 1;
    } else if (request->has_heater_bed_1) {
        snprintf(gcode, sizeof(gcode), "SET_HEATER_TEMPERATURE HEATER=heater_bed_1 TARGET=%d", request->heater_bed_1);
        known = 1;
    } else if (request->has_heater_bed_2) {
        snprintf(gcode, sizeof(gcode), "SET_HEATER_TEMPERATURE HEATER=heater_bed_2 TARGET=%d", request->heater_bed_2);
        known = 1;
    } else {
        logcImpl(2, "Control/PrintfManager.c:408", "Error control instruction\n");
    }
    if (known != 0) {
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1023, msg->origin);
    }
    heater_bed__free_unpacked(request, NULL);
}

static void SetChamberTemp(MsgFrame *msg)
{
    Chamber *request = chamber__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:423", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:427", "Set Chamber Temp");
    char known = 0;
    char gcode[256] = {0};
    if (request->has_chamber) {
        snprintf(gcode, sizeof(gcode), "%s S%d", "M141", request->chamber);
        known = 1;
    } else {
        logcImpl(2, "Control/PrintfManager.c:436", "Error control instruction\n");
    }
    if (known != 0) {
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1054, msg->origin);
    }
    chamber__free_unpacked(request, NULL);
}

static void SetOpenFan(MsgFrame *msg)
{
    MultiFan *request = multi_fan__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:457", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:461", "Set open fan");
    char gcode[256] = {0};
    if (request->has_multi_fan_model) {
        snprintf(gcode, sizeof(gcode), "%s P0 S%d F1", "M106", PercentToPwm(0, request->multi_fan_model));
    } else if (request->has_multi_fan_case) {
        snprintf(gcode, sizeof(gcode), "%s P1 S%d F1", "M106", PercentToPwm(1, request->multi_fan_case));
    } else if (request->has_multi_fan_auxiliary) {
        snprintf(gcode, sizeof(gcode), "%s P2 S%d F1", "M106", PercentToPwm(2, request->multi_fan_auxiliary));
    } else {
        logcImpl(2, "Control/PrintfManager.c:469", "Error control instruction\n");
    }
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 1024, msg->origin);
    multi_fan__free_unpacked(request, NULL);
}

static void SetStopFan(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:488", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:492", "Set stop fan");
    ProtobufCBinaryData data = {0};
    data.data = (uint8_t *)"M107";
    data.len = 4;
    PrintControlQueueGcode(1025, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetLightValue(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:510", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:514", "Set light value");
    if (request->has_int_v) {
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "SET_PIN PIN=LED VALUE=%.2f", (double)request->int_v / 100.0);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/fast_script", params, 1026, msg->origin);
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static void TurnOffHeaters(MsgFrame *msg)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string("TURN_OFF_HEATERS"));
    PrintControlQueueRequest("gcode/script", params, 1027, msg->origin);
}

static void AbsolutePositioning(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:554", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:558", "Absolute Positioning");
    ProtobufCBinaryData data = {0};
    data.data = (uint8_t *)"G90";
    data.len = 3;
    PrintControlQueueGcode(1013, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void RelativePositioning(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:577", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:581", "Relative Positioning");
    ProtobufCBinaryData data = {0};
    data.data = (uint8_t *)"G91";
    data.len = 3;
    PrintControlQueueGcode(1014, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void DeviceAutoLevel(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:600", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:604", "Device Auto Level");
    ShareStateSetAutoLevelProgress(0);
    GcodeCmdResAnlResetLevelPoints();
    if (request->has_int_v) {
        ShareStateSetDeviceStatus(3);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "G29 BED_TEMP%d",
                 (int)((double)ShareStateGetDeviceState().bedTarget[0] / 100.0 + 0.5));
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1028, msg->origin);
        GcodeCmdResAnlAnswerAutoLevel(2);
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static void SetAutoLevelPoints(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:644", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:648", "Set Auto Level Ponits");
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        UpdataPara para = ShareStateGetUpdataPara();
        switch (text[0]) {
        case '3':
            para.levelPointsX = 3;
            para.levelPointsY = 3;
            break;
        case '4':
            para.levelPointsX = 4;
            para.levelPointsY = 4;
            break;
        case '5':
            para.levelPointsX = 5;
            para.levelPointsY = 5;
            break;
        }
        logcImpl(1, "Control/PrintfManager.c:674", "auto level ponits; x = %d, y = %d", para.levelPointsX,
                 para.levelPointsY);
        ShareStateSetUpdataPara(para);
    } else {
        logcImpl(2, "Control/PrintfManager.c:685", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetHotendPid(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:700", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    logcImpl(1, "Control/PrintfManager.c:705", "Set Hotend Pid");
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M301", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
    } else {
        data.data = (uint8_t *)"M301";
        data.len = 4;
    }
    PrintControlQueueGcode(1029, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetBedPid(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:736", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    logcImpl(1, "Control/PrintfManager.c:741", "Set Bed Pid");
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M304", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
    } else {
        data.data = (uint8_t *)"M304";
        data.len = 4;
    }
    PrintControlQueueGcode(1030, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void ControlDeviceReset(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:772", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:776", "Control Device Reset");
    ProtobufCBinaryData data = {0};
    data.data = (uint8_t *)"M502";
    data.len = 4;
    PrintControlQueueGcode(1031, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetStepValue(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:795", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    logcImpl(1, "Control/PrintfManager.c:800", "Set step value");
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M92", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
        PrintControlQueueGcode(1033, 0, &data, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:814", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetMaxAcceleration(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:830", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:834", "Set Max Acceleration");
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "SET_VELOCITY_LIMIT ACCEL=%s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1034, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:846", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetMaxSpeed(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:861", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:865", "Set Max Speed");
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "SET_VELOCITY_LIMIT VELOCITY=%s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1035, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:877", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetMaxJerk(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:892", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:896", "Set Max Jerk");
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "SET_VELOCITY_LIMIT ACCEL_TO_DECEL=%s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1036, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:908", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetMaxCorner(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:922", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:926", "Set Max Corner");
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "SET_VELOCITY_LIMIT SQUARE_CORNER_VELOCITY=%s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1037, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:938", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetPressureAdvance(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:952", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:956", "Set Pressure Advance");
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "SET_PRESSURE_ADVANCE ADVANCE=%s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1038, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:968", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetMultiColorMatch(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:982", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:986", "Set MultiColor Match");
    if (request->has_cmdstr) {
        UpdataPara para = ShareStateGetUpdataPara();
        char *match = para.colorToMaterial;
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        memset(match, 0, 256);
        memcpy(match, request->cmdstr.data, request->cmdstr.len);
        ShareStateSetUpdataPara(para);
        logcImpl(1, "Control/PrintfManager.c:996", "Set colorToMaterial = %s\n", match);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "BOX_MODIFY_TN %s", text);
        logcImpl(1, "Control/PrintfManager.c:999", "multicolor is (%s)", gcode);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2029, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1005", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetSmoothTime(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1020", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1024", "Set Smooth Time");
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "SET_PRESSURE_ADVANCE SMOOTH_TIME=%s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1039, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1036", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void EnablePressureAdvance(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1050", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1054", "Enable Pressure Advance");
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "ENABLE_PRESSURE_ADVANCE VALUE=%s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1040, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1066", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetPrintSpeed(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1081", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1085", "Set Print Speed");
    if (request->has_cmdstr) {
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "%s %s SAVE1", "M220", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1043, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1097", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetPrintFlow(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1111", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1115", "Set Print flow");
    if (request->has_cmdstr) {
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "%s %s SAVE1", "M221", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1044, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1128", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetMaterialDetect(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1144", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    logcImpl(1, "Control/PrintfManager.c:1149", "Set Material Delect");
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M412", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
        PrintControlQueueGcode(1041, 0, &data, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1162", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetPowerLossSw(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1178", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    logcImpl(1, "Control/PrintfManager.c:1183", "Set Power Loss Sw");
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M413", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
        PrintControlQueueGcode(1042, 0, &data, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1196", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetCrTouchControl(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1212", "unpack failed\n");
        return;
    }
    char gcode[100] = {0};
    logcImpl(1, "Control/PrintfManager.c:1217", "Set Cr Touch control");
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M280", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
        PrintControlQueueGcode(1045, 0, &data, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1230", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetInsertFilament(MsgFrame *msg)
{
    logcImpl(1, "Control/PrintfManager.c:1243", "Set Insert Filament");
    PrintControlClearSerialPending();
    ProtobufCBinaryData data = {0};
    data.data = (uint8_t *)"M108";
    data.len = 4;
    PrintControlQueueGcodeFirst(1049, 0, &data, 20);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[8192] = {0};
    size_t len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6083, packed, len);
    size_t size = len + 16;
    MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1258");
}

static void SetPrintGcodeMacro(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1270", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1274", "set print gcode macro");
    if (request->has_cmdstr) {
        char gcode[256] = {0};
        memcpy(gcode, request->cmdstr.data, request->cmdstr.len);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1050, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1283", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetPrintConsoleControl(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1297", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1301", "set print console control");
    if (request->has_cmdstr) {
        char gcode[256] = {0};
        memcpy(gcode, request->cmdstr.data, request->cmdstr.len);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 1051, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1310", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetRestartKlipper(MsgFrame *msg)
{
    logcImpl(1, "Control/PrintfManager.c:1322", "set print restart klipper");
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("gcode/restart", params, 2011, msg->origin);
}

static void SetFirmwareRestart(MsgFrame *msg)
{
    logcImpl(1, "Control/PrintfManager.c:1334", "set print firmware restart");
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("gcode/firmware_restart", params, 2012, msg->origin);
}

static void SetResonanceTest(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1348", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1352", "set resonance test");
    if (request->has_cmdstr) {
        ShareStateSetDeviceStatus(4);
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "INPUTSHAPER %s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2013, msg->origin);
        GcodeCmdResAnlAnswerResonance(2);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1371", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetBeltTension(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1385", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1389", "set belt tension");
    if (request->has_cmdstr) {
        ShareStateSetDeviceStatus(13);
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "BELT_TENSION %s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2014, msg->origin);
        GcodeCmdResAnlAnswerBeltTension(2);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1408", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetCutterCalibrate(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1422", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1426", "set cutter calibrate");
    if (request->has_cmdstr) {
        ShareStateSetDeviceStatus(14);
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "CALIBRATE_CUT_POS %s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2015, msg->origin);
        GcodeCmdResAnlAnswerCutter(2);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1445", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetDoubleZCalibrate(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1460", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1464", "set double z calibrate");
    if (request->has_cmdstr) {
        ShareStateSetDeviceStatus(16);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string("Z_AXIS_CALIBRATION"));
        PrintControlQueueRequest("gcode/script", params, 2039, msg->origin);
        GcodeCmdResAnlAnswerZCalibrate(2);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1478", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetRetryMaterialBox(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1492", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1496", "set retry material box");
    if (request->has_cmdstr) {
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "BOX_TNN_RETRY_PROCESS");
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2016, msg->origin);
        GcodeCmdResAnlAnswerBoxRetry(2);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1511", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetClearMaterialBox(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1525", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1529", "set clear material box");
    if (request->has_cmdstr) {
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "BOX_ERROR_CLEAR");
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2017, msg->origin);
        if (ControllerLoadingInProgress() != 0) {
            logcImpl(2, "Control/PrintfManager.c:1543",
                     "The equipment is loading and unloading materials, try to abort gcode macro\n");
            AppFuncModuleSetMacroRunning(0);
        }
    } else {
        logcImpl(2, "Control/PrintfManager.c:1547", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetRetryMotor(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1561", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1565", "set retry motor");
    if (request->has_cmdstr) {
        char text[200] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "MOTOR_CLEAR_ERR_WARN_CODE NUM=0 DATA=5");
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2018, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1577", "Error control instruction\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void SetQuietMode(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1591", "quietmode failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1595", "set quietmode");
    if (request->has_int_v) {
        char gcode[16] = {0};
        if (request->int_v == 0) {
            snprintf(gcode, sizeof(gcode), "Qmode_exit");
        } else if (request->int_v == 1) {
            snprintf(gcode, sizeof(gcode), "Qmode");
        }
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2020, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1607", "Error control instruction\n");
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static void SetLoadMaterialResult(int progress)
{
    logcImpl(1, "Control/PrintfManager.c:1619", "user set load material result = %d", progress);
    int state = -1;
    switch (progress) {
    case 0:
        state = 0;
        break;
    case 1:
        state = 11;
        break;
    case 2:
        state = 12;
        break;
    case 3:
        state = 13;
        break;
    case 100:
        state = 100;
        break;
    }
    if (state != -1) {
        ShareStateSetLoadMaterial(state);
    }
    if (progress == 100) {
        DataTrackingCfsActionEnd(progress);
    }
}

static void SetLoadMaterial(MsgFrame *msg)
{
    LoadQuitMaterial *request = load_quit_material__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1642", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1646", "set load material");
    struct json_object *gcodes = *ConfigAnlGetLoadMaterialGcode();
    if (gcodes == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1649", "load material macro fail\n");
        GcodeCmdRes res = GCODE_CMD_RES__INIT;
        res.result = 0;
        unsigned char packed[8192] = {0};
        size_t len = gcode_cmd_res__pack(&res, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6097, packed, len);
        size_t size = len + 16;
        MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1655");
        SetLoadMaterialResult(100);
        load_quit_material__free_unpacked(request, NULL);
        return;
    }
    SetLoadMaterialResult(0);
    SetQuitMaterialResult(0);
    logcImpl(1, "Control/PrintfManager.c:1667", "load material = %s", json_object_to_json_string(gcodes));
    AppFuncModuleAddGcodeMacro(*ConfigAnlGetLoadMaterialGcode(), SetLoadMaterialResult);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[8192] = {0};
    size_t len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6097, packed, len);
    size_t size = len + 16;
    MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1676");
    load_quit_material__free_unpacked(request, NULL);
}

static void SetQuitMaterialResult(int progress)
{
    logcImpl(1, "Control/PrintfManager.c:1688", "user set quit material result = %d", progress);
    int state = -1;
    switch (progress) {
    case 0:
        state = 0;
        break;
    case 1:
        state = 11;
        break;
    case 2:
        state = 12;
        break;
    case 3:
        state = 13;
        break;
    case 4:
        state = 14;
        break;
    case 100:
        state = 100;
        break;
    }
    if (state != -1) {
        ShareStateSetQuitMaterial(state);
    }
}

static void SetQuitMaterial(MsgFrame *msg)
{
    LoadQuitMaterial *request = load_quit_material__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1710", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1714", "set quit material");
    struct json_object *gcodes = *ConfigAnlGetQuitMaterialGcode();
    if (gcodes == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1717", "quit material macro fail\n");
        GcodeCmdRes res = GCODE_CMD_RES__INIT;
        res.result = 0;
        unsigned char packed[8192] = {0};
        size_t len = gcode_cmd_res__pack(&res, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6099, packed, len);
        size_t size = len + 16;
        MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1723");
        SetQuitMaterialResult(100);
        load_quit_material__free_unpacked(request, NULL);
        return;
    }
    SetLoadMaterialResult(0);
    SetQuitMaterialResult(0);
    logcImpl(1, "Control/PrintfManager.c:1735", "quit material = %s", json_object_to_json_string(gcodes));
    AppFuncModuleAddGcodeMacro(*ConfigAnlGetQuitMaterialGcode(), SetQuitMaterialResult);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[8192] = {0};
    size_t len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6099, packed, len);
    size_t size = len + 16;
    MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1744");
    load_quit_material__free_unpacked(request, NULL);
}

static void SetLoadMultiColorResult(int progress)
{
    logcImpl(1, "Control/PrintfManager.c:1756", "user set load multicolor material result = %d", progress);
    int state = -1;
    switch (progress) {
    case 0:
        state = 0;
        break;
    case 1:
        state = 31;
        break;
    case 2:
        state = 32;
        break;
    case 3:
        state = 33;
        break;
    case 4:
        state = 34;
        break;
    case 5:
        state = 35;
        break;
    case 6:
        state = 36;
        break;
    case 100:
        state = 100;
        break;
    }
    if (state != -1) {
        ShareStateSetLoadMaterial(state);
    }
    if (progress == 100) {
        DataTrackingCfsActionEnd(progress);
    }
}

static void SetQuitMultiColorResult(int progress)
{
    logcImpl(1, "Control/PrintfManager.c:1782", "user set quit material result = %d", progress);
    int state = -1;
    switch (progress) {
    case 0:
        state = 0;
        break;
    case 1:
        state = 31;
        break;
    case 2:
        state = 32;
        break;
    case 3:
        state = 33;
        break;
    case 4:
        state = 34;
        break;
    case 100:
        state = 100;
        break;
    }
    if (state != -1) {
        ShareStateSetQuitMaterial(state);
    }
    if (progress == 100) {
        DataTrackingCfsActionEnd(progress);
    }
}

static void SetLoadMultiColor(MsgFrame *msg)
{
    LoadQuitMaterial *request = load_quit_material__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1806", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1810", "set load MultiColor material");
    struct json_object *gcodes = *ConfigAnlGetBoxLoadMaterialGcode();
    if (gcodes == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1813", "load material macro fail\n");
        GcodeCmdRes res = GCODE_CMD_RES__INIT;
        res.result = 0;
        unsigned char packed[8192] = {0};
        size_t len = gcode_cmd_res__pack(&res, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6117, packed, len);
        size_t size = len + 16;
        MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1819");
        SetLoadMultiColorResult(100);
        load_quit_material__free_unpacked(request, NULL);
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1826", "material->has_materiaid: = %d", request->has_materiaid);
    if (request->has_materiaid) {
        char text[200] = {0};
        memcpy(text, request->materiaid.data, request->materiaid.len);
        logcImpl(1, "Control/PrintfManager.c:1831", "material->materiaid.data = %s, material->materiaid.len = %d",
                 request->materiaid.data, request->materiaid.len);
        DataTrackingCfsActionStart("load", text);
        for (int i = 0; json_object_array_length(gcodes) > (size_t)i; i++) {
            struct json_object *item = json_object_array_get_idx(gcodes, i);
            if (strstr(json_object_get_string(item), "BOX_LOAD_MATERIAL_EXTRUDE_MATERIAL") != NULL) {
                char step[256] = {0};
                snprintf(step, sizeof(step), "BOX_LOAD_MATERIAL_EXTRUDE_MATERIAL TNN=%s", text);
                json_object_set_string(item, step);
            } else if (strstr(json_object_get_string(item), "BOX_LOAD_MATERIAL_MATERIAL_FLUSH") != NULL) {
                char step[256] = {0};
                snprintf(step, sizeof(step), "BOX_LOAD_MATERIAL_MATERIAL_FLUSH TNN=%s", text);
                json_object_set_string(item, step);
            }
        }
    } else {
        DataTrackingCfsActionStartSelected("load");
    }
    SetQuitMultiColorResult(0);
    SetLoadMultiColorResult(0);
    logcImpl(1, "Control/PrintfManager.c:1860", "load material = %s", json_object_to_json_string(gcodes));
    AppFuncModuleAddGcodeMacro(*ConfigAnlGetBoxLoadMaterialGcode(), SetLoadMultiColorResult);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[8192] = {0};
    size_t len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6117, packed, len);
    size_t size = len + 16;
    MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1869");
    load_quit_material__free_unpacked(request, NULL);
}

static void SetQuitMultiColor(MsgFrame *msg)
{
    LoadQuitMaterial *request = load_quit_material__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1884", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1888", "set quit material");
    if (request->has_materiaid) {
        char text[200] = {0};
        memcpy(text, request->materiaid.data, request->materiaid.len);
        DataTrackingCfsActionStart("unload", text);
    } else {
        DataTrackingCfsActionStartSelected("unload");
    }
    struct json_object *gcodes = *ConfigAnlGetBoxQuitMaterialGcode();
    if (gcodes == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1899", "quit material macro fail\n");
        GcodeCmdRes res = GCODE_CMD_RES__INIT;
        res.result = 0;
        unsigned char packed[8192] = {0};
        size_t len = gcode_cmd_res__pack(&res, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6119, packed, len);
        size_t size = len + 16;
        MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1905");
        SetQuitMultiColorResult(100);
        load_quit_material__free_unpacked(request, NULL);
        return;
    }
    SetQuitMultiColorResult(0);
    SetLoadMultiColorResult(0);
    logcImpl(1, "Control/PrintfManager.c:1918", "quit material = %s", json_object_to_json_string(gcodes));
    AppFuncModuleAddGcodeMacro(*ConfigAnlGetBoxQuitMaterialGcode(), SetQuitMultiColorResult);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = 1;
    unsigned char packed[8192] = {0};
    size_t len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6119, packed, len);
    size_t size = len + 16;
    MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:1927");
    load_quit_material__free_unpacked(request, NULL);
}

static void SetRefreshRfidMaterial(MsgFrame *msg)
{
    RefreshRfidMaterial *request = refresh_rfid_material__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:1941", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:1945", "Set refresh rfid material Match");
    if (request->has_boxid && request->has_materialid) {
        int slots = 0;
        char text[200] = {0};
        memcpy(text, request->materialid.data, request->materialid.len);
        if (strcmp("A", text) == 0) {
            slots = 1;
        }
        if (strcmp("B", text) == 0) {
            slots = 2;
        }
        if (strcmp("C", text) == 0) {
            slots = 4;
        }
        if (strcmp("D", text) == 0) {
            slots = 8;
        }
        logcImpl(1, "Control/PrintfManager.c:1956", "material->materialid.data (%s), tmp : %d", text, slots);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "BOX_INFO_REFRESH ADDR=%d NUM=%d", request->boxid, slots);
        logcImpl(1, "Control/PrintfManager.c:1961", "refresh cmd is (%s)", gcode);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2030, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:1967", "Error control instruction\n");
    }
    if (request->has_allrefresh) {
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "BOX_INFO_REFRESH ADDR=%d NUM=15", request->boxid);
        logcImpl(1, "Control/PrintfManager.c:1973", "all refresh rfid cmd is (%s)", gcode);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2030, msg->origin);
    }
    refresh_rfid_material__free_unpacked(request, NULL);
}

static void *LaserCalibrationThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "LaserCalib");
    int result = AppFuncModuleLaserCalibration();
    logcImpl(1, "Control/PrintfManager.c:1993", "laser calibration result = %d\n", result);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    if (result == 0) {
        res.result = 1;
    } else {
        res.result = 0;
    }
    unsigned char packed[8192] = {0};
    size_t len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6101, packed, len);
    size_t size = len + 16;
    MSG_REPLY(laserCalibrationAsker, frame, size, "Control/PrintfManager.c:2003");
    return NULL;
}

static void SetLaserCalibration(MsgFrame *msg)
{
    logcImpl(1, "Control/PrintfManager.c:2015", "set laser calibration\n");
    laserCalibrationAsker = msg->origin;
    pthread_t thread;
    if (pthread_create(&thread, NULL, LaserCalibrationThread, NULL) != 0) {
        logcImpl(3, "Control/PrintfManager.c:2021", "create pthread error!\n");
        return;
    }
    pthread_detach(thread);
}

static void SetEndPrintPoint(MsgFrame *msg)
{
    logcImpl(1, "Control/PrintfManager.c:2034", "set end print point");
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string("END_PRINT"));
    PrintControlQueueRequest("gcode/script", params, 2022, msg->origin);
}

static char CanExcludeObject(void)
{
    char refused = 1;
    char text[1048576] = {0};
    ControllerReadObjectShm(text, sizeof(text));
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL || !json_object_is_type(root, json_type_object)) {
        logcImpl(2, "Control/PrintfManager.c:2054", "get object info fail\n");
    } else {
        struct json_object *objects = SystemCmdJsonGet(root, "objects", json_type_array);
        struct json_object *excluded = SystemCmdJsonGet(root, "excluded_objects", json_type_array);
        if (objects == NULL || excluded == NULL) {
            logcImpl(2, "Control/PrintfManager.c:2061", "get objects or excluded_objects info fail\n");
        } else {
            int count = json_object_array_length(objects);
            int excludedCount = json_object_array_length(excluded);
            logcImpl(1, "Control/PrintfManager.c:2068", "objects = %d, excluded = %d", count, excludedCount);
            if (count - excludedCount > 1) {
                refused = 0;
            } else {
                logcImpl(2, "Control/PrintfManager.c:2072", "only one object\n");
                AppPrintSetFault(522, "only one object", NULL, 0);
            }
        }
    }
    if (root != NULL) {
        json_object_put(root);
    }
    return refused;
}

static void SetExcludeObject(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2090", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2094", "set exclude object");
    if (CanExcludeObject() != 0) {
        logcImpl(2, "Control/PrintfManager.c:2096", "Not responding to exclusions\n");
    } else if (request->has_bytes_v) {
        char text[200] = {0};
        memcpy(text, request->bytes_v.data, request->bytes_v.len);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "EXCLUDE_OBJECT NAME=%s", text);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2025, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:2109", "Error control instruction\n");
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static void SetMaintainPara(MsgFrame *msg)
{
    SetMaintainItem *request = set_maintain_item__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2123", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2127", "set maintain para");
    char name[256] = {0};
    char variable[256] = {0};
    int value = 0;
    memcpy(name, request->title_1.data, request->title_1.len);
    memcpy(variable, request->title_2.data, request->title_2.len);
    value = request->value;
    char gcode[1024] = {0};
    snprintf(gcode, sizeof(gcode), "SET_MAINTENANCE_ITEM_VARIABLE NAME=%s VARIABLE=%s VALUE=%d", name, variable, value);
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 2026, msg->origin);
    set_maintain_item__free_unpacked(request, NULL);
}

static void SetHardwareConfig(MsgFrame *msg)
{
    ModifyHwConfig *request = modify_hw_config__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2157", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2161", "set hardware config");
    char gcode[1024] = {0};
    if (request->has_nozzlediameter) {
        snprintf(&gcode[strlen(gcode)], 1024 - strlen(gcode), "SET_NOZZLE_DIAMETER VALUE=%.3f",
                 request->nozzlediameter);
    } else {
        logcImpl(2, "Control/PrintfManager.c:2168", "Error control instruction\n");
    }
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 2038, msg->origin);
    modify_hw_config__free_unpacked(request, NULL);
}

static void SetMeshInfo(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2186", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2190", "set mesh info");
    if (request->has_bytes_v) {
        char text[request->bytes_v.len + 1];
        __builtin_memset(text, 0, sizeof(text));
        memcpy(text, request->bytes_v.data, request->bytes_v.len);
        struct json_object *root = json_tokener_parse(text);
        PrintControlQueueRequest("update_mesh", root, 2028, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:2200", "Error control instruction\n");
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static void TraverseGcodeFiles(MsgFrame *msg)
{
    GetGcodeFIleList *request = get_gcode_file_list__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2215", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2220", "traverse sort = %d, path = %s", request->sort, request->path.data);
    int count = GcodeCmdResAnlListGcodeFiles((char *)request->path.data, request->sort,
                                             FileManagerGetTmpGcodeFileInfoPath());
    char countText[16] = {0};
    snprintf(countText, sizeof(countText), "%d", count);
    GcodeCmdRes res = GCODE_CMD_RES__INIT;
    res.result = count >= 0;
    res.has_resstr = 1;
    res.resstr.data = (uint8_t *)countText;
    res.resstr.len = strlen(countText) + 1;
    unsigned char packed[8192] = {0};
    size_t len = gcode_cmd_res__pack(&res, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6137, packed, len);
    size_t size = len + 16;
    MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:2234");
    unsigned char packedList[8192] = {0};
    size_t listLen = get_gcode_file_list__pack(request, packedList);
    MsgFrame listFrame;
    MSG_FRAME_FILL(listFrame, MSG_ORIGIN_CONTROLLER, 6144, packedList, listLen);
    size_t listSize = listLen + 16;
    MSG_REPLY(msg->origin, listFrame, listSize, "Control/PrintfManager.c:2239");
    get_gcode_file_list__free_unpacked(request, NULL);
}

static void GetCurrentXyz(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2254", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2258", "get dev cur xyz local");
    char gcode[100] = {0};
    ProtobufCBinaryData data = {0};
    if (request->has_cmdstr) {
        char text[50] = {0};
        memcpy(text, request->cmdstr.data, request->cmdstr.len);
        snprintf(gcode, sizeof(gcode), "%s %s", "M114", text);
        data.data = (uint8_t *)gcode;
        data.len = strlen(gcode);
    } else {
        data.data = (uint8_t *)"M114";
        data.len = 4;
    }
    PrintControlQueueGcode(104, 0, &data, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void GetSdGcodeImage(MsgFrame *msg)
{
    ControlRange *request = control_range__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2289", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2293", "Get Sd Gcode Image");
    if (access(FileManagerGetTmpHumbnailPath(), F_OK) == 0) {
        char cmd[100] = {0};
        snprintf(cmd, sizeof(cmd), "rm %s/* && sync", FileManagerGetTmpHumbnailPath());
        logcImpl(1, "Control/PrintfManager.c:2299", "system cmd str = %s", cmd);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/PrintfManager.c:2304", "system fail! res = %s\n", output);
            logcImpl(3, "Control/PrintfManager.c:2305", "delete sd old gcode image error\n");
        }
    }
    GcodeImageRange range;
    range.current = request->start;
    range.start = request->start;
    range.end = request->end;
    GcodeCmdResAnlSetImageRange(range);
    PrintControlGetThumbnail(FileManagerGetTmpGcodeFileInfoPath(), msg->origin, 1);
    control_range__free_unpacked(request, NULL);
}

static void GetSdGcodePhoto(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2331", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2335", "get sd gcode photo");
    if (request->has_cmdstr) {
        PrintInfoJob job = {0};
        strcat(job.previewPath, FileManagerGetTmpTempImagePath());
        int result = GcodEmetadataSaveImage((char *)request->cmdstr.data, &job, 0);
        logcImpl(1, "Control/PrintfManager.c:2342", "updata Get Sd Gcode Photo Result = %d", result);
        GcodePhotoInfoRes gcodePhotoInfoRes = GCODE_PHOTO_INFO_RES__INIT;
        gcodePhotoInfoRes.result = result;
        gcodePhotoInfoRes.start_pixel = job.previewStartPixel;
        gcodePhotoInfoRes.end_pixel = job.previewEndPixel;
        gcodePhotoInfoRes.model_height = job.modelHeight;
        gcodePhotoInfoRes.layer_height = job.layerHeight;
        gcodePhotoInfoRes.path.data = (uint8_t *)job.previewPath;
        gcodePhotoInfoRes.path.len = strlen(job.previewPath) + 1;
        unsigned char packed[8192] = {0};
        size_t len = gcode_photo_info_res__pack(&gcodePhotoInfoRes, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6141, packed, len);
        size_t size = len + 16;
        MSG_REPLY(msg->origin, frame, size, "Control/PrintfManager.c:2357");
    } else {
        logcImpl(2, "Control/PrintfManager.c:2361", "No file id specified to get normal image\n");
    }
    gcode_cmd__free_unpacked(request, NULL);
}

static void GetBoxSensorState(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2377", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2381", "get box sensor state");
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("filament_state_get", params, 2024, msg->origin);
    mutable_type_data__free_unpacked(request, NULL);
}

static void GetMcuVersion(MsgFrame *msg)
{
    logcImpl(1, "Control/PrintfManager.c:2395", "system get mcu version");
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest("getBootLoaderVersion", params, 2019, msg->origin);
}

static void GetGsensorExist(MsgFrame *msg)
{
    MultiGsensor *request = multi_gsensor__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2409", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2413", "get gsensor exist");
    char method[1024] = {0};
    strcat(method, "getAdxl345Status");
    if (request->has_multi_gsensor_x) {
        strcat(method, "_x");
    } else if (request->has_multi_gsensor_y) {
        strcat(method, "_y");
    } else if (!request->has_multi_gsensor_all) {
        logcImpl(2, "Control/PrintfManager.c:2420", "Error control instruction\n");
    }
    struct json_object *params = json_object_new_object();
    PrintControlQueueRequest(method, params, 2023, msg->origin);
    multi_gsensor__free_unpacked(request, NULL);
}

static void StartLaserTest(MsgFrame *msg)
{
    if (msg == NULL || msg->data == NULL) {
        return;
    }
    int step = atoi((char *)msg->data);
    logcImpl(1, "Control/PrintfManager.c:2440", "startLaserTest step =%d \n", step);
    if (step == 9) {
        AppFuncModuleSendLaserVersion();
        return;
    }
    AppFuncModuleLaserTest(step);
}

static void StartAiDetectTest(MsgFrame *msg)
{
    if (msg == NULL || msg->data == NULL) {
        return;
    }
    int step = atoi((char *)msg->data);
    logcImpl(1, "Control/PrintfManager.c:2460", "startAiDetectTest step =%d \n", step);
    AppFuncModuleAiDetectTest(step);
}

static void SetCfsPrint(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2474", "unpack failed\n");
        return;
    }
    char gcode[256] = {0};
    if (request->has_int_v) {
        if (request->int_v != 0) {
            strcat(gcode, "BOX_ENABLE_CFS_PRINT ENABLE=1");
            MaterialDetectSetBoxEnable(1);
        } else {
            strcat(gcode, "BOX_ENABLE_CFS_PRINT ENABLE=0");
            MaterialDetectSetBoxEnable(0);
        }
    }
    logcImpl(1, "Control/PrintfManager.c:2490", "Set cfs print cmd : %s", gcode);
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 2032, msg->origin);
    mutable_type_data__free_unpacked(request, NULL);
}

static void SetAiControlPrefer(MsgFrame *msg)
{
    AiControlPrefer *request = ai_control_prefer__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2510", "unpack failed\n");
        return;
    }
    logcImpl(1, "Control/PrintfManager.c:2514", "Set ai_control_prefer Match has_sw=%d, has_waste_switch=%d\n",
             request->has_sw, request->has_waste_switch);
    char gcode[256] = "LOAD_AI_SET_AI_CONTROL_PREFER";
    size_t len = strlen(gcode);
    if (request->has_sw) {
        logcImpl(1, "Control/PrintfManager.c:2521", "ai_prefer->sw : %d", request->sw);
        int added = snprintf(&gcode[len], 256 - len, " SWITCH=%d", request->sw);
        if (added > 0) {
            len += added;
        }
    }
    if (request->has_waste_switch) {
        logcImpl(1, "Control/PrintfManager.c:2530", "ai_prefer->waste_switch : %d", request->waste_switch);
        int addedWaste = snprintf(&gcode[len], 256 - len, " WASTE_SWITCH=%d", request->waste_switch);
        if (addedWaste > 0) {
            len += addedWaste;
        }
    }
    if (request->has_sw || request->has_waste_switch) {
        logcImpl(1, "Control/PrintfManager.c:2539", "set AiControlPrefer cmd is (%s)", gcode);
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2033, msg->origin);
    } else {
        logcImpl(2, "Control/PrintfManager.c:2547", "Error control instruction has_sw=%d, has_waste_switch=%d\n",
                 request->has_sw, request->has_waste_switch);
    }
    ai_control_prefer__free_unpacked(request, NULL);
}

static void SetBoxMoveToSafePos(MsgFrame *msg)
{
    GcodeCmd *request = gcode_cmd__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2563", "unpack failed\n");
        return;
    }
    char gcode[256] = "BOX_MOVE_TO_SAFE_POS\nM400";
    logcImpl(1, "Control/PrintfManager.c:2568", "set BoxMoveToSafePos cmd is (%s)", gcode);
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 2037, msg->origin);
    gcode_cmd__free_unpacked(request, NULL);
}

static void SyncModifyMaterial(MsgFrame *msg)
{
    MutableTypeData *request = mutable_type_data__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2586", "unpack failed\n");
        return;
    }
    if (request->has_bytes_v) {
        char text[request->bytes_v.len + 1];
        memset(text, 0, sizeof(text));
        memcpy(text, request->bytes_v.data, request->bytes_v.len);
        logcImpl(1, "Control/PrintfManager.c:2596", "sync modify material info : %s\n", text);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 8508, msg->data, msg->len);
        size_t size = msg->len + 16;
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
        MSG_SEND(MSG_ORIGIN_APP, frame, size);
        MSG_SEND(MSG_ORIGIN_WEB, frame, size);
        struct json_object *root = json_tokener_parse(text);
        if (root != NULL) {
            multicolor_add_task("modify", root);
            json_object_put(root);
        }
    }
    mutable_type_data__free_unpacked(request, NULL);
}

static void SetDryBox(MsgFrame *msg)
{
    DryBox *request = dry_box__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Control/PrintfManager.c:2616", "unpack failed\n");
        return;
    }
    char gcode[256] = {0};
    switch (request->mode) {
    case 0:
    case 1:
    case 2:
    case 3:
        snprintf(gcode, sizeof(gcode), "BOX_SET_DRY_MODE ADDR=%d MODE=%d NUM=%d TARGET_TEMP=%d TOTAL_TIME=%d",
                 request->boxid, request->mode, request->storeid, request->temp, request->time);
        if (request->has_materialtype) {
            char material[32] = {0};
            memcpy(material, request->materialtype.data,
                   request->materialtype.len >= 31 ? 31 : request->materialtype.len);
            multicolor_set_box_info(request->boxid, request->storeid, material);
        }
        break;
    case 5:
        snprintf(gcode, sizeof(gcode), "BOX_AUTO_SET_DRY_MODE ADDR=%d ENABLE=%d KEEP_DRY_BIN_CHOICE=%d", request->boxid,
                 request->autosw, request->storeid);
        break;
    case 6:
        snprintf(gcode, sizeof(gcode), "BOX_SET_AUTO_HUMIDITY_MODE ADDR=%d ENABLE=%d KEEP_DRY_BIN_CHOICE=%d",
                 request->boxid, request->autodehumidifysw, request->storeid);
        break;
    case 7:
        snprintf(gcode, sizeof(gcode), "BOX_PAUSE_DRY ADDR=%d NUM=%d", request->boxid, request->storeid);
        break;
    case 8:
        snprintf(gcode, sizeof(gcode), "BOX_CONTINUE_DRY ADDR=%d NUM=%d", request->boxid, request->storeid);
        break;
    default:
        break;
    }
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(gcode));
    PrintControlQueueRequest("gcode/script", params, 2043, msg->origin);
    logcImpl(1, "Control/PrintfManager.c:2660", "set dry box id : %d cmd is (%s)\n", request->boxid, gcode);
    int store = request->has_storeid ? request->storeid : 0;
    int temp = request->has_temp ? request->temp : 0;
    int time = request->has_time ? request->time : 0;
    int humidity = request->has_humidity ? request->humidity : -1;
    int autoDry = request->has_autosw ? request->autosw : -1;
    int autoDehumidify = request->has_autodehumidifysw ? request->autodehumidifysw : -1;
    DataTrackingCfsDryMode((unsigned char)request->boxid, store, request->mode, temp, time, humidity, autoDry,
                           autoDehumidify);
    dry_box__free_unpacked(request, NULL);
}

int PrintfManagerCommand(MsgFrame msg)
{
    switch ((unsigned int)msg.cmd) {
    case 6040:
        StopTempHeating(&msg);
        break;
    case 6012:
        ReturnHome(&msg);
        break;
    case 6014:
        ControlXyzMove(&msg);
        break;
    case 6016:
        AssistLevelMove(&msg);
        break;
    case 6042:
        SetAxisRecoup(&msg);
        break;
    case 6030:
        SetMotorLock(&msg);
        break;
    case 6032:
        SetMotorUnlock(&msg);
        break;
    case 6044:
        SetNozzleTemp(&msg);
        break;
    case 6046:
        SetBedTemp(&msg);
        break;
    case 6018:
        SetOpenFan(&msg);
        break;
    case 6020:
        SetStopFan(&msg);
        break;
    case 6022:
        SetLightValue(&msg);
        break;
    case 6024:
        TurnOffHeaters(&msg);
        break;
    case 6034:
        AbsolutePositioning(&msg);
        break;
    case 6036:
        RelativePositioning(&msg);
        break;
    case 6026:
        DeviceAutoLevel(&msg);
        break;
    case 6028:
        SetAutoLevelPoints(&msg);
        break;
    case 6048:
        SetHotendPid(&msg);
        break;
    case 6050:
        SetBedPid(&msg);
        break;
    case 6038:
        ControlDeviceReset(&msg);
        break;
    case 6056:
        SetStepValue(&msg);
        break;
    case 6058:
        SetMaxAcceleration(&msg);
        break;
    case 6060:
        SetMaxSpeed(&msg);
        break;
    case 6062:
        SetMaxJerk(&msg);
        break;
    case 6064:
        SetMaxCorner(&msg);
        break;
    case 6066:
        SetPressureAdvance(&msg);
        break;
    case 6068:
        SetSmoothTime(&msg);
        break;
    case 6070:
        EnablePressureAdvance(&msg);
        break;
    case 6052:
        SetPrintSpeed(&msg);
        break;
    case 6054:
        SetPrintFlow(&msg);
        break;
    case 6072:
        SetMaterialDetect(&msg);
        break;
    case 6074:
        SetPowerLossSw(&msg);
        break;
    case 6076:
        SetCrTouchControl(&msg);
        break;
    case 6078:
        SetHomeOffset(&msg);
        break;
    case 6080:
        SetSaveConfig(&msg);
        break;
    case 6082:
        SetInsertFilament(&msg);
        break;
    case 6084:
        SetPrintGcodeMacro(&msg);
        break;
    case 6086:
        SetPrintConsoleControl(&msg);
        break;
    case 6088:
        SetRestartKlipper(&msg);
        break;
    case 6090:
        SetFirmwareRestart(&msg);
        break;
    case 6092:
        SetResonanceTest(&msg);
        break;
    case 6122:
        SetBeltTension(&msg);
        break;
    case 6124:
        SetCutterCalibrate(&msg);
        break;
    case 6126:
        SetRetryMaterialBox(&msg);
        break;
    case 6128:
        SetClearMaterialBox(&msg);
        break;
    case 6130:
        SetRetryMotor(&msg);
        break;
    case 6094:
        SetQuietMode(&msg);
        break;
    case 6096:
        SetLoadMaterial(&msg);
        break;
    case 6098:
        SetQuitMaterial(&msg);
        break;
    case 6100:
        SetLaserCalibration(&msg);
        break;
    case 6102:
        SetEndPrintPoint(&msg);
        break;
    case 6104:
        SetExcludeObject(&msg);
        break;
    case 6106:
        SetMaintainPara(&msg);
        break;
    case 6108:
        SetHardwareConfig(&msg);
        break;
    case 6112:
        SetMeshInfo(&msg);
        break;
    case 6136:
        TraverseGcodeFiles(&msg);
        break;
    case 6142:
        GetCurrentXyz(&msg);
        break;
    case 6138:
        GetSdGcodeImage(&msg);
        break;
    case 6140:
        GetSdGcodePhoto(&msg);
        break;
    case 6147:
        GetBoxSensorState(&msg);
        break;
    case 6518:
        GetMcuVersion(&msg);
        break;
    case 6145:
        GetGsensorExist(&msg);
        break;
    case 8500:
        SetMultiColorMatch(&msg);
        break;
    case 6114:
        SetChamberTemp(&msg);
        break;
    case 6116:
        SetLoadMultiColor(&msg);
        break;
    case 6118:
        SetQuitMultiColor(&msg);
        break;
    case 6120:
        SetRefreshRfidMaterial(&msg);
        break;
    case 6149:
        StartLaserTest(&msg);
        break;
    case 6151:
        StartAiDetectTest(&msg);
        break;
    case 8509:
        SyncModifyMaterial(&msg);
        break;
    case 8511:
        SetCfsPrint(&msg);
        break;
    case 6132:
        SetAiControlPrefer(&msg);
        break;
    case 6134:
        SetBoxMoveToSafePos(&msg);
        break;
    case 6153:
        SetDoubleZCalibrate(&msg);
        break;
    case 6110:
        SetDryBox(&msg);
        break;
    default:
        logcImpl(2, "Control/PrintfManager.c:2768", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
        break;
    }
    return 0;
}

int PrintfManagerInit(void)
{
    logcImpl(1, "Control/PrintfManager.c:2783", "print manager init");
    PrintKlipperInit();
    return 0;
}

int PrintfManagerExceptionHandleSemPost(void)
{
    logcImpl(2, "Control/PrintfManager.c:2797", "PrintfManagerExceptionHandleSemPost");
    PrintControlFlush();
    return 0;
}
