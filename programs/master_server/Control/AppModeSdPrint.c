/* The print mode: a thread prepares the printer (homes, heats, looks for objects, levels, calibrates the flow) and
 * hands the file to klippy, another one stops a print. master-server 1.1.8.0's Control/AppModeSdPrint.c
 * (0x8fea8-0x99e28), 1:1 reference in stock's function order. GPLv3. */
#define _GNU_SOURCE
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/msg.h>
#include <time.h>
#include <unistd.h>

#include <json-c/json.h>

#include "AiMode.h"
#include "AppFuncModule.h"
#include "AppModeSdPrint.h"
#include "AppPrint.h"
#include "ConfigAnl.h"
#include "Controller.h"
#include "DataTracking.h"
#include "DataTrackingCfs.h"
#include "DataTrackingPrintLifecycle.h"
#include "DataTrackingSelfTest.h"
#include "EmptyPrintDetect.h"
#include "FileManager.h"
#include "MasterServer.pb-c.h"
#include "MaterialDetect.h"
#include "MsgSend.h"
#include "PrintControl.h"
#include "PrinterConfigBridge.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SocketKlipper.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "TimeUtils.h"
#include "powerLossPrepare.h"
#include "../Base/PluginGcode/gcode_point.h"
#include "logc.h"

enum { SD_PRINT_SYNC_MTYPE = 5002, MASTER_CORE_ORIGIN = 20, PREPARE_STAGE_DONE = 100 };

static pthread_t printReadyThread;
static pthread_t stopReadyThread;
static char stopReadyBusy;

int SdPrintPowerLossCheck(char *filePath)
{
    int ret = 0;
    int check = PowerLossCheckMaterials(filePath, FileManagerGetLocalGcodeFileInfoPath(), FileManagerGetTnDataPath(), FileManagerGetMaterialBoxInfoPath());

    if (check == 0) {
        if (ShareStateGetDeviceState().materialDetect == 1)
            ret = 1;
    } else if (check == -1) {
        AppPrintSetFault(126, "CFS not detected.", NULL, 0);
        ret = 2;
    }
    return ret;
}

CmdSyncRecv_t CmdSyncRecv(void)
{
    CmdSyncRecv_t msg;

    memset(&msg, 0, sizeof(msg));
    if (ControllerSyncRecv(&msg, SD_PRINT_SYNC_MTYPE, IPC_NOWAIT) <= 0)
        __builtin_memset(&msg, 0, sizeof(msg));
    if (msg.mtype != 0)
        logcImpl(1, "Control/AppModeSdPrint.c:72", "CmdSyncRecv_t; mtype = %d, buf = %s", msg.mtype, msg.buf);
    return msg;
}

int CmdSyncWait(void)
{
    while (true) {
        CmdSyncRecv_t recv = CmdSyncRecv();

        if (recv.mtype != 0)
            return 0;
        usleep(10000);
    }
}

int DelaySelfCalibrationGenericReplyTimeout(int timeout)
{
    time_t start = time(NULL);

    while (true) {
        CmdSyncRecv_t recv = CmdSyncRecv();

        if (recv.mtype != 0)
            return 0;
        if (time(NULL) - start >= timeout) {
            logcImpl(3, "Control/AppModeSdPrint.c:102", "DelaySelfCalibrationGenericReplyTimeout timeout");
            return -1;
        }
        usleep(10000);
    }
}

void CmdSyncFlush(void)
{
    CmdSyncRecv_t recv = {0};

    while (true) {
        if (ControllerSyncRecv(&recv, SD_PRINT_SYNC_MTYPE, IPC_NOWAIT) <= 0)
            break;
        __builtin_memset(&recv, 0, sizeof(recv));
    }
}

void SdPrintGcodeScript(char *script)
{
    struct json_object *params = json_object_new_object();

    json_object_object_add(params, "script", json_object_new_string(script));
    PrintControlQueueRequest("gcode/script", params, SD_PRINT_SYNC_MTYPE, MASTER_CORE_ORIGIN);
}

void SdPrintGcodeFastScript(char *script)
{
    struct json_object *params = json_object_new_object();

    json_object_object_add(params, "script", json_object_new_string(script));
    PrintControlQueueRequest("gcode/fast_script", params, SD_PRINT_SYNC_MTYPE, MASTER_CORE_ORIGIN);
}

void SdPrintMethod(char *method)
{
    struct json_object *params = json_object_new_object();

    PrintControlQueueRequest(method, params, SD_PRINT_SYNC_MTYPE, MASTER_CORE_ORIGIN);
}

void SdPrintResetKlipperStatus(void)
{
    double zAdjust;

    if (!SocketKlipperIsConnected() || ShareStateGetDeviceState().klipperStatus != 3) {
        logcImpl(2, "Control/AppModeSdPrint.c:166", "when disconnecting from klipper, do not reset klipper status\n");
        return;
    }
    zAdjust = ShareStateGetUpdataPara().axisOffset.z / 1000.0 + 0.0; /* stock adds the zero */
    if (ShareStateGetUpdataPara().axisOffset.z != 0) {
        char cmd[1024] = {0};

        snprintf(cmd, sizeof(cmd), "SET_GCODE_OFFSET Z_ADJUST=%.3f MOVE=0\n Z_OFFSET_APPLY_PROBE", zAdjust);
        SdPrintGcodeScript(cmd);
        CmdSyncWait();
    } else {
        logcImpl(1, "Control/AppModeSdPrint.c:179", "z-axis offset is zero");
    }
    SdPrintGcodeScript("M220 S100 SAVE1");
    CmdSyncWait();
    SdPrintGcodeScript("M221 S100 SAVE1");
    CmdSyncWait();
}

int SdPrintManualTcmd(void)
{
    int ret = 0;
    UpdataPara para = ShareStateGetUpdataPara();
    char *colorToMaterial = para.colorToMaterial;
    char *cid = NULL;

    logcImpl(1, "Control/AppModeSdPrint.c:196", "manualTcmd colorToMaterial = %s\n", colorToMaterial);
    if (strlen(colorToMaterial) == 7)
        cid = colorToMaterial + 4;
    else
        ret = 1;
    if (cid != NULL) {
        logcImpl(1, "Control/AppModeSdPrint.c:206", "manualTcmd cid = %s\n", cid);
        SdPrintGcodeScript(cid);
        while (true) {
            CmdSyncRecv_t recv = CmdSyncRecv();

            if (recv.mtype != 0) {
                logcImpl(1, "Control/AppModeSdPrint.c:212", "manualTcmd ret = %s\n", recv.buf);
                if (strstr(recv.buf, "result") == NULL)
                    ret = 2;
                break;
            }
            usleep(10000);
        }
    }
    return ret;
}

double GetFlowDetectEffectiveValue(double current)
{
    double value = 0.044;
    struct json_object *root = json_object_from_file(FileManagerGetPrintParaConfigPath());

    if (root == NULL || !json_object_is_type(root, json_type_object)) {
        logcImpl(2, "Control/AppModeSdPrint.c:235", "get flow detect effective value\n");
        if (root != NULL)
            json_object_put(root);
        return value;
    }

    struct json_object *flow = json_object_object_get(root, "flow_detect");

    if (flow != NULL || json_object_is_type(flow, json_type_object)) {
        char *printMaterial = ShareStateGetPrintInfo()->printMaterial;

        logcImpl(1, "Control/AppModeSdPrint.c:246", "current pritn material = %s", printMaterial);

        struct json_object *material = json_object_object_get(flow, printMaterial);
        struct json_object *other = json_object_object_get(flow, "other");

        if (material != NULL || json_object_is_type(material, json_type_object)) {
            struct json_object *min = json_object_object_get(material, "min");
            struct json_object *max = json_object_object_get(material, "max");
            struct json_object *optimal = json_object_object_get(material, "optimal");

            if (min != NULL && json_object_is_type(min, json_type_double) && max != NULL &&
                json_object_is_type(max, json_type_double) && optimal != NULL &&
                json_object_is_type(optimal, json_type_double)) {
                double minValue = json_object_get_double(min);
                double maxValue = json_object_get_double(max);
                double optimalValue = json_object_get_double(optimal);

                logcImpl(1, "Control/AppModeSdPrint.c:264", "flow reference; min = %f, max = %f, optimal = %f",
                         minValue, maxValue, optimalValue);
                if (current >= minValue && current <= maxValue)
                    value = current;
                else
                    value = optimalValue;
            }
        } else if (other != NULL || json_object_is_type(other, json_type_object)) {
            struct json_object *min = json_object_object_get(other, "min");
            struct json_object *max = json_object_object_get(other, "max");
            struct json_object *optimal = json_object_object_get(other, "optimal");

            if (min != NULL && json_object_is_type(min, json_type_double) && max != NULL &&
                json_object_is_type(max, json_type_double) && optimal != NULL &&
                json_object_is_type(optimal, json_type_double)) {
                double minValue = json_object_get_double(min);
                double maxValue = json_object_get_double(max);
                double optimalValue = json_object_get_double(optimal);

                logcImpl(1, "Control/AppModeSdPrint.c:283", "other flow reference; min = %f, max = %f, optimal = %f",
                         minValue, maxValue, optimalValue);
                if (current >= minValue && current <= maxValue)
                    value = current;
                else
                    value = optimalValue;
            }
        } else {
            logcImpl(2, "Control/AppModeSdPrint.c:289", "get material detect obj fail\n");
        }
    } else {
        logcImpl(2, "Control/AppModeSdPrint.c:291", "get flow detect obj fail\n");
    }
    json_object_put(root);
    return value;
}

int SendSafeMoveZaxes(double dis, double speed)
{
    double eps = 1e-6;
    bool stop = fabs(dis) < eps;
    char cmd[0x80] = {0};
    int len = 0;

    if (stop)
        len = snprintf(cmd, sizeof(cmd), "SAFE_MOVE_Z STA=0");
    else
        len = snprintf(cmd, sizeof(cmd), "SAFE_MOVE_Z STA=1 DIS=%f SPD=%f RDO=2", dis, speed);
    if (len < 0 || len >= (int)sizeof(cmd)) {
        logcImpl(2, "Control/AppModeSdPrint.c:320", "SendSafeMoveZaxes snprintf fail; dis=%f speed=%f", dis, speed);
        snprintf(cmd, sizeof(cmd), "SAFE_MOVE_Z STA=0");
        SdPrintGcodeFastScript(cmd);
    } else if (stop) {
        SdPrintGcodeFastScript(cmd);
    } else {
        SdPrintGcodeScript(cmd);
    }
    while (true) {
        CmdSyncRecv_t recv = CmdSyncRecv();

        if (recv.mtype != 0)
            return 0;
        usleep(10000);
    }
}

int SdPrintSetPositionZ(double z)
{
    char cmd[0x80] = {0};

    snprintf(cmd, sizeof(cmd), "SET_POSITION Z=%f", z);
    SdPrintGcodeScript(cmd);
    while (true) {
        CmdSyncRecv_t recv = CmdSyncRecv();

        if (recv.mtype != 0)
            return 0;
        usleep(10000);
    }
}

/* Looks for something on the bed with the camera, from the Z the last job left: the bed goes up to the camera's height
 * and every picture on the way is judged. -1 an object, -2 no plate, -3 both, -4 a step failed. */
int AiDetectForeignBodyRunUsingStoredZ(int arg, double *zOut, float *sizeOut)
{
    UpdataPara para = ShareStateGetUpdataPara();
    double devMaxSizeX = para.stepperXMax / 100;
    double devMaxSizeY = para.stepperYMax / 100;
    double devMaxSizeZ = para.stepperZMax / 100;

    logcImpl(1, "Control/AppModeSdPrint.c:373",
             "AiDetectForeignBodyRun_UsingStoredZ devMaxSizeX=%f devMaxSizeY=%f devMaxSizeZ=%f", devMaxSizeX,
             devMaxSizeY, devMaxSizeZ);

    int result = 0;
    int foreignBodyKeepCount = 0;
    int plateMissingKeepCount = 0;
    int foreignBodyLimit = 1;
    int plateMissingLimit = 1;
    float size = 0;
    double moveDis = 0;
    double moveSpeed = 0;
    double moveSec = 0;
    double z = 0;
    char cmd[0x40] = {0};
    int faultCode = ShareStateGetDeviceState().fault.code;

    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0) {
        snprintf(cmd, sizeof(cmd), "G28 X Y");
        SdPrintGcodeScript(cmd);
        while (true) {
            CmdSyncRecv_t recv = CmdSyncRecv();

            if (recv.mtype != 0) {
                if (AppFuncModuleReplyHasError(recv.buf) != 0)
                    return -4;
                break;
            }
            usleep(10000);
        }
    }
    logcImpl(1, "Control/AppModeSdPrint.c:416", "AiDetectForeignBodyRun_UsingStoredZ homedAxes.z=%d",
             ShareStateGetDeviceState().homed.z);
    if (ShareStateGetDeviceState().homed.z == 0) {
        z = SaveFileGetZPos();
        SdPrintSetPositionZ(z);

        double halfZ = devMaxSizeZ / 2;

        if (z < halfZ) {
            moveDis = z - halfZ;
            moveSpeed = 10.0;
            moveSec = fabs(moveDis / moveSpeed);
            logcImpl(1, "Control/AppModeSdPrint.c:432",
                     "AiDetectForeignBodyRun_UsingStoredZ currentZaxesHight=%f halfZ=%f moveDis=%f, moveSpeed=%f, "
                     "moveSec=%f",
                     z, halfZ, moveDis, moveSpeed, moveSec);
            SendSafeMoveZaxes(-moveDis, moveSpeed);
            ShareStateGetPrintInfo()->runDis = 0;
            while (ShareStateGetPrintInfo()->runDis == 0)
                usleep(10000);
            logcImpl(1, "Control/AppModeSdPrint.c:437",
                     "AiDetectForeignBodyRun_UsingStoredZ virtual_sdcard.run_dis=%f",
                     ShareStateGetPrintInfo()->runDis);
        }
        z = z + ShareStateGetPrintInfo()->runDis;
    } else {
        z = ShareStateGetDeviceState().position.z / 1000.0;
    }
    logcImpl(1, "Control/AppModeSdPrint.c:446", "AiDetectForeignBodyRun_UsingStoredZ currentZaxesHight=%f", z);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "BOX_MOVE_TO_SAFE_POS\nM400");
    SdPrintGcodeScript(cmd);
    while (true) {
        CmdSyncRecv_t recv = CmdSyncRecv();

        if (recv.mtype != 0) {
            if (AppFuncModuleReplyHasError(recv.buf) != 0) {
                logcImpl(1, "Control/AppModeSdPrint.c:460",
                         "AiDetectForeignBodyRun_UsingStoredZ IsGcodeCmdExecuteFail buf=%s", recv.buf);
                return -4;
            }
            break;
        }
        usleep(10000);
    }

    AiControlPrefer ai = AI_CONTROL_PREFER__INIT;

    SaveFileGetAiControlPrefer(&ai);
    moveDis = z - ai.optimalheight;
    moveSpeed = 6.0;
    moveSec = fabs(moveDis / moveSpeed);
    logcImpl(1, "Control/AppModeSdPrint.c:477",
             "AiDetectForeignBodyRun_UsingStoredZ currentZaxesHight=%f pre.optimalheight=%d moveDis=%f, moveSpeed=%f, "
             "moveSec=%f",
             z, ai.optimalheight, moveDis, moveSpeed, moveSec);
    if (z > ai.optimalheight && moveDis > 1.0) {
        logcImpl(1, "Control/AppModeSdPrint.c:481", "foreign object detection, camera blind spot\n");
        result = AppPrintAiDetectForeignBody(arg, &size);
        if (ai.datacollect != 0)
            AppPrintCopyCameraImages(1);
        if (result == -1) {
            foreignBodyKeepCount++;
            plateMissingKeepCount = 0;
            logcImpl(1, "Control/AppModeSdPrint.c:491", "AiDetectForeignBodyRun_UsingStoredZ foreign body detected.");
        } else if (result == -2) {
            plateMissingKeepCount++;
            foreignBodyKeepCount = 0;
            logcImpl(1, "Control/AppModeSdPrint.c:497", "AiDetectForeignBodyRun_UsingStoredZ Plate missing detected.");
        } else if (result == -3) {
            foreignBodyKeepCount++;
            plateMissingKeepCount++;
            logcImpl(1, "Control/AppModeSdPrint.c:503",
                     "AiDetectForeignBodyRun_UsingStoredZ Both foreign body and plate missing detected.");
        } else {
            foreignBodyKeepCount = 0;
            plateMissingKeepCount = 0;
            logcImpl(1, "Control/AppModeSdPrint.c:509", "AiDetectForeignBodyRun_UsingStoredZ no object detected.");
        }
        logcImpl(1, "Control/AppModeSdPrint.c:513",
                 "SendSafeMoveZaxes before => aiDetectForeignBodyKeepCount = %d, aiDetectPlateMissingKeepCount = %d",
                 foreignBodyKeepCount, plateMissingKeepCount);
        SendSafeMoveZaxes(-moveDis, moveSpeed);
        ShareStateGetPrintInfo()->runDis = 0;

        TimeUtils *clock = TimeUtilsCreate();
        unsigned long long start = clock->nowMs(clock);
        unsigned long long end = 0;
        double costTime = 0;
        bool timeout = false;
        bool faultChanged = false;

        while (true) {
            result = AppPrintAiDetectForeignBody(arg, &size);
            if (ai.datacollect != 0)
                AppPrintCopyCameraImages(1);
            if (result == -1) {
                foreignBodyKeepCount++;
                plateMissingKeepCount = 0;
                logcImpl(1, "Control/AppModeSdPrint.c:535",
                         "AiDetectForeignBodyRun_UsingStoredZ foreign body detected.");
            } else if (result == -2) {
                plateMissingKeepCount++;
                foreignBodyKeepCount = 0;
                logcImpl(1, "Control/AppModeSdPrint.c:541",
                         "AiDetectForeignBodyRun_UsingStoredZ Plate missing detected.");
            } else if (result == -3) {
                foreignBodyKeepCount++;
                plateMissingKeepCount++;
                logcImpl(1, "Control/AppModeSdPrint.c:547",
                         "AiDetectForeignBodyRun_UsingStoredZ Both foreign body and plate missing detected.");
            } else {
                foreignBodyKeepCount = 0;
                plateMissingKeepCount = 0;
                logcImpl(1, "Control/AppModeSdPrint.c:553", "AiDetectForeignBodyRun_UsingStoredZ no object detected.");
            }
            logcImpl(1, "Control/AppModeSdPrint.c:557",
                     "SendSafeMoveZaxes running => aiDetectForeignBodyKeepCount = %d, aiDetectPlateMissingKeepCount = %d",
                     foreignBodyKeepCount, plateMissingKeepCount);
            end = clock->nowMs(clock);
            costTime = end - start;
            if (costTime > (moveSec + moveSec) * 1000.0) {
                SendSafeMoveZaxes(0, moveSpeed);
                timeout = true;
                break;
            }
            if (faultCode != ShareStateGetDeviceState().fault.code) {
                SendSafeMoveZaxes(0, moveSpeed);
                faultChanged = true;
                break;
            }
            if (foreignBodyKeepCount >= foreignBodyLimit || plateMissingKeepCount >= plateMissingLimit) {
                SendSafeMoveZaxes(0, moveSpeed);
                while (ShareStateGetPrintInfo()->runDis == 0)
                    usleep(10000);
                logcImpl(1, "Control/AppModeSdPrint.c:583", "detectResult[%d] virtual_sdcard.run_dis=%f", result,
                         ShareStateGetPrintInfo()->runDis);
                break;
            }
            logcImpl(1, "Control/AppModeSdPrint.c:586", "detectResult[%d] virtual_sdcard.run_dis=%f", result,
                     ShareStateGetPrintInfo()->runDis);
            if (ShareStateGetPrintInfo()->runDis != 0)
                break;
        }
        end = clock->nowMs(clock);
        TimeUtilsDestroy(clock);
        if (timeout) {
            logcImpl(1, "Control/AppModeSdPrint.c:594", "AiDetectForeignBody loop exceeded time limit of %fms",
                     costTime);
            return 0;
        }
        if (faultChanged) {
            logcImpl(1, "Control/AppModeSdPrint.c:601", "AiDetectForeignBody loop faultCode=%d",
                     ShareStateGetDeviceState().fault.code);
            return -4;
        }
        costTime = end - start;
        logcImpl(1, "Control/AppModeSdPrint.c:607", "AiDetectForeignBody loop cost_time: %fms", costTime);
        if (foreignBodyKeepCount >= foreignBodyLimit && plateMissingKeepCount >= plateMissingLimit)
            result = -3;
        else if (foreignBodyKeepCount >= foreignBodyLimit)
            result = -1;
        else if (plateMissingKeepCount >= plateMissingLimit)
            result = -2;
        else
            result = 0;

        double newZ = z + ShareStateGetPrintInfo()->runDis;

        SaveFileSetZPos(newZ);
        if (ShareStateGetDeviceState().homed.x != 0 && ShareStateGetDeviceState().homed.y != 0 &&
            ShareStateGetDeviceState().homed.z != 0) {
            logcImpl(1, "Control/AppModeSdPrint.c:632", "reset axis coordinates; z = %f", newZ);
            SdPrintSetPositionZ(newZ);
        }
    } else {
        result = AppPrintAiDetectForeignBody(arg, &size);
    }
    *zOut = z;
    *sizeOut = size;
    return result;
}

int AiDetectForeignBodyRun(int arg, double *zOut, float *sizeOut)
{
    UpdataPara para = ShareStateGetUpdataPara();
    double devMaxSizeX = para.stepperXMax / 100;
    double devMaxSizeY = para.stepperYMax / 100;
    double devMaxSizeZ = para.stepperZMax / 100;

    logcImpl(1, "Control/AppModeSdPrint.c:668",
             "AiDetectForeignBodyRun_UsingZDown devMaxSizeX=%f devMaxSizeY=%f devMaxSizeZ=%f",
             devMaxSizeX, devMaxSizeY, devMaxSizeZ);

    int result = 0;
    int foreignBodyKeepCount = 0;
    int plateMissingKeepCount = 0;
    int foreignBodyLimit = 2;
    int plateMissingLimit = 2;
    float size = 0;
    double z = 0;
    char cmd[0x40] = {0};
    int faultCode = ShareStateGetDeviceState().fault.code;

    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0) {
        snprintf(cmd, sizeof(cmd), "G28 X Y");
        SdPrintGcodeScript(cmd);
        while (true) {
            CmdSyncRecv_t recv = CmdSyncRecv();

            if (recv.mtype != 0) {
                if (AppFuncModuleReplyHasError(recv.buf) != 0)
                    return -4;
                break;
            }
            usleep(10000);
        }
        if (AppFuncModuleGetCancel() != 0) {
            logcImpl(2, "Control/AppModeSdPrint.c:708", "foreign body detection homing X/Y canceled by user");
            return -5;
        }
    }
    if (ShareStateGetDeviceState().homed.z == 0) {
        snprintf(cmd, sizeof(cmd), "ZDOWN");
        SdPrintGcodeScript(cmd);
        while (true) {
            CmdSyncRecv_t recv = CmdSyncRecv();

            if (recv.mtype != 0) {
                if (ShareStateGetDeviceState().fault.code == 0x92f) {
                    logcImpl(1, "Control/AppModeSdPrint.c:725", "AiDetectForeignBodyRun_UsingZDown ZDOWN error=%d",
                             ShareStateGetDeviceState().fault.code);
                    return -4;
                }
                break;
            }
            usleep(10000);
        }
        if (AppFuncModuleGetCancel() != 0) {
            logcImpl(2, "Control/AppModeSdPrint.c:734", "foreign body detection ZDOWN homing canceled by user");
            return -5;
        }
        SdPrintSetPositionZ(devMaxSizeZ);
        if (AppFuncModuleGetCancel() != 0) {
            logcImpl(2, "Control/AppModeSdPrint.c:742",
                     "foreign body detection update Z coordinate after ZDOWN canceled by user");
            return -5;
        }
        z = devMaxSizeZ;
    } else {
        z = ShareStateGetDeviceState().position.z / 1000.0;
    }
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "BOX_MOVE_TO_SAFE_POS\nM400");
    SdPrintGcodeScript(cmd);
    while (true) {
        CmdSyncRecv_t recv = CmdSyncRecv();

        if (recv.mtype != 0) {
            if (AppFuncModuleReplyHasError(recv.buf) != 0) {
                logcImpl(1, "Control/AppModeSdPrint.c:767",
                         "AiDetectForeignBodyRun_UsingZDown IsGcodeCmdExecuteFail buf=%s", recv.buf);
                return -4;
            }
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel() != 0) {
        logcImpl(2, "Control/AppModeSdPrint.c:776", "foreign body detection move to safe position canceled by user");
        return -5;
    }

    AiControlPrefer ai = AI_CONTROL_PREFER__INIT;

    SaveFileGetAiControlPrefer(&ai);

    double moveDis = z - ai.optimalheight;
    double moveSpeed = 6.0;
    double moveSec = moveDis / moveSpeed;

    logcImpl(1, "Control/AppModeSdPrint.c:789",
             "currentZaxesHight=%f pre.optimalheight=%d moveDis=%f, moveSpeed=%f, moveSec=%f", z, ai.optimalheight,
             moveDis, moveSpeed, moveSec);
    if (z > ai.optimalheight && moveDis > 1.0) {
        logcImpl(1, "Control/AppModeSdPrint.c:793", "foreign object detection, camera blind spot\n");
        result = AppPrintAiDetectForeignBody(arg, &size);
        if (ai.datacollect != 0)
            AppPrintCopyCameraImages(1);
        if (result == -1) {
            foreignBodyKeepCount++;
            plateMissingKeepCount = 0;
            logcImpl(1, "Control/AppModeSdPrint.c:803", "AiDetectForeignBodyRun_UsingZDown foreign body detected.");
        } else if (result == -2) {
            plateMissingKeepCount++;
            foreignBodyKeepCount = 0;
            logcImpl(1, "Control/AppModeSdPrint.c:809", "AiDetectForeignBodyRun_UsingZDown Plate missing detected.");
        } else if (result == -3) {
            foreignBodyKeepCount++;
            plateMissingKeepCount++;
            logcImpl(1, "Control/AppModeSdPrint.c:815",
                     "AiDetectForeignBodyRun_UsingZDown Both foreign body and plate missing detected.");
        } else {
            foreignBodyKeepCount = 0;
            plateMissingKeepCount = 0;
            logcImpl(1, "Control/AppModeSdPrint.c:821", "AiDetectForeignBodyRun_UsingZDown no object detected.");
        }
        logcImpl(1, "Control/AppModeSdPrint.c:825",
                 "SendSafeMoveZaxes before => aiDetectForeignBodyKeepCount = %d, aiDetectPlateMissingKeepCount = %d",
                 foreignBodyKeepCount, plateMissingKeepCount);
        SendSafeMoveZaxes(-moveDis, moveSpeed);
        ShareStateGetPrintInfo()->runDis = 0;

        TimeUtils *clock = TimeUtilsCreate();
        unsigned long long start = clock->nowMs(clock);
        unsigned long long end = 0;
        double costTime = 0;
        bool timeout = false;
        bool faultChanged = false;

        while (true) {
            if (AppFuncModuleGetCancel() != 0) {
                logcImpl(2, "Control/AppModeSdPrint.c:841", "foreign body detection scanning loop canceled by user");
                SendSafeMoveZaxes(0, moveSpeed);
                return -5;
            }
            result = AppPrintAiDetectForeignBody(arg, &size);
            if (ai.datacollect != 0)
                AppPrintCopyCameraImages(1);
            if (result == -1) {
                foreignBodyKeepCount++;
                plateMissingKeepCount = 0;
                logcImpl(1, "Control/AppModeSdPrint.c:854", "AiDetectForeignBodyRun_UsingZDown foreign body detected.");
            } else if (result == -2) {
                plateMissingKeepCount++;
                foreignBodyKeepCount = 0;
                logcImpl(1, "Control/AppModeSdPrint.c:860",
                         "AiDetectForeignBodyRun_UsingZDown Plate missing detected.");
            } else if (result == -3) {
                foreignBodyKeepCount++;
                plateMissingKeepCount++;
                logcImpl(1, "Control/AppModeSdPrint.c:866",
                         "AiDetectForeignBodyRun_UsingZDown Both foreign body and plate missing detected.");
            } else {
                foreignBodyKeepCount = 0;
                plateMissingKeepCount = 0;
                logcImpl(1, "Control/AppModeSdPrint.c:872", "AiDetectForeignBodyRun_UsingZDown no object detected.");
            }
            logcImpl(1, "Control/AppModeSdPrint.c:876",
                     "SendSafeMoveZaxes running => aiDetectForeignBodyKeepCount = %d, aiDetectPlateMissingKeepCount = %d",
                     foreignBodyKeepCount, plateMissingKeepCount);
            end = clock->nowMs(clock);
            costTime = end - start;
            if (costTime > (moveSec + moveSec) * 1000.0) {
                SendSafeMoveZaxes(0, moveSpeed);
                timeout = true;
                break;
            }
            if (faultCode != ShareStateGetDeviceState().fault.code) {
                SendSafeMoveZaxes(0, moveSpeed);
                faultChanged = true;
                break;
            }
            if (foreignBodyKeepCount >= foreignBodyLimit || plateMissingKeepCount >= plateMissingLimit) {
                SendSafeMoveZaxes(0, moveSpeed);
                while (ShareStateGetPrintInfo()->runDis == 0)
                    usleep(10000);
                logcImpl(1, "Control/AppModeSdPrint.c:902", "detectResult[%d] virtual_sdcard.run_dis=%f", result,
                         ShareStateGetPrintInfo()->runDis);
                break;
            }
            logcImpl(1, "Control/AppModeSdPrint.c:905", "detectResult[%d] virtual_sdcard.run_dis=%f", result,
                     ShareStateGetPrintInfo()->runDis);
            if (ShareStateGetPrintInfo()->runDis != 0)
                break;
        }
        end = clock->nowMs(clock);
        TimeUtilsDestroy(clock);
        if (timeout) {
            logcImpl(1, "Control/AppModeSdPrint.c:913",
                     "AiDetectForeignBody loop exceeded time limit of %fms", costTime);
            return 0;
        }
        if (faultChanged) {
            logcImpl(1, "Control/AppModeSdPrint.c:920", "AiDetectForeignBody loop faultCode=%d",
                     ShareStateGetDeviceState().fault.code);
            return -4;
        }
        costTime = end - start;
        logcImpl(1, "Control/AppModeSdPrint.c:926", "AiDetectForeignBody loop cost_time: %fms", costTime);
        if (foreignBodyKeepCount >= foreignBodyLimit && plateMissingKeepCount >= plateMissingLimit)
            result = -3;
        else if (foreignBodyKeepCount >= foreignBodyLimit)
            result = -1;
        else if (plateMissingKeepCount >= plateMissingLimit)
            result = -2;
        else
            result = 0;

        double newZ = z + ShareStateGetPrintInfo()->runDis;

        SaveFileSetZPos(newZ);
        if (ShareStateGetDeviceState().homed.x != 0 && ShareStateGetDeviceState().homed.y != 0 &&
            ShareStateGetDeviceState().homed.z != 0) {
            logcImpl(1, "Control/AppModeSdPrint.c:951", "reset axis coordinates; z = %f", newZ);
            SdPrintSetPositionZ(newZ);
        }
    } else {
        result = AppPrintAiDetectForeignBody(arg, &size);
    }
    *zOut = z;
    *sizeOut = size;
    return result;
}

int AiDetectPlateMissingRun(int arg, double z)
{
    UpdataPara para = ShareStateGetUpdataPara();
    double devMaxSizeX = para.stepperXMax / 100;
    double devMaxSizeY = para.stepperYMax / 100;
    double devMaxSizeZ = para.stepperZMax / 100;

    logcImpl(1, "Control/AppModeSdPrint.c:982", "AiDetectPlateMissingRun devMaxSizeX=%f devMaxSizeY=%f devMaxSizeZ=%f",
             devMaxSizeX, devMaxSizeY, devMaxSizeZ);

    int result = 0;
    char cmd[0x100] = {0};
    char out[0x200] = {0};
    AiControlPrefer ai = AI_CONTROL_PREFER__INIT;

    (void)cmd;
    (void)out;
    SaveFileGetAiControlPrefer(&ai);

    double moveDis = z - ai.platemissing_optimal_height;
    double moveSpeed = 6.0;
    double moveSec = fabs(moveDis / moveSpeed);

    logcImpl(1, "Control/AppModeSdPrint.c:995", "zAxisPosition=%f, moveDis=%f, moveSpeed=%f, moveSec=%f", z, moveDis,
             moveSpeed, moveSec);
    SendSafeMoveZaxes(-moveDis, moveSpeed);
    ShareStateGetPrintInfo()->runDis = 0;

    TimeUtils *clock = TimeUtilsCreate();
    unsigned long long start = clock->nowMs(clock);
    unsigned long long end = 0;
    double costTime = 0;
    bool timeout = false;

    while (true) {
        end = clock->nowMs(clock);
        costTime = end - start;
        if (costTime > (moveSec + moveSec) * 1000.0) {
            SendSafeMoveZaxes(0, moveSpeed);
            timeout = true;
            break;
        }
        if (AppFuncModuleGetCancel() != 0) {
            logcImpl(2, "Control/AppModeSdPrint.c:1017", "plate missing detection Z move canceled by user");
            SendSafeMoveZaxes(0, moveSpeed);
            TimeUtilsDestroy(clock);
            return -5;
        }
        usleep(10000);
        if (ShareStateGetPrintInfo()->runDis != 0) {
            logcImpl(1, "Control/AppModeSdPrint.c:1026", "AiDetectPlateMissingRun zAxis move virtual_sdcard.run_dis=%f",
                     ShareStateGetPrintInfo()->runDis);
            break;
        }
    }
    end = clock->nowMs(clock);
    TimeUtilsDestroy(clock);
    if (timeout) {
        logcImpl(1, "Control/AppModeSdPrint.c:1033",
                 "AiDetectPlateMissingRun loop exceeded time limit of %fms", costTime);
        return 0;
    }
    costTime = end - start;
    logcImpl(1, "Control/AppModeSdPrint.c:1037", "AiDetectPlateMissingRun loop cost_time: %fms", costTime);
    logcImpl(1, "Control/AppModeSdPrint.c:1040", "plate_missing detection, trigger。。。。。。\n");
    result = AppPrintAiDetectPlateMissing(arg);
    if (ai.datacollect != 0)
        AppPrintCopyCameraImages(7);
    if (result == -2)
        logcImpl(1, "Control/AppModeSdPrint.c:1048", "AiDetectPlateMissingRun Plate missing detected.");
    else
        logcImpl(1, "Control/AppModeSdPrint.c:1052", "AiDetectPlateMissingRun Plate exist.");
    return result;
}

int StrainGaugeDetectPlateMissingRun(void)
{
    CmdSyncRecv_t recv;
    long long start, now;

    logcImpl(1, "Control/AppModeSdPrint.c:1059", "StrainGaugeDetectPlateMissingRun=>start!!!");
    SdPrintMethod("platform_board_state_get");
    start = AppFuncModuleNowMs();
    while (true) {
        recv = CmdSyncRecv();
        if (recv.mtype != 0) {
            logcImpl(1, "Control/AppModeSdPrint.c:1069", "[StrainGauge]Received response: recv.buf = %s", recv.buf);
            break;
        }
        now = AppFuncModuleNowMs();
        if (AppFuncModuleGetCancel() != 0) {
            logcImpl(2, "Control/AppModeSdPrint.c:1082", "[StrainGauge]platform_board_state_get canceled by user");
            return -1;
        }
        usleep(10000);
    }
    (void)start;
    (void)now;
    if (AppFuncModuleReplyHasError(recv.buf) != 0) {
        logcImpl(3, "Control/AppModeSdPrint.c:1090", "[StrainGauge]G-code execute failed: %s", recv.buf);
        return -2;
    }

    struct json_object *root = json_tokener_parse(recv.buf);

    if (root == NULL) {
        logcImpl(3, "Control/AppModeSdPrint.c:1097", "[StrainGauge]JSON parse error: %s", recv.buf);
        return -3;
    }

    struct json_object *result = SystemCmdJsonGet(root, "result", json_type_object);

    if (result == NULL) {
        logcImpl(3, "Control/AppModeSdPrint.c:1104", "[StrainGauge]Missing or invalid 'result' field");
        json_object_put(root);
        return -4;
    }

    struct json_object *detStatus = SystemCmdJsonGet(result, "platform_det_status", json_type_boolean);
    struct json_object *boardStatus = SystemCmdJsonGet(result, "platform_board_status", json_type_boolean);

    if (detStatus == NULL || boardStatus == NULL) {
        logcImpl(3, "Control/AppModeSdPrint.c:1113",
                 "[StrainGauge]Missing 'platform_det_status' or 'platform_board_status' field");
        json_object_put(root);
        return -4;
    }

    bool platformDetStatus = json_object_get_boolean(detStatus);
    bool platformBoardStatus = json_object_get_boolean(boardStatus);

    if (!platformDetStatus) {
        logcImpl(2, "Control/AppModeSdPrint.c:1123", "StrainGauge data abnormal - plate missing detect unavailable\n");
        ControllerSetPhase(3);
        AppPrintSetDevState(2);
        AppPrintSetFault(530, "StrainGauge data abnormal - plate missing detect unavailable", NULL, 0);
        while (true) {
            if (AppFuncModuleGetCancel() != 0) {
                logcImpl(2, "Control/AppModeSdPrint.c:1131",
                         "[StrainGauge]data abnormal - plate missing detect unavailable, cancel print");
                json_object_put(root);
                return -1;
            }
            if (ControllerGetPhase() == 4) {
                logcImpl(2, "Control/AppModeSdPrint.c:1136",
                         "[StrainGauge]data abnormal - plate missing detect unavailable, resume print");
                AppPrintSetDevState(1);
                ControllerSetPhase(1);
                break;
            }
            usleep(10000);
        }
    } else if (!platformBoardStatus) {
        logcImpl(2, "Control/AppModeSdPrint.c:1145", "StrainGauge detect discover plate missing\n");
        ControllerSetPhase(3);
        AppPrintSetDevState(2);
        AppPrintSetFault(0x7b, "StrainGauge detect discover plate missing", NULL, 0);
        while (true) {
            if (AppFuncModuleGetCancel() != 0) {
                logcImpl(2, "Control/AppModeSdPrint.c:1153", "[StrainGauge]plateMissing detect abnormal, cancel print");
                json_object_put(root);
                return -1;
            }
            if (ControllerGetPhase() == 4) {
                logcImpl(2, "Control/AppModeSdPrint.c:1158", "[StrainGauge]plateMissing detect abnormal, resume print");
                AppPrintSetDevState(1);
                ControllerSetPhase(1);
                break;
            }
            usleep(10000);
        }
    }
    json_object_put(root);
    logcImpl(1, "Control/AppModeSdPrint.c:1168", "StrainGaugeDetectPlateMissingRun=>end!!!");
    return 0;
}

int AiDetectWasteChuteBlockRun(int arg)
{
    UpdataPara para = ShareStateGetUpdataPara();
    double devMaxSizeX = para.stepperXMax / 100;
    double devMaxSizeY = para.stepperYMax / 100;
    double devMaxSizeZ = para.stepperZMax / 100;

    logcImpl(1, "Control/AppModeSdPrint.c:1184",
             "AiDetectWasteChuteBlockRun devMaxSizeX=%f devMaxSizeY=%f devMaxSizeZ=%f",
             devMaxSizeX, devMaxSizeY, devMaxSizeZ);

    int ret = 0;
    char cmd[0x100] = {0};
    char out[0x200] = {0};

    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "G1 X%d Y%d F12000", (int)devMaxSizeX / 2, (int)devMaxSizeY);
    SdPrintGcodeScript(cmd);
    CmdSyncWait();
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh on");
    if (!SystemCmdGetOutput(cmd, out, sizeof(out)))
        logcImpl(2, "Control/AppModeSdPrint.c:1199", "nozzle cam power on fail !!\n");
    ret = AppPrintAiDetectChuteBlock(arg);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, out, sizeof(out)))
        logcImpl(2, "Control/AppModeSdPrint.c:1211", "nozzle cam power off fail !!\n");
    return ret;
}

double SdPrintZPositionChange(int ms)
{
    double before, after, change;

    before = ShareStateGetDeviceState().position.z / 1000.0;
    usleep(ms * 1000);
    after = ShareStateGetDeviceState().position.z / 1000.0;
    change = after - before;
    logcImpl(1, "Control/AppModeSdPrint.c:1226", "z_pos_change = %f", change);
    return fabs(change);
}

int SdPrintBeltMdlTest(char *name)
{
    struct json_object *params = json_object_new_object();

    json_object_object_add(params, "MDL_NAME", json_object_new_string(name));
    PrintControlQueueRequest("belt_mdl_test", params, SD_PRINT_SYNC_MTYPE, MASTER_CORE_ORIGIN);
    while (true) {
        CmdSyncRecv_t recv = CmdSyncRecv();

        if (recv.mtype != 0) {
            logcImpl(1, "Control/AppModeSdPrint.c:1247", "recv.buf = %s", recv.buf);
            if (AppFuncModuleReplyHasError(recv.buf) != 0)
                return -2;

            int ret = -3;
            struct json_object *root = json_tokener_parse(recv.buf);

            if (root != NULL) {
                struct json_object *result = SystemCmdJsonGet(root, "result", json_type_object);

                if (result != NULL) {
                    struct json_object *targetError = SystemCmdJsonGet(result, "target_error", json_type_int);

                    if (targetError != NULL && json_object_get_int(targetError) == 0)
                        ret = 0;
                }
                json_object_put(root);
            }
            return ret;
        }
        usleep(10000);
    }
}

int SdPrintBeltMdlCheck(void)
{
    int ret;

    ControllerSetPhase(1);
    ShareStateSetPrepareStage(7);
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0) {
        SdPrintGcodeScript("G28 X Y");
        CmdSyncWait();
    }
    SdPrintGcodeScript("BED_MESH_CLEAR");
    CmdSyncWait();
    SdPrintGcodeScript("BOX_MOVE_TO_SAFE_POS\nM400");
    CmdSyncWait();
    SdPrintGcodeScript("RESET_HOME_AXES_XY\nMOTOR_CONTROL NUM=1 DATA=1\nMOTOR_CONTROL NUM=2 DATA=1");
    CmdSyncWait();
    ret = SdPrintBeltMdlTest("mdlx");
    if (ret == 0)
        ret = SdPrintBeltMdlTest("mdly");
    SdPrintGcodeScript("MOTOR_CONTROL NUM=1 DATA=2\nMOTOR_CONTROL NUM=2 DATA=2");
    CmdSyncWait();
    SdPrintGcodeScript("BED_MESH_PROFILE LOAD=default");
    CmdSyncWait();
    return ret;
}

bool SdPrintNeedWaitBedSteady(void)
{
    bool waitFlag = false;
    PrintInfoJob job = ShareStateGetPrintInfo()->job;
    ProductParam size = ShareStateGetUpdataPara().productParam;
    PrtouchV3 prtouch = ShareStateGetUpdataPara().prtouchV3;
    double bedArea = size.bedSizeX * size.bedSizeY;
    double modelArea = job.modelSizeX * job.modelSizeY;
    double proportion = modelArea / bedArea;

    /* Stock hands the int bed sizes to "%.2f". */
    logcImpl(1, "Control/AppModeSdPrint.c:1323", "bedSize=(%.2f, %.2f) modelSize=(%.2f, %.2f) needSteadyRegional=%.3f",
             size.bedSizeX, size.bedSizeY, job.modelSizeX, job.modelSizeY, prtouch.need_steady_regional);
    if (proportion > prtouch.need_steady_regional)
        waitFlag = true;
    logcImpl(1, "Control/AppModeSdPrint.c:1327", "bedArea = %f, modelArea = %f, proportion = %f, waitFlag = %d",
             bedArea, modelArea, proportion, waitFlag);
    return waitFlag;
}

int SdPrintBedMeshMode(void)
{
    AiControlPrefer ai = AI_CONTROL_PREFER__INIT;
    bool getBedMesh, isWaitBedSteady;

    SaveFileGetAiControlPrefer(&ai);
    getBedMesh = SystemCmdFileContains(FileManagerGetPrinterCfgPath(), "[bed_mesh default]");
    isWaitBedSteady = AppPrintWaitBedSteady() > 0 && SdPrintNeedWaitBedSteady();
    logcImpl(1, "Control/AppModeSdPrint.c:1344", "getBedMesh = %d, withSelfTest = %d", getBedMesh,
             ShareStateGetPrintInfo()->withSelfTest);
    logcImpl(1, "Control/AppModeSdPrint.c:1345", "flowdetect = %d, flow_em_detect = %d", ai.flowdetect,
             ai.flow_em_detect);
    logcImpl(1, "Control/AppModeSdPrint.c:1346", "isWaitBedSteady = %d, is_wait_bed_steady = %d", isWaitBedSteady,
             ShareStateGetPrintInfo()->isWaitBedSteady);
    logcImpl(1, "Control/AppModeSdPrint.c:1347", "bed_mesh_calibate_state = %d, forced_leveling = %d",
             ShareStateGetPrintInfo()->bedMeshCalibrateState, *ConfigAnlGetForcedLeveling());
    if (!getBedMesh)
        return 1;
    if (ShareStateGetPrintInfo()->withSelfTest != 0) {
        if (ai.flowdetect != 0 || ai.flow_em_detect != 0)
            return 1;
        return 2;
    }
    if (isWaitBedSteady || ShareStateGetPrintInfo()->isWaitBedSteady)
        return 2;
    if (ShareStateGetPrintInfo()->bedMeshCalibrateState == false && *ConfigAnlGetForcedLeveling())
        return 2;
    return 0;
}

int SdPrintBuildPrepareSteps(void)
{
    AiControlPrefer ai = AI_CONTROL_PREFER__INIT;

    SaveFileGetAiControlPrefer(&ai);

    int model = SaveFileGetSystemConfig().model;
    UpdataPara para = ShareStateGetUpdataPara();

    (void)model;
    ShareStateClearPrepareSteps();
    if (ShareStateGetPrintInfo()->fluiddStart != 0)
        goto end;
    if (ShareStateGetPrintInfo()->powerLossStart != 0 &&
        SdPrintPowerLossCheck(ShareStateGetPrintInfo()->filePath) > 0)
        goto end;
    if (ShareStateGetDeviceState().cameraIsExist[0] != 0 && ai.sw != 0)
        ShareStateAddPrepareStep(1);
    if (ShareStateGetPrintInfo()->withSelfTest != 0 && ShareStateGetUpdataPara().prtouchV3.elevated_chamber_temp) {
        int bedTemp = ShareStateGetDeviceState().chamberTemp[0] / 100;
        PrintInfoPrinterParam range = ShareStateGetPrintInfo()->printerParam;

        if (bedTemp < range.bedSteadyTemp[0])
            ShareStateAddPrepareStep(9);
        else if (bedTemp < range.bedSteadyTemp[1] - 1)
            ShareStateAddPrepareStep(9);
        else if (bedTemp <= range.bedSteadyTemp[1] + 1 && bedTemp >= range.bedSteadyTemp[1] - 1)
            ShareStateAddPrepareStep(9);
    } else {
        int waitTime = AppPrintWaitBedSteady();

        if (waitTime > 0)
            ShareStateAddPrepareStep(9);
    }
    if (strcmp(para.prtouchVersion, "prtouch_v2") == 0) {
        ShareStateAddPrepareStep(2);
        ShareStateAddPrepareStep(3);
        ShareStateAddPrepareStep(4);
    }
    if (strcmp(para.prtouchVersion, "prtouch_v3") == 0) {
        ShareStateAddPrepareStep(2);
        ShareStateAddPrepareStep(3);
        ShareStateAddPrepareStep(4);
    }

    int bedMeshMode = SdPrintBedMeshMode();

    if (bedMeshMode != 0)
        ShareStateAddPrepareStep(5);
    if (ai.flowdetect != 0 && ShareStateGetPrintInfo()->withSelfTest != 0)
        ShareStateAddPrepareStep(20);
    if (ai.flow_em_detect != 0 && ShareStateGetPrintInfo()->withSelfTest != 0)
        ShareStateAddPrepareStep(30);
    if (ShareStateGetDeviceState().laserIsExist != 0 && ai.firstfloor != 0)
        ShareStateAddPrepareStep(40);
end:
    ShareStateAddPrepareStep(100);
    ShareStateSyncPrepareStepArrayToPrintState();
    ShareStateSetPrepareStepIndex(0);
    return 0;
}

/* The preparation's steps wait for klippy's answer without a limit, then look whether the user stopped the print. */
#define WAIT_REPLY()                                                                                                  \
    while (true) {                                                                                                    \
        CmdSyncRecv_t recv = CmdSyncRecv();                                                                           \
        if (recv.mtype != 0)                                                                                          \
            break;                                                                                                    \
        usleep(10000);                                                                                                \
    }

#define END_IF_CANCELLED(location, text)                                                                              \
    if (AppFuncModuleGetCancel() != 0) {                                                                              \
        logcImpl(2, location, text);                                                                                  \
        goto end;                                                                                                     \
    }

#define RUN_STEP(script, location, text)                                                                              \
    SdPrintGcodeScript(script);                                                                                       \
    CmdSyncWait();                                                                                                    \
    END_IF_CANCELLED(location, text)

/* A step failed: the print waits until the user resumes, then starts over with the temperatures. */
#define WAIT_REPLY_OR_RETRY(failLocation, failText, cancelLocation, cancelText, resumeLocation, resumeText)           \
    while (true) {                                                                                                    \
        CmdSyncRecv_t recv = CmdSyncRecv();                                                                           \
        if (recv.mtype != 0) {                                                                                        \
            if (AppFuncModuleReplyHasError(recv.buf) != 0) {                                                          \
                logcImpl(2, failLocation, failText);                                                                  \
                ControllerSetPhase(CONTROLLER_PHASE_WAITING);                                                         \
                AppPrintSetDevState(2);                                                                               \
                while (true) {                                                                                        \
                    END_IF_CANCELLED(cancelLocation, cancelText)                                                      \
                    if (ControllerGetPhase() == CONTROLLER_PHASE_GO_ON) {                                             \
                        logcImpl(2, resumeLocation, resumeText);                                                      \
                        AppPrintSetDevState(1);                                                                       \
                        ControllerSetPhase(CONTROLLER_PHASE_PREPARING);                                               \
                        goto retry;                                                                                   \
                    }                                                                                                 \
                    usleep(10000);                                                                                    \
                }                                                                                                     \
            }                                                                                                         \
            break;                                                                                                    \
        }                                                                                                             \
        usleep(10000);                                                                                                \
    }

void *PrintReadyThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "PrintReady");
    UpdataPara para = ShareStateGetUpdataPara();
    double devMaxSizeZ = para.stepperZMax / 100;
    logcImpl(1, "Control/AppModeSdPrint.c:1478", "printPara.prtouchVersion : %s\n", para.prtouchVersion);
    int stepCount = 0;
    SdPrintBuildPrepareSteps();
    if (ShareStateGetPrintInfo()->fluiddStart != 0) {
        logcImpl(1, "Control/AppModeSdPrint.c:1486", "fluidd start print file = %s",
                 ShareStateGetPrintInfo()->filePath);
        ControllerSetPhase(CONTROLLER_PHASE_PRINTING);
        goto end;
    }
    AppPrintSetDevState(1);
    {
        SdPrintGcodeScript("WAIT_TEMP_END");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:1502", "WAIT_TEMP_END canceled by user")
    }
    if (ShareStateGetPrintInfo()->powerLossStart != 0) {
        logcImpl(1, "Control/AppModeSdPrint.c:1508", "start power loss file = %s", ShareStateGetPrintInfo()->filePath);
        if (SdPrintPowerLossCheck(ShareStateGetPrintInfo()->filePath) > 0) {
            ShareStateNextPrepareStep();
            ShareStateSetPrepareStage(10);
            ControllerSetPhase(CONTROLLER_PHASE_WAITING);
            AppPrintSetDevState(2);
            while (true) {
                END_IF_CANCELLED("Control/AppModeSdPrint.c:1519", "material detect, cancel print")
                if (ControllerGetPhase() == CONTROLLER_PHASE_GO_ON) {
                    logcImpl(2, "Control/AppModeSdPrint.c:1524", "material detect, resume print");
                    ControllerSetPhase(CONTROLLER_PHASE_PREPARING);
                    AppPrintSetDevState(1);
                    break;
                }
                usleep(10000);
            }
        }
        char cmd[0x1200] = {0};
        snprintf(cmd, sizeof(cmd), "SDCARD_PRINT_FILE FILENAME=\"%s\" ISCONTINUEPRINT=True",
                 ShareStateGetPrintInfo()->fileName);
        json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(cmd));
        PrintControlQueueRequest("gcode/script", params, 1002, MASTER_CORE_ORIGIN);
        ControllerSetPhase(CONTROLLER_PHASE_PRINTING);
        goto end;
    }
    logcImpl(1, "Control/AppModeSdPrint.c:1543", "no power loss\n");
    bool firstFloorDetect = false;
    int model = SaveFileGetSystemConfig().model;
    logcImpl(1, "Control/AppModeSdPrint.c:1548", "device model id = [%d]", model);
    SdPrintResetKlipperStatus();
    SdPrintMethod("pause_resume/cancel_continue_print");
    CmdSyncWait();
    END_IF_CANCELLED("Control/AppModeSdPrint.c:1557", "cancel_continue_print canceled by user")
    AiControlPrefer ai = AI_CONTROL_PREFER__INIT;
    SaveFileGetAiControlPrefer(&ai);
    ControllerSetPhase(CONTROLLER_PHASE_PREPARING);
    int extruderTemp = ShareStateGetPrintInfo()->fileExtruderTemp;
    (void)extruderTemp;
    int bedTemp = ShareStateGetPrintInfo()->fileBedTemp;
    int chamberTemp = ShareStateGetPrintInfo()->fileChamberTemp;
    RUN_STEP("M106 S0", "Control/AppModeSdPrint.c:1596", "close model fan canceled by user")
    if (strcmp(para.prtouchVersion, "prtouch_v3") == 0) {
        if (ShareStateGetDeviceState().homed.x != 0 && ShareStateGetDeviceState().homed.y != 0 &&
            ShareStateGetDeviceState().homed.z != 0) {
            double savedZ = SaveFileGetZPos();
            if (savedZ <= 10.0) {
                RUN_STEP("G1 Z10 F300", "Control/AppModeSdPrint.c:1615",
                         "G1 Z10 before BOX_NOZZLE_CLEAN canceled by user")
            }
            logcImpl(1, "Control/AppModeSdPrint.c:1620", "BOX_NOZZLE_CLEAN");
            RUN_STEP("BOX_NOZZLE_CLEAN", "Control/AppModeSdPrint.c:1625", "BOX_NOZZLE_CLEAN canceled by user")
        }
    }
    if (ShareStateGetDeviceState().cameraIsExist[0] != 0 && ai.sw != 0) {
        ShareStateNextPrepareStep();
        ShareStateSetPrepareStage(1);
        logcImpl(1, "Control/AppModeSdPrint.c:1636", "start camera dirty detect");
        if (AppPrintAiDetectDirt(0) != 0) {
            ControllerSetPhase(CONTROLLER_PHASE_WAITING);
            AppPrintSetDevState(2);
            AppPrintSetFault(521, "ai detect camera dirty objects", NULL, 0);
            while (true) {
                END_IF_CANCELLED("Control/AppModeSdPrint.c:1647", "camera dirty detect abnormal, cancel print")
                if (ControllerGetPhase() == CONTROLLER_PHASE_GO_ON) {
                    logcImpl(2, "Control/AppModeSdPrint.c:1652", "camera dirty detect abnormal, resume print");
                    AppPrintSetDevState(1);
                    ControllerSetPhase(CONTROLLER_PHASE_PREPARING);
                    break;
                }
                usleep(10000);
            }
        }
        logcImpl(1, "Control/AppModeSdPrint.c:1660", "start foreignBody detect");
        double foreignBodyZ = 0;
        float prob = 0;
        int foreignBodyResult = 0;
        /* Stock keeps a pointer into the returned copy; nothing overwrites that copy before the last use. */
        char *stVersion = SaveFileGetSystemConfig().stVersion;
        bool isStVerNonZero = *stVersion != '\0' && strcmp(stVersion, "0") != 0;
        logcImpl(1, "Control/AppModeSdPrint.c:1668", "foreignBody detect model=%d st_version=%s isStVerNonZero=%d",
                 model, stVersion, isStVerNonZero);
        if (model == 1015 && isStVerNonZero)
            foreignBodyResult = AiDetectForeignBodyRunUsingStoredZ(0, &foreignBodyZ, &prob);
        else
            foreignBodyResult = AiDetectForeignBodyRun(0, &foreignBodyZ, &prob);
        logcImpl(1, "Control/AppModeSdPrint.c:1674", "foreignBodyResult = %d", foreignBodyResult);
        if (foreignBodyResult != 0) {
            if (foreignBodyResult != -5) {
                if (foreignBodyResult == -4) {
                    logcImpl(2, "Control/AppModeSdPrint.c:1681",
                             "AiDetectForeignBodyRun G28 X Y abnormal, cancel print\n");
                    AppPrintSetDevState(4);
                    AppPrintSetDevMode(0);
                    goto end;
                } else {
                    char value[64];
                    snprintf(value, sizeof(value), "{\"prob\": %.6f}", prob);
                    if (foreignBodyResult == -1) {
                        logcImpl(2, "Control/AppModeSdPrint.c:1694", "ai detect discover foreign objects\n");
                        ControllerSetPhase(CONTROLLER_PHASE_WAITING);
                        AppPrintSetDevState(2);
                        AppPrintSetFault(104, "ai detect discover foreign objects", value, 0);
                    } else if (foreignBodyResult == -2) {
                        logcImpl(2, "Control/AppModeSdPrint.c:1701", "ai detect discover plate missing\n");
                        ControllerSetPhase(CONTROLLER_PHASE_WAITING);
                        AppPrintSetDevState(2);
                        AppPrintSetFault(123, "ai detect discover plate missing", value, 0);
                    } else if (foreignBodyResult == -3) {
                        logcImpl(2, "Control/AppModeSdPrint.c:1708", "ai detect discover foreign objects and plate missing\n");
                        ControllerSetPhase(CONTROLLER_PHASE_WAITING);
                        AppPrintSetDevState(2);
                        AppPrintSetFault(124, "ai detect discover foreign objects and plate missing", value, 0);
                    }
                }
                while (true) {
                    END_IF_CANCELLED("Control/AppModeSdPrint.c:1720", "sundries detect abnormal, cancel print")
                    if (ControllerGetPhase() == CONTROLLER_PHASE_GO_ON) {
                        logcImpl(2, "Control/AppModeSdPrint.c:1725", "sundries detect abnormal, resume print");
                        AppPrintSetDevState(1);
                        ControllerSetPhase(CONTROLLER_PHASE_PREPARING);
                        break;
                    }
                    usleep(10000);
                }
            } else {
                logcImpl(1, "Control/AppModeSdPrint.c:1736",
                         "AiDetectForeignBodyRun canceled due to print cancelation.");
                goto end;
            }
        } else if (model != 1015 && model != 1014) {
            DataTrackingCapture(1);
        }
        double moveDis = 0;
        if (model != 1013 && model != 1015 && model != 1014 && model != 1016 && model != 1017 && model != 1018) {
            logcImpl(1, "Control/AppModeSdPrint.c:1747", "start plateMissing detect");
            double plateMissingZ = ShareStateGetPrintInfo()->runDis + foreignBodyZ;
            logcImpl(1, "Control/AppModeSdPrint.c:1753",
                     "plateMissing foreignBodyInitZHeight: %.2f, run_dis: %.2f, plateMissingInitZHeight: %.2f",
                     foreignBodyZ, ShareStateGetPrintInfo()->runDis, plateMissingZ);
            int plateMissingResult = AiDetectPlateMissingRun(0, plateMissingZ);
            logcImpl(1, "Control/AppModeSdPrint.c:1755", "plateMissingResult = %d", plateMissingResult);
            if (plateMissingResult != 0) {
                if (plateMissingResult == -5) {
                    logcImpl(2, "Control/AppModeSdPrint.c:1759", "AiDetectPlateMissingRun canceled by user");
                    goto end;
                }
                if (plateMissingResult == -2) {
                    logcImpl(2, "Control/AppModeSdPrint.c:1764", "ai detect discover plate missing\n");
                    ControllerSetPhase(CONTROLLER_PHASE_WAITING);
                    AppPrintSetDevState(2);
                    AppPrintSetFault(123, "ai detect discover plate missing", NULL, 0);
                }
                while (true) {
                    END_IF_CANCELLED("Control/AppModeSdPrint.c:1773", "plateMissing detect abnormal, cancel print")
                    if (ControllerGetPhase() == CONTROLLER_PHASE_GO_ON) {
                        logcImpl(2, "Control/AppModeSdPrint.c:1777", "plateMissing detect abnormal, resume print");
                        AppPrintSetDevState(1);
                        ControllerSetPhase(CONTROLLER_PHASE_PREPARING);
                        break;
                    }
                    usleep(10000);
                }
            }
            moveDis = ShareStateGetPrintInfo()->runDis + plateMissingZ - 20.0;
            logcImpl(1, "Control/AppModeSdPrint.c:1788", "AiDetectPlateMissingRun end => moveDis = %f", moveDis);
        } else {
            moveDis = ShareStateGetPrintInfo()->runDis + foreignBodyZ - 20.0;
            logcImpl(1, "Control/AppModeSdPrint.c:1795", "AiDetectForeignBodyRun end => moveDis = %f", moveDis);
        }
        if (moveDis > 1.0) {
            SendSafeMoveZaxes(-moveDis, 6.0);
            END_IF_CANCELLED("Control/AppModeSdPrint.c:1804", "move bed to pre-homing Z height canceled by user")
            ShareStateGetPrintInfo()->runDis = 0;
            while (true) {
                if (ShareStateGetPrintInfo()->runDis != 0)
                    break;
                END_IF_CANCELLED("Control/AppModeSdPrint.c:1816",
                                 "wait Z move distance after safe move canceled by user")
                usleep(10000);
            }
            logcImpl(1, "Control/AppModeSdPrint.c:1821", "AiDetectForeignBodyRun end => virtual_sdcard.run_dis=%f",
                     ShareStateGetPrintInfo()->runDis);
        }
    } else {
        logcImpl(2, "Control/AppModeSdPrint.c:1825", "start sundries detect fail, cameraOnline = %d",
                 ShareStateGetDeviceState().cameraIsExist[0]);
    }
    if (ai.sw != 0 && (model == 1015 || model == 1014)) {
        logcImpl(1, "Control/AppModeSdPrint.c:1833", "[StrainGauge]start plateMissing detect");
        if (StrainGaugeDetectPlateMissingRun() != 0)
            goto end;
        DataTrackingCapture(1);
    }
    RUN_STEP("SET_CHAMBER_FAN", "Control/AppModeSdPrint.c:1847", "SET_CHAMBER_FAN canceled by user")
    RUN_STEP("M104 S140", "Control/AppModeSdPrint.c:1856", "set nozzle temp canceled by user")
    char bedCmd[64] = {0};
    if (ShareStateGetPrintInfo()->fileBedTemp > 0) {
        int target = ShareStateGetPrintInfo()->fileBedTemp;
        snprintf(bedCmd, sizeof(bedCmd), "M140 S%d", target);
    }
    logcImpl(1, "Control/AppModeSdPrint.c:1867", "PrintReadyThread klipper_cmd=%s", bedCmd);
    RUN_STEP(bedCmd, "Control/AppModeSdPrint.c:1872", "set bed temp canceled by user")
    if (SdPrintNeedWaitBedSteady() == false || SaveFileGetSystemConfig().hotbedWaitSw == 0) {
        logcImpl(1, "Control/AppModeSdPrint.c:1878", "skip hotbed stabilization wait\n");
        goto retry;
    }
    PrintInfoPrinterParam param = ShareStateGetPrintInfo()->printerParam;
    if (ShareStateGetPrintInfo()->withSelfTest != 0 && ShareStateGetUpdataPara().prtouchV3.elevated_chamber_temp) {
        char lowerCmd[128] = {0};
        snprintf(lowerCmd, sizeof(lowerCmd), "G1 Z%d", (int)(devMaxSizeZ - 10.0));
        logcImpl(1, "Control/AppModeSdPrint.c:1891", "[elevatedChamberTemp] cmd=%s, devZaxisMaxHeight=%f", lowerCmd,
                 devMaxSizeZ);
        int chamberStart = ShareStateGetDeviceState().chamberTemp[0] / 100;
        RUN_STEP("SET_HEATER_TEMPERATURE HEATER=chamber_heater TARGET=35", "Control/AppModeSdPrint.c:1898",
                 "SET_HEATER_TEMPERATURE 35 canceled by user")
        RUN_STEP("G28 Z", "Control/AppModeSdPrint.c:1907", "G28 Z (elevated chamber) canceled by user")
        logcImpl(1, "Control/AppModeSdPrint.c:1912", "Wait bed target temp");
        while (true) {
            if (!(ShareStateGetDeviceState().bedTarget[0] / 100 - 1 > ShareStateGetDeviceState().bedTemp[0] / 100 ||
                  (ShareStateGetDeviceState().bedTarget[0] / 100 + 1 < ShareStateGetDeviceState().bedTemp[0] / 100 &&
                   ShareStateGetDeviceState().bedTarget[0] >= 3500)))
                break;
            END_IF_CANCELLED("Control/AppModeSdPrint.c:1921",
                             "wait bed target temperature (elevated chamber) canceled by user")
            sleep(1);
        }
        int waited = 0;
        logcImpl(1, "Control/AppModeSdPrint.c:1929",
                 "[elevatedChamberTemp] saveCavityTemp=%d, para.bed_steady_temp[1]=%d", chamberStart,
                 param.bedSteadyTemp[1]);
        if (chamberStart < param.bedSteadyTemp[0]) {
            ShareStateNextPrepareStep();
            while (true) {
                waited++;
                if (waited > param.bedSteadyTime[0])
                    break;
                ShareStateSetBedSteadyRemainTime(waited);
                ShareStateSetPrepareStage(9);
                int chamber = ShareStateGetDeviceState().chamberTemp[0] / 100;
                if (waited == param.bedSteadyTime[1] && chamber - chamberStart < param.bedSteadyTime[2]) {
                    SdPrintGcodeScript("SET_HEATER_TEMPERATURE HEATER=chamber_heater TARGET=0");
                    CmdSyncWait();
                }
                END_IF_CANCELLED("Control/AppModeSdPrint.c:1952", "wait bed steady time (branch 1) canceled by user")
                sleep(1);
            }
        } else if (chamberStart < param.bedSteadyTemp[1] - 1) {
            logcImpl(1, "Control/AppModeSdPrint.c:1960",
                     "[elevatedChamberTemp] saveCavityTemp=%d, (para.bed_steady_temp[1]-1)=%d", chamberStart,
                     param.bedSteadyTemp[1] - 1);
            RUN_STEP(lowerCmd, "Control/AppModeSdPrint.c:1965",
                     "move to elevated chamber position (branch 2) canceled by user")
            ShareStateNextPrepareStep();
            while (true) {
                waited++;
                if (waited > param.bedSteadyTime[0])
                    break;
                ShareStateSetBedSteadyRemainTime(waited);
                ShareStateSetPrepareStage(9);
                END_IF_CANCELLED("Control/AppModeSdPrint.c:1979", "wait bed steady time (branch 2) canceled by user")
                sleep(1);
            }
            RUN_STEP("SET_HEATER_TEMPERATURE HEATER=chamber_heater TARGET=0", "Control/AppModeSdPrint.c:1989",
                     "turn off chamber heater (branch 2) canceled by user")
        } else if (chamberStart <= param.bedSteadyTemp[1] + 1 && chamberStart >= param.bedSteadyTemp[1] - 1) {
            logcImpl(1, "Control/AppModeSdPrint.c:1995",
                     "[elevatedChamberTemp] saveCavityTemp=%d, (para.bed_steady_temp[1]-1)=%d", chamberStart,
                     param.bedSteadyTemp[1] - 1);
            RUN_STEP(lowerCmd, "Control/AppModeSdPrint.c:2000",
                     "move to elevated chamber position (branch 3) canceled by user")
            char cmd[128] = {0};
            snprintf(cmd, sizeof(cmd), "SET_HEATER_TEMPERATURE HEATER=chamber_heater TARGET=%d", chamberStart + 2);
            /* Stock logs an int with %f. */
            ((void (*)(int, const char *, const char *, ...))logcImpl)(
                1, "Control/AppModeSdPrint.c:2005", "[elevatedChamberTemp] buf=%s, saveCavityTemp=%f", cmd,
                chamberStart);
            RUN_STEP(cmd, "Control/AppModeSdPrint.c:2010", "SET_HEATER_TEMPERATURE saveCavityTemp+2 canceled by user")
            ShareStateNextPrepareStep();
            while (true) {
                waited++;
                if (waited > param.bedSteadyTime[0])
                    break;
                ShareStateSetBedSteadyRemainTime(waited);
                ShareStateSetPrepareStage(9);
                END_IF_CANCELLED("Control/AppModeSdPrint.c:2024", "wait bed steady time (branch 3) canceled by user")
                sleep(1);
            }
            RUN_STEP("SET_HEATER_TEMPERATURE HEATER=chamber_heater TARGET=0", "Control/AppModeSdPrint.c:2034",
                     "turn off chamber heater (branch 3) canceled by user")
        }
    } else {
        int steady = AppPrintWaitBedSteady();
        if (model == 1013 || model == 1018) {
            MultiFan fan = MULTI_FAN__INIT;
            fan.has_multi_fan_case = 1;
            fan.multi_fan_case = 0;
            if (bedTemp >= 60) {
                SdPrintGcodeScript("M141 S30");
                CmdSyncWait();
                fan.multi_fan_case = 100;
            } else {
                if (ShareStateGetDeviceState().chamberTemp[0] / 100 >= param.bedSteadyTemp[0])
                    steady = 0;
                SdPrintGcodeScript("M141 S40");
                CmdSyncWait();
                SdPrintGcodeScript("SET_HEATER_TEMPERATURE HEATER=chamber_heater TARGET=32");
                CmdSyncWait();
            }
            unsigned char packed[MSG_FRAME_DATA] = {0};
            unsigned int len = multi_fan__pack(&fan, packed);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6018, packed, len);
            size_t size = len + 0x10;
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        } else {
            char cmd[256] = {0};
            snprintf(cmd, sizeof(cmd), "%s S%d", "M141", chamberTemp);
            RUN_STEP(cmd, "Control/AppModeSdPrint.c:2084", "set cavity target temp canceled by user")
        }
        if (steady > 0) {
            ShareStateSetBedSteadyRemainTime(steady);
            ShareStateNextPrepareStep();
            ShareStateSetPrepareStage(9);
            int target = ShareStateGetPrintInfo()->fileBedTemp;
            char cmd[256] = {0};
            snprintf(cmd, sizeof(cmd), "WAIT_BED_STABLE_POS BED_TEMP=%d", target);
            logcImpl(1, "Control/AppModeSdPrint.c:2099", "PrintReadyThread waitPosCmd=%s", cmd);
            RUN_STEP(cmd, "Control/AppModeSdPrint.c:2105", "WAIT_BED_STABLE_POS canceled by user")
            logcImpl(1, "Control/AppModeSdPrint.c:2109", "Wait bed target temp");
            while (true) {
                if (!(ShareStateGetDeviceState().bedTarget[0] / 100 - 1 > ShareStateGetDeviceState().bedTemp[0] / 100 ||
                      ShareStateGetDeviceState().bedTarget[0] / 100 + 1 < ShareStateGetDeviceState().bedTemp[0] / 100))
                    break;
                END_IF_CANCELLED("Control/AppModeSdPrint.c:2117", "wait bed target temperature canceled by user")
                sleep(1);
            }
            logcImpl(1, "Control/AppModeSdPrint.c:2123", "Wait for the hot bed to stabilize");
            while (true) {
                steady--;
                if (steady <= 0)
                    break;
                ShareStateSetBedSteadyRemainTime(steady);
                END_IF_CANCELLED("Control/AppModeSdPrint.c:2131", "wait bed stabilize time canceled by user")
                sleep(1);
            }
            RUN_STEP("WAIT_BED_STABLE_END", "Control/AppModeSdPrint.c:2142", "WAIT_BED_STABLE_END canceled by user")
        }
        if (model == 1013 || model == 1018) {
            SdPrintGcodeScript("SET_HEATER_TEMPERATURE HEATER=chamber_heater TARGET=0");
            CmdSyncWait();
        }
    }
retry:
    END_IF_CANCELLED("Control/AppModeSdPrint.c:2206", "start stress calibration step canceled by user")
    if (strcmp(para.prtouchVersion, "prtouch_v2") == 0) {
        ShareStateNextPrepareStep();
        ShareStateSetPrepareStage(2);
        logcImpl(1, "Control/AppModeSdPrint.c:2215", "CX_ROUGH_G28");
        char cmd[256] = {0};
        strcat(cmd, "CX_ROUGH_G28 ");
        if (ShareStateGetPrintInfo()->fileExtruderTemp > 0)
            sprintf(cmd + strlen(cmd), "EXTRUDER_TEMP=%f ", ShareStateGetPrintInfo()->fileExtruderTemp);
        if (ShareStateGetPrintInfo()->fileBedTemp > 0)
            sprintf(cmd + strlen(cmd), "BED_TEMP=%f ", ShareStateGetPrintInfo()->fileBedTemp);
        logcImpl(1, "Control/AppModeSdPrint.c:2225", "cxRoughG28Cmd = %s", cmd);
        SdPrintGcodeScript(cmd);
        WAIT_REPLY_OR_RETRY("Control/AppModeSdPrint.c:2234", "CX_ROUGH_G28 fail\n",
                            "Control/AppModeSdPrint.c:2240", "CX_ROUGH_G28 abnormal, cancel print",
                            "Control/AppModeSdPrint.c:2244", "CX_ROUGH_G28 abnormal, resume print")
        END_IF_CANCELLED("Control/AppModeSdPrint.c:2259", "rough homing (CX_ROUGH_G28) step canceled by user")
    }
    if (strcmp(para.prtouchVersion, "prtouch_v2") == 0) {
        ShareStateNextPrepareStep();
        ShareStateSetPrepareStage(3);
        logcImpl(1, "Control/AppModeSdPrint.c:2269", "CX_NOZZLE_CLEAR");
        SdPrintGcodeScript("CX_NOZZLE_CLEAR");
        WAIT_REPLY_OR_RETRY("Control/AppModeSdPrint.c:2277", "CX_NOZZLE_CLEAR fail\n",
                            "Control/AppModeSdPrint.c:2283", "CX_NOZZLE_CLEAR abnormal, cancel print",
                            "Control/AppModeSdPrint.c:2287", "CX_NOZZLE_CLEAR abnormal, resume print")
        END_IF_CANCELLED("Control/AppModeSdPrint.c:2302", "nozzle cleaning (CX_NOZZLE_CLEAR) step canceled by user")
        logcImpl(1, "Control/AppModeSdPrint.c:2307", "ACCURATE_G28");
        ShareStateNextPrepareStep();
        ShareStateSetPrepareStage(4);
        SdPrintGcodeScript("ACCURATE_G28");
        WAIT_REPLY_OR_RETRY("Control/AppModeSdPrint.c:2317", "ACCURATE_G28 fail\n",
                            "Control/AppModeSdPrint.c:2323", "ACCURATE_G28 abnormal, cancel print",
                            "Control/AppModeSdPrint.c:2327", "ACCURATE_G28 abnormal, resume print")
        END_IF_CANCELLED("Control/AppModeSdPrint.c:2343", "after bed leveling calibration step canceled by user")
    }
    if (strcmp(para.prtouchVersion, "prtouch_v3") == 0) {
        logcImpl(1, "Control/AppModeSdPrint.c:2352", "PRINT_TEMP_SET");
        char cmd[256] = {0};
        strcat(cmd, "PRINT_TEMP_SET ");
        if (ShareStateGetPrintInfo()->fileExtruderTemp > 0)
            sprintf(cmd + strlen(cmd), "EXTRUDER_TEMP=%f ", ShareStateGetPrintInfo()->fileExtruderTemp);
        if (ShareStateGetPrintInfo()->fileBedTemp > 0)
            sprintf(cmd + strlen(cmd), "BED_TEMP=%f ", ShareStateGetPrintInfo()->fileBedTemp);
        logcImpl(1, "Control/AppModeSdPrint.c:2362", "printTempCmd = %s", cmd);
        RUN_STEP(cmd, "Control/AppModeSdPrint.c:2367", "PRINT_TEMP_SET canceled by user")
        ShareStateNextPrepareStep();
        RUN_STEP("G28 Z", "Control/AppModeSdPrint.c:2377", "G28 Z (prtouch_v3) canceled by user")
        logcImpl(1, "Control/AppModeSdPrint.c:2382", "NOZZLE_CLEAR");
        ShareStateNextPrepareStep();
        RUN_STEP("NOZZLE_CLEAR", "Control/AppModeSdPrint.c:2388", "NOZZLE_CLEAR canceled by user")
        char waitCmd[256] = {0};
        strcat(waitCmd, "PRINT_TEMP_SET ");
        if (ShareStateGetPrintInfo()->fileExtruderTemp > 0)
            sprintf(waitCmd + strlen(waitCmd), "EXTRUDER_TEMP=%f ", ShareStateGetPrintInfo()->fileExtruderTemp);
        if (ShareStateGetPrintInfo()->fileBedTemp > 0)
            sprintf(waitCmd + strlen(waitCmd), "BED_TEMP=%f ", ShareStateGetPrintInfo()->fileBedTemp);
        strcat(waitCmd, "WAIT_TEMP=1 ");
        logcImpl(1, "Control/AppModeSdPrint.c:2403", "printWaitTempCmd = %s", waitCmd);
        RUN_STEP(waitCmd, "Control/AppModeSdPrint.c:2408", "PRINT_TEMP_SET WAIT_TEMP canceled by user")
        logcImpl(1, "Control/AppModeSdPrint.c:2448", "NEXT_HOMEZ_NACCU");
        RUN_STEP("NEXT_HOMEZ_NACCU", "Control/AppModeSdPrint.c:2453", "NEXT_HOMEZ_NACCU canceled by user")
        logcImpl(1, "Control/AppModeSdPrint.c:2458", "G28 Z");
        ShareStateNextPrepareStep();
        SdPrintGcodeScript("G28 Z");
        WAIT_REPLY_OR_RETRY("Control/AppModeSdPrint.c:2467", "G28 Z fail\n",
                            "Control/AppModeSdPrint.c:2473", "G28 Z abnormal, cancel print",
                            "Control/AppModeSdPrint.c:2477", "G28 Z abnormal, resume print")
        END_IF_CANCELLED("Control/AppModeSdPrint.c:2493", "after leveling calibration step canceled by user")
    }
    int meshMode = SdPrintBedMeshMode();
    if (meshMode != 0) {
        logcImpl(1, "Control/AppModeSdPrint.c:2546", "start with self test");
        ShareStateNextPrepareStep();
        ShareStateSetPrepareStage(5);
        if (strcmp(para.prtouchVersion, "prtouch_v2") == 0) {
            SdPrintGcodeScript("CX_PRINT_LEVELING_CALIBRATION");
            WAIT_REPLY_OR_RETRY("Control/AppModeSdPrint.c:2558", "CX_PRINT_LEVELING_CALIBRATION fail\n",
                                "Control/AppModeSdPrint.c:2564",
                                "CX_PRINT_LEVELING_CALIBRATION abnormal, cancel print",
                                "Control/AppModeSdPrint.c:2568",
                                "CX_PRINT_LEVELING_CALIBRATION abnormal, resume print")
            END_IF_CANCELLED("Control/AppModeSdPrint.c:2582", "CX_PRINT_LEVELING_CALIBRATION step canceled by user")
        } else if (strcmp(para.prtouchVersion, "prtouch_v3") == 0) {
            char cmd[4096] = {0};
            strcat(cmd, "BED_MESH_CALIBRATE");
            if (meshMode == 2)
                snprintf(cmd + strlen(cmd), sizeof(cmd) - strlen(cmd), " GCODE_FILE='%s'",
                         ShareStateGetPrintInfo()->fileName);
            logcImpl(1, "Control/AppModeSdPrint.c:2596", "calibrateCmd (%s)", cmd);
            SdPrintGcodeScript(cmd);
            WAIT_REPLY_OR_RETRY("Control/AppModeSdPrint.c:2606", "BED_MESH_CALIBRATE fail\n",
                                "Control/AppModeSdPrint.c:2612", "BED_MESH_CALIBRATE abnormal, cancel print",
                                "Control/AppModeSdPrint.c:2616", "BED_MESH_CALIBRATE abnormal, resume print")
            END_IF_CANCELLED("Control/AppModeSdPrint.c:2630", "BED_MESH_CALIBRATE step canceled by user")
        }
        RUN_STEP("CXSAVE_CONFIG", "Control/AppModeSdPrint.c:2638", "CXSAVE_CONFIG canceled by user")
    } else {
        logcImpl(1, "Control/AppModeSdPrint.c:2642", "start with self test fail, switch = %d",
                 ShareStateGetPrintInfo()->withSelfTest);
    }
    int cameraExist = 0;
    if ((ai.flowdetect != 0 || ai.flow_em_detect != 0) && ShareStateGetPrintInfo()->withSelfTest != 0) {
        if (model != 1013) {
            cameraExist = AppFuncModuleIsNozzleCameraExist();
            if (cameraExist == -2) {
                logcImpl(2, "Control/AppModeSdPrint.c:2657", "IsNozzleCameraExist canceled by user");
                goto end;
            }
            if (cameraExist != 1)
                AppPrintSetFault(529, "Nozzle camera does not exist", NULL, 0);
        } else {
            cameraExist = 1;
        }
    }
    SaveFileGetAiControlPrefer(&ai);
    double pressureAdvance = 0.044;
    int flowResult = -1;
    if (cameraExist != 0 && ai.flowdetect != 0 && ShareStateGetPrintInfo()->withSelfTest != 0) {
        logcImpl(1, "Control/AppModeSdPrint.c:2674", "start flow_pa detect");
        ShareStateNextPrepareStep();
        flowResult = AppFuncModuleStartFlowDetect(&ai, 1, &pressureAdvance);
        if (flowResult == 0) {
        } else if (flowResult == -1) {
            logcImpl(2, "Control/AppModeSdPrint.c:2682", "ai flow_pa detect fail\n");
            AppPrintSetFault(504, "ai flow pressure adavance detect fail", NULL, 0);
        } else if (flowResult == -2) {
            logcImpl(1, "Control/AppModeSdPrint.c:2687", "ai flow_pa detect capture abnormal\n");
        } else if (flowResult == -3) {
            logcImpl(1, "Control/AppModeSdPrint.c:2692", "ai flow_pa detect value abnormal\n");
        } else if (flowResult == -4) {
            logcImpl(2, "Control/AppModeSdPrint.c:2697", "ai flow_pa detect canceled by user");
            goto end;
        }
    } else {
        pressureAdvance = AppFuncModuleGetFilePressureAdvance(&ai);
        logcImpl(1, "Control/AppModeSdPrint.c:2705",
                 "start flow detect fail, nozzle_camera_is_exist = %d, aiConfig.flowdetect = %d", cameraExist,
                 ai.flowdetect);
    }
    logcImpl(1, "Control/AppModeSdPrint.c:2709", "flow_pa best_flow_pressure_advance = %lf\n", pressureAdvance);
    if (pressureAdvance < 0) {
        PrinterConfigHandle *handle = PrinterConfigCreate();
        const char *path = FileManagerGetPrinterCfgPath();
        int ret = handle->load(handle, path);
        if (ret != 0) {
            logcImpl(3, "Control/AppModeSdPrint.c:2718", "flow_pa Failed to load config file: %s\n", path);
            handle->destroy(handle);
            goto end;
        }
        ExtruderConfigC *config = handle->get(handle);
        pressureAdvance = config->pressureAdvance;
        handle->destroy(handle);
        logcImpl(1, "Control/AppModeSdPrint.c:2726",
                 "AI result flow_pa is invalid (< 0), using default PA value from printer.cfg: %lf", pressureAdvance);
    }
    char advanceText[10] = {0};
    snprintf(advanceText, sizeof(advanceText), "%0.3f", pressureAdvance);
    logcImpl(1, "Control/AppModeSdPrint.c:2733", "flow_pa detect effective value = %s", advanceText);
    GcodeCmd advance = GCODE_CMD__INIT;
    advance.has_cmdstr = 1;
    advance.cmdstr.data = (uint8_t *)advanceText;
    advance.cmdstr.len = strlen(advanceText);
    unsigned char advancePacked[MSG_FRAME_DATA] = {0};
    unsigned int advanceLen = gcode_cmd__pack(&advance, advancePacked);
    MsgFrame advanceFrame;
    MSG_FRAME_FILL(advanceFrame, MSG_ORIGIN_CONTROLLER, 6066, advancePacked, advanceLen);
    size_t advanceSize = advanceLen + 0x10;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, advanceFrame, advanceSize);
    GcodeCmd smooth = GCODE_CMD__INIT;
    smooth.has_cmdstr = 1;
    smooth.cmdstr.data = (uint8_t *)"0.04";
    smooth.cmdstr.len = strlen((char *)smooth.cmdstr.data);
    unsigned char smoothPacked[MSG_FRAME_DATA] = {0};
    unsigned int smoothLen = gcode_cmd__pack(&smooth, smoothPacked);
    MsgFrame smoothFrame;
    MSG_FRAME_FILL(smoothFrame, MSG_ORIGIN_CONTROLLER, 6068, smoothPacked, smoothLen);
    size_t smoothSize = smoothLen + 0x10;
    MSG_SEND(MSG_ORIGIN_CONTROLLER, smoothFrame, smoothSize);
    if (flowResult == 0) {
        GcodeCmd done = GCODE_CMD__INIT;
        done.has_cmdstr = 1;
        done.cmdstr.data = (uint8_t *)"0";
        done.cmdstr.len = strlen((char *)done.cmdstr.data);
        unsigned char packed[MSG_FRAME_DATA] = {0};
        unsigned int len = gcode_cmd__pack(&done, packed);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 6070, packed, len);
        size_t size = len + 0x10;
        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
    }
    END_IF_CANCELLED("Control/AppModeSdPrint.c:2775", "before AI flow PA/EM detection step canceled by user")
    double flowPercent = 100.0;
    if (cameraExist != 0 && ai.flow_em_detect != 0 && ShareStateGetPrintInfo()->withSelfTest != 0) {
        logcImpl(1, "Control/AppModeSdPrint.c:2784", "start flow_em detect");
        ShareStateNextPrepareStep();
        int emResult = AppFuncModuleStartFlowEmDetect(1, &flowPercent);
        if (emResult == 0) {
        } else if (emResult == -1) {
            logcImpl(2, "Control/AppModeSdPrint.c:2792", "ai flow_em detect fail\n");
            AppPrintSetFault(511, "ai flow_em detect fail", NULL, 0);
        } else if (emResult == -2) {
            logcImpl(1, "Control/AppModeSdPrint.c:2797", "ai flow_em detect fail, current print material is not PLA");
            AppPrintSetFault(512, "ai flow_em detect fail, current print material is not PLA", NULL, 0);
        } else if (emResult == -3) {
            logcImpl(1, "Control/AppModeSdPrint.c:2802", "ai flow_em detect capture abnormal\n");
        } else if (emResult == -4) {
            logcImpl(1, "Control/AppModeSdPrint.c:2807", "ai flow_em detect value abnormal\n");
        } else if (emResult == -5) {
            logcImpl(2, "Control/AppModeSdPrint.c:2812", "ai flow_em detect canceled by user");
            goto end;
        }
    } else {
        logcImpl(1, "Control/AppModeSdPrint.c:2819",
                 "start flow_em detect fail, nozzle_camera_is_exist = %d, aiConfig.flow_em_detect = %d", cameraExist,
                 ai.flow_em_detect);
    }
    char flowCmd[64] = {0};
    logcImpl(1, "Control/AppModeSdPrint.c:2824", "flow_em best_flow_percentage = %lf\n", flowPercent);
    ShareStateSetBestFlowPercentage(flowPercent);
    snprintf(flowCmd, sizeof(flowCmd), "M221 S%0.0lf", flowPercent);
    {
        SdPrintGcodeScript(flowCmd);
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:2839", "set flow percentage (M221) step canceled by user")
    }
    char printCmd[0x112c] = {0};
    snprintf(printCmd, sizeof(printCmd), "SDCARD_PRINT_FILE FILENAME='%s'", ShareStateGetPrintInfo()->fileName);
    SaveFileGetAiControlPrefer(&ai);
    if (ShareStateGetDeviceState().laserIsExist != 0 && firstFloorDetect && ai.firstfloor != 0) {
        ShareStateNextPrepareStep();
        logcImpl(1, "Control/AppModeSdPrint.c:2857", "first floor detect, scan table");
        ShareStateSetPrepareStage(41);
        float spacing = 5.0;
        double area = ShareStateGetPrintInfo()->modelSizeX * ShareStateGetPrintInfo()->modelSizeY;
        if (area > 40000.0)
            spacing = 5.0;
        else if (area > 22500.0)
            spacing = 2.0;
        else if (area > 10000.0)
            spacing = 2.0;
        else if (area > 1.0)
            spacing = 1.0;
        GcodePointGetFirstLayer(ShareStateGetPrintInfo()->filePath, spacing);
        float laserX = 0;
        float laserY = 0;
        float laserZ = 0;
        AppFuncModuleGetLaserOffset(&laserX, &laserY, &laserZ);
        GcodePointSetMoveOffset(laserX, laserY, laserZ);
        if (GcodePointCheckMoveOffset()) {
            AppPrintSetFault(525,
                             "first floor detect fail: Model too large, laser offset causes position to exceed X or Y "
                             "range limit",
                             NULL, 0);
        } else if (GcodePointRangeValid() != 0) {
            logcImpl(1, "Control/AppModeSdPrint.c:2890", "gcode restored point cloud finish\n");
            AppFuncModuleLaserScanBed();
            strcat(printCmd, " FIRST_FLOOR_PRINT=True");
            ShareStateSetPrepareStage(42);
        } else {
            logcImpl(2, "Control/AppModeSdPrint.c:2896", "gcode restored point cloud fail\n");
        }
    }
    END_IF_CANCELLED("Control/AppModeSdPrint.c:2903", "before PRINT_PREPARED step canceled by user")
    logcImpl(1, "Control/AppModeSdPrint.c:2907", "PRINT_PREPARED");
    {
        SdPrintGcodeScript("PRINT_PREPARED");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:2916", "PRINT_PREPARED canceled by user")
    }
    if (strlen(ShareStateGetPrintInfo()->multiColorMap) == 0 && isNeedTcmd() != 0) {
        int ret = SdPrintManualTcmd();
        if (ret != 0) {
            logcImpl(2, "Control/AppModeSdPrint.c:2929", "manualTcmd fail code:%d\n", ret);
            AppPrintSetDevState(4);
            AppPrintSetDevMode(0);
            goto end;
        }
    }
    json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(printCmd));
    PrintControlQueueRequest("gcode/script", params, 1002, MASTER_CORE_ORIGIN);
    SaveFileGetAiControlPrefer(&ai);
    if (ShareStateGetDeviceState().laserIsExist != 0 && firstFloorDetect && ai.firstfloor != 0 &&
        GcodePointRangeValid() != 0 && GcodePointCheckMoveOffset() == false) {
        logcImpl(1, "Control/AppModeSdPrint.c:2951", "wait first floor print finish\n");
        while (true) {
            if (AppPrintGetDevState() == 2 && ShareStateGetPrintInfo()->firstLayerStop)
                break;
            if (AppPrintGetDevState() == 0 || AppPrintGetDevState() == 3 || AppPrintGetDevState() == 4 ||
                AppPrintGetDevState() == 5)
                goto end;
            END_IF_CANCELLED("Control/AppModeSdPrint.c:2965",
                             "wait first-layer cooldown nozzle temperature canceled by user")
            usleep(10000);
        }
        AppPrintSetDevState(30);
        int nozzleTargetTemp[3] = {0};
        int fanState[6] = {0};
        for (int i = 0; i < 3; i++) {
            nozzleTargetTemp[i] = ShareStateGetDeviceState().nozzleTarget[i];
            logcImpl(1, "Control/AppModeSdPrint.c:2978", "nozzleTargetTemp[%d] = %d", i, nozzleTargetTemp[i]);
        }
        for (int i = 0; i < 3; i++) {
            fanState[i] = ShareStateGetDeviceState().fanState[i];
            logcImpl(1, "Control/AppModeSdPrint.c:2982", "fanState[%d] = %d", i, fanState[i]);
        }
        logcImpl(1, "Control/AppModeSdPrint.c:2984", "Save parameters complete\n");
        ShareStateSetPrepareStage(43);
        SdPrintGcodeScript("M106 P0 S255");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:2996", "first floor cool down fan0 canceled by user")
        SdPrintGcodeScript("M106 P2 S255");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3008", "first floor cool down fan2 canceled by user")
        SdPrintGcodeScript("FIRST_FLOOR_PAUSE_POSITION");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3021", "FIRST_FLOOR_PAUSE_POSITION (cool down) canceled by user")
        sleep(1);
        while (true) {
            if (!(ShareStateGetDeviceState().nozzleTarget[0] / 100 - 4 >
                      ShareStateGetDeviceState().nozzleTemp[0] / 100 ||
                  ShareStateGetDeviceState().nozzleTarget[0] / 100 + 4 <
                      ShareStateGetDeviceState().nozzleTemp[0] / 100))
                break;
            END_IF_CANCELLED("Control/AppModeSdPrint.c:3034",
                             "wait nozzle temperature after first-layer resume canceled by user")
            usleep(10000);
        }
        SdPrintGcodeScript("M106 P0 S0");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3049", "close fan0 after first floor detect canceled by user")
        SdPrintGcodeScript("M106 P2 S0");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3061", "close fan2 after first floor detect canceled by user")
        logcImpl(1, "Control/AppModeSdPrint.c:3066", "first floor detect, scan first floor");
        int layerResult = AppFuncModuleFirstLayerDetect(1);
        char *layerFault = "first layer print exception";
        SdPrintGcodeScript("FIRST_FLOOR_PAUSE_POSITION");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3079", "FIRST_FLOOR_PAUSE_POSITION after detect canceled by user")
        SaveFileGetAiControlPrefer(&ai);
        if (layerResult != 0 && ai.pauseprint != 0) {
            logcImpl(1, "Control/AppModeSdPrint.c:3086", "first layer detect fail\n");
            ControllerSetPhase(CONTROLLER_PHASE_WAITING);
            AppPrintSetFault(103, layerFault, NULL, 0);
            AppPrintSetDevState(2);
            while (true) {
                END_IF_CANCELLED("Control/AppModeSdPrint.c:3094", "first layer detect abnormal, cancel print")
                if (ControllerGetPhase() == CONTROLLER_PHASE_GO_ON) {
                    logcImpl(2, "Control/AppModeSdPrint.c:3098", "first layer detect abnormal, resume print");
                    ControllerSetPhase(CONTROLLER_PHASE_PREPARING);
                    AppPrintSetDevState(30);
                    break;
                }
                usleep(10000);
            }
        } else if (layerResult != 0) {
            logcImpl(1, "Control/AppModeSdPrint.c:3108", "first layer detect fail\n");
            AppPrintSetFault(503, layerFault, NULL, 0);
        } else {
            logcImpl(1, "Control/AppModeSdPrint.c:3111", "first layer detect success\n");
        }
        ShareStateSetPrepareStage(46);
        char cmd[256] = {0};
        for (int i = 0; i < 3; i++) {
            __builtin_memset(cmd, 0, sizeof(cmd));
            snprintf(cmd, sizeof(cmd), "%s P%d S%d", "M106", i, fanState[i]);
            SdPrintGcodeScript(cmd);
            WAIT_REPLY()
            END_IF_CANCELLED("Control/AppModeSdPrint.c:3128", "restore fan speed canceled by user")
        }
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "%s S%d", "M104", (int)(nozzleTargetTemp[0] / 100.0 + 0.5));
        SdPrintGcodeScript(cmd);
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3144", "restore nozzle temperature canceled by user")
        while (true) {
            if (!(nozzleTargetTemp[0] / 100 - 4 > ShareStateGetDeviceState().nozzleTemp[0] / 100 ||
                  nozzleTargetTemp[0] / 100 + 4 < ShareStateGetDeviceState().nozzleTemp[0] / 100))
                break;
            END_IF_CANCELLED("Control/AppModeSdPrint.c:3155",
                             "wait nozzle temperature after first-layer resume canceled by user")
            usleep(10000);
        }
        SdPrintGcodeScript("G1 Z2.0 F600\nM400");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3168", "G1 Z2.0 during first floor resume canceled by user")
        SdPrintGcodeScript("G1 Z.2 F600\nM400");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3179", "G1 Z.2 during first floor resume canceled by user")
        SdPrintGcodeScript("G91");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3190", "G91 during first floor resume canceled by user")
        SdPrintGcodeScript("G1 E-.56 F2400");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3202", "G1 E-.56 during first floor resume canceled by user")
        SdPrintGcodeScript("G1 F4000");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3214", "G1 F4000 during first floor resume canceled by user")
        SdPrintGcodeScript("G1 E-.06416 \n                                 G1 E-.05233\n"
                           "                                 G1 E-.03433\n                                 G1 E-.037\n"
                           "                                 G1 E-.04019\n                                 G1 E-.012 "
                           "F2400");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3230",
                         "complex extrusion sequence during first floor resume canceled by user")
        SdPrintGcodeScript("G90");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3242", "G90 during first floor resume canceled by user")
        SdPrintGcodeScript("G1 Z2.0 F600\nM400");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3253", "final G1 Z2.0 during first floor resume canceled by user")
        if (ShareStateGetPrintInfo()->firstLayerStop) {
            json_object *resume = json_object_new_object();
            PrintControlQueueRequest("pause_resume/set_print_first_layer", resume, 1006, MASTER_CORE_ORIGIN);
        }
        SdPrintGcodeScript("FIRST_FLOOR_RESUME");
        WAIT_REPLY()
        END_IF_CANCELLED("Control/AppModeSdPrint.c:3271", "FIRST_FLOOR_RESUME canceled by user")
    }
    logcImpl(1, "Control/AppModeSdPrint.c:3275", "Prepare before finishing printing\n");
    ControllerSetPhase(CONTROLLER_PHASE_PRINTING);
end:
    if (AppFuncModuleGetCancel() != 0) {
        DataTrackingSelfTestEnd(2);
        DataTrackingPrintLifecyclePreparationCompleted(2, NULL);
    } else if (ControllerGetPhase() == CONTROLLER_PHASE_WAITING) {
        DataTrackingSelfTestEnd(1);
        DataTrackingPrintLifecyclePreparationCompleted(1, NULL);
    }
    stepCount = ShareStateGetPrepareStepCount();
    if (stepCount > 0)
        ShareStateSetPrepareStepIndex(stepCount - 1);
    else
        ShareStateSetPrepareStepIndex(stepCount);
    ShareStateSetPrepareStage(PREPARE_STAGE_DONE);
    logcImpl(1, "Control/AppModeSdPrint.c:3297", "print ready end\n");
    return NULL;
}

void AppModeSdPrintEnter(void)
{
    logcImpl(1, "Control/AppModeSdPrint.c:3308", "enter app mode sd print");
    logcImpl(1, "Control/AppModeSdPrint.c:3309", "prin file name = %s", ShareStateGetPrintInfo()->filePath);
    logcImpl(1, "Control/AppModeSdPrint.c:3310", "with self test = %d\n", ShareStateGetPrintInfo()->withSelfTest);
    logcImpl(1, "Control/AppModeSdPrint.c:3311", "power loss start = %d\n", ShareStateGetPrintInfo()->powerLossStart);
    logcImpl(1, "Control/AppModeSdPrint.c:3312", "fluidd start = %d\n", ShareStateGetPrintInfo()->fluiddStart);
    AppPrintRequestMorphRefresh();
    CmdSyncFlush();
    ControllerSetPhase(0);
    ShareStateAddPrepareStep(0);
    ShareStateSetPrepareStage(0);
    MaterialDetectPrintStart();
    AppPrintClearFaultCodes();
    AppFuncModuleSetCancel(0);
    if (pthread_create(&printReadyThread, NULL, PrintReadyThread, NULL) != 0)
        logcImpl(3, "Control/AppModeSdPrint.c:3326", "create pthread error!\n");
}

void AppModeSdPrintRun(void)
{
    AppPrintUpdateFaultCodes();
    AppPrintModeTick();
    if (AppPrintGetDevState() == 1) {
        DataTrackingEnvSnapshot(600);
        if (ShareStateGetDeviceState().currentLayer > 1)
            DataTrackingCapture(2);
    }
}

void *StopReadyThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "StopReady");
    logcImpl(1, "Control/AppModeSdPrint.c:3356", "stop ready start");
    stopReadyBusy = 1;
    AppFuncModuleSetCancel(1);
    SdPrintMethod("fast/response");
    CmdSyncWait();
    while (true) {
        if (ShareStateGetDeviceState().prepareStage == 100)
            break;
        usleep(10000);
    }
    logcImpl(1, "Control/AppModeSdPrint.c:3369", "stop ready end");
    ShareStateClearPrepareSteps();
    logcImpl(1, "Control/AppModeSdPrint.c:3379", "Checking if the device is loading or unloading materials...");
    do {
        usleep(10000);
    } while (ControllerLoadingInProgress() != 0);
    logcImpl(1, "Control/AppModeSdPrint.c:3383", "loading or unloading materials end");
    PrintControlClearSerialPending();
    PrintControlFlushRequests();
    logcImpl(1, "Control/AppModeSdPrint.c:3391", "klipper print = %d", ShareStateGetDeviceState().klipperPrint);
    if (ShareStateGetDeviceState().klipperPrint == 2 || ShareStateGetDeviceState().klipperPrint == 1) {
        SdPrintMethod("pause_resume/cancel");
        DelaySelfCalibrationGenericReplyTimeout(180);
        SdPrintMethod("breakheater");
        CmdSyncWait();
    } else {
        SdPrintMethod("fast/stop");
        CmdSyncWait();
        if (AppPrintGetDevMode() != 0) {
            AppPrintSetDevState(5);
            AppPrintSetDevMode(0);
        }
    }
    logcImpl(1, "Control/AppModeSdPrint.c:3420", "user stop print finish\n");
    stopReadyBusy = 0;
    stopReadyThread = 0;
    return NULL;
}

void AppModeSdPrintStop(void)
{
    if (stopReadyBusy != 0) {
        logcImpl(2, "Control/AppModeSdPrint.c:3434", "StopReadyThread is already running, skip create\n");
        return;
    }
    if (pthread_create(&stopReadyThread, NULL, StopReadyThread, NULL) != 0) {
        logcImpl(3, "Control/AppModeSdPrint.c:3439", "create pthread error!\n");
        stopReadyThread = 0;
        stopReadyBusy = 0;
        return;
    }
    pthread_detach(stopReadyThread);
}

void AppModeSdPrintExit(void)
{
    logcImpl(1, "Control/AppModeSdPrint.c:3454", "exit app mode sd print\n");
    AppPrintRequestMorphRefresh();
    EmptyPrintDetectStop();
    MaterialDetectPrintEnd();
    usleep(10000);
    pthread_cancel(printReadyThread);
    pthread_join(printReadyThread, NULL);
    logcImpl(1, "Control/AppModeSdPrint.c:3464", "print ready thread joined\n");
    while (stopReadyBusy != 0)
        usleep(10000);
    logcImpl(1, "Control/AppModeSdPrint.c:3470", "stop ready thread joined\n");
    SdPrintResetKlipperStatus();

    UpdataPara para = ShareStateGetUpdataPara();

    memset(para.colorToMaterial, 0, sizeof(para.colorToMaterial));
    ShareStateSetUpdataPara(para);
    if (ControllerGetPhase() != 2 && ShareStateGetDeviceState().klipperStatus == 3 && SocketKlipperIsConnected()) {
        SdPrintGcodeScript("TURN_OFF_HEATERS");
        CmdSyncWait();
        SdPrintGcodeScript("END_PRINT\nM400");
        CmdSyncWait();
        if (AppPrintHasMotorError() != 0) {
            SdPrintGcodeScript("M84");
            CmdSyncWait();
        }
        ControllerSetPhase(0);
        return;
    }
    if (AppPrintHasMotorError() != 0) {
        SdPrintGcodeScript("M84");
        CmdSyncWait();
    }
    DataTrackingPrintEnd();
    DataTrackingSendKey714(2, 4, 1);
    AppPrintRemoveWorkInfo();
    AppPrintUpdateTotalTime();
    AppPrintUpdateTotalMaterial();
    AppPrintCreateDelayImage();
    if (ShareStateGetDeviceState().printProgress == 10000) {
        DataTrackingCapture(6);
        DataTrackingPrintFinish();
        DataTrackingCfsPrintEnd();
    }
    AppPrintUploadHistory(1);
}
