/* master-server 1.1.8.0's Base/ShareState/ShareState.c, the 1:1 C reference: the display parameters, the device state,
 * the print's own record and its list of preparation steps, with their accessors, and the picture of the first two that
 * goes to the /device_state_shm shared memory. In stock's order; names are ours: stock is stripped. GPLv3. */
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "FaultCodeFilterManager.h"
#include "DataTrackingPrintLifecycle.h"
#include "Main.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "ShareStatePicture.h"
#include "SystemCmd.h"
#include "ring.h"
#include "logc.h"
#include "smartLed.h"

static SystemCmdShm shareStateShm;
static UpdataPara updataPara;
static pthread_rwlock_t updataParaLock;
static DeviceState deviceState;
static pthread_rwlock_t deviceStateLock;
static volatile unsigned char nozzleDiameterReady;
static struct ring_link prepareStepList;
static pthread_rwlock_t prepareStepListLock;
static PrintInfo printInfo;
static bool refreshColorMatch;

/* A step of the print's preparation, as the list keeps it. */
typedef struct PrepareStep {
    unsigned int step;
    struct ring_link link;
} PrepareStep;

static int ShareStateShmCreate(void)
{
    shareStateShm = SystemCmdShmOpen("/device_state_sem", "/device_state_shm", 0x100000, 1);
    if (shareStateShm.status != 1) {
        logcImpl(3, "Base/ShareState/ShareState.c:39", "create device state shm fail\n");
        return -1;
    }
    return 0;
}

int ShareStateShmRelease(void)
{
    SystemCmdShmRelease(&shareStateShm);
    return 0;
}

int ShareStateShmWrite(void)
{
    ShareStatePicture picture = {
        .systemConfig = SaveFileGetSystemConfig(),
        .updataPara = ShareStateGetUpdataPara(),
        .deviceState = ShareStateGetDeviceState(),
    };

    FaultCodeFilterManagerUpdateStatus(&picture);
    return SystemCmdShmWrite(&shareStateShm, &picture, sizeof(picture));
}

ShareStatePicture ShareStateGetPicture(void)
{
    ShareStatePicture picture = {
        .systemConfig = SaveFileGetSystemConfig(),
        .updataPara = ShareStateGetUpdataPara(),
        .deviceState = ShareStateGetDeviceState(),
    };

    return picture;
}

void ShareStateInit(void)
{
    ShareStateShmCreate();
    memset(&updataPara, 0, sizeof(updataPara));
    pthread_rwlock_init(&updataParaLock, NULL);
    memset(&deviceState, 0, sizeof(deviceState));
    pthread_rwlock_init(&deviceStateLock, NULL);
    nozzleDiameterReady = 0;
    ring_clear(&prepareStepList);
    pthread_rwlock_init(&prepareStepListLock, NULL);
}

static void ShareStatePublish(void)
{
    MsgFrame frame;
    size_t size;

    ShareStateShmWrite();
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_STATE;
    frame.cmd = 5002;
    frame.len = 0;
    size = offsetof(MsgFrame, data);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
}

void ShareStateSetUpdataPara(UpdataPara para)
{
    pthread_rwlock_wrlock(&updataParaLock);
    updataPara = para;
    pthread_rwlock_unlock(&updataParaLock);
    ShareStatePublish();
}

UpdataPara ShareStateGetUpdataPara(void)
{
    UpdataPara para;

    pthread_rwlock_rdlock(&updataParaLock);
    para = updataPara;
    pthread_rwlock_unlock(&updataParaLock);
    return para;
}

unsigned char ShareStateGetNozzleDiameterReady(void)
{
    return nozzleDiameterReady;
}

void ShareStateSetNozzleDiameterReady(unsigned char value)
{
    nozzleDiameterReady = value;
}

DeviceState ShareStateGetDeviceState(void)
{
    DeviceState state;

    pthread_rwlock_rdlock(&deviceStateLock);
    state = deviceState;
    pthread_rwlock_unlock(&deviceStateLock);
    return state;
}

void ShareStateSetKlipperReady(int ready)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.klipperReady = ready;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetConfigReady(int ready)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.configReady = ready;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetUdiskMounted(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.udiskMounted[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetEthernetPlugged(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.ethernetPlugged = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetCameraIsExist(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.cameraIsExist[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetLaserIsExist(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.laserIsExist = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetScannerPlugged(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.scannerPlugged = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetDeviceStatus(int status)
{
    if (deviceState.deviceStatus == 2) {
        logcImpl(2, "Base/ShareState/ShareState.c:270", "Self-testing cannot modify the device status");
        return;
    }
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.deviceStatus = status;
    pthread_rwlock_unlock(&deviceStateLock);
    SmartLedSetDeviceState(status);
}

void ShareStateForceDeviceStatus(int status)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.deviceStatus = status;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetDevMode(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.devMode = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPrintState(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.printState = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetNozzleTemp(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.nozzleTemp[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetNozzleTarget(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.nozzleTarget[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetNozzlePower(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.nozzlePower[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetExtruderTemperatureWait(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.extruderTemperatureWait = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetBedTemp(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.bedTemp[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetBedTarget(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.bedTarget[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetBedPower(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.bedPower[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetBedTemperatureWait(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.bedTemperatureWait = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetChamberHeaterTemp(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.chamberHeaterTemp[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetChamberTarget(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.chamberTarget[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetChamberPower(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.bedPower[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetChamberTemp(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.chamberTemp[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetFanState(int state, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.fanState[index] = state;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetFanSpeed(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.fanSpeed[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetFanPercentage(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.fanPercentage[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetMotorReady(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.motorReady = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetUnused07c(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.unused07c = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetWifiState(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.wifiState = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPauseStatus(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.pauseStatus = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetMaterialDetector(int value, unsigned int detector)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.materialDetector[detector] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetMaterialDetect(int detect)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.materialDetect = detect;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetBestFlowPercentage(double percent)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.bestFlowPercentage = percent;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPrintSpeed(int speed)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.printSpeed = speed;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPrintFlow(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.printFlow = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetRealTimeSpeed(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.realTimeSpeed = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetRealTimeFlow(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.realTimeFlow = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPrintTime(unsigned int seconds)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.printTime = seconds;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetRemainTime(unsigned int seconds)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.remainTime = seconds;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetFilamentUsed(unsigned int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.filamentUsed = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPrintProgress(int progress)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.printProgress = progress;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetCurrentLayer(unsigned int layer)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.currentLayer = layer;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetLayerCount(unsigned int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.layerCount = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetUnused144(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.unused144 = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetFault(DeviceStateFault fault)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.fault = fault;
    pthread_rwlock_unlock(&deviceStateLock);
    SmartLedSetErrorState(fault.code != 0);
}

void ShareStateSetFaultPopup(DeviceStateFault popup)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.faultPopup = popup;
    pthread_rwlock_unlock(&deviceStateLock);
}

DeviceStateFault ShareStateGetFault(void)
{
    DeviceStateFault fault;

    pthread_rwlock_rdlock(&deviceStateLock);
    fault = deviceState.fault;
    pthread_rwlock_unlock(&deviceStateLock);
    return fault;
}

DeviceStateFault ShareStateGetFaultPopup(void)
{
    DeviceStateFault popup;

    pthread_rwlock_rdlock(&deviceStateLock);
    popup = deviceState.faultPopup;
    pthread_rwlock_unlock(&deviceStateLock);
    return popup;
}

void ShareStateSetRepoPlrStatus(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.repoPlrStatus = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetLivePosition(ShareStateAxes axes)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.livePosition = axes;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPosition(ShareStateAxes axes)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.position = axes;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetHomed(ShareStateAxes axes)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.homed = axes;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetAutoLevelProgress(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.autoLevelProgress = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetAutoPidProgress(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.autoPidProgress = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetKlipperStatus(int status)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.klipperStatus = status;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetKlipperPrint(int print)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.klipperPrint = print;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetGcodePath(char *path)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    bzero(deviceState.gcodePath, sizeof(deviceState.gcodePath));
    strcat(deviceState.gcodePath, path);
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetUdiskPath(char *text)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    bzero(deviceState.udiskPath, sizeof(deviceState.udiskPath));
    strcat(deviceState.udiskPath, text);
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetQmodeFlag(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.qmodeFlag = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPrepareStage(unsigned int stage)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.prepareStage = stage;
    pthread_rwlock_unlock(&deviceStateLock);
    DataTrackingPrintLifecycleStage(stage);
}

void ShareStateSetLoadMaterial(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.loadMaterial = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetQuitMaterial(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.quitMaterial = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetMqttState(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.mqttState = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetExportLogProgress(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.exportLogProgress = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetScanFileProgress(int value, unsigned int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.scanFileProgress[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetExportLogState(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.exportLogState = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetBeltCurTension(int value, int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.beltCurTension[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetCutState(unsigned char value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.cutState = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetCutPosX(double value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.cutPosX = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPresState(unsigned char value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.presState = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPresData(char *text)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    bzero(deviceState.presData, sizeof(deviceState.presData));
    strcat(deviceState.presData, text);
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetZEndstopPin(int value, unsigned int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.zEndstopPin[index] = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetBedSteadyRemainTime(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.bedSteadyRemainTime = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

void ShareStateSetPeripheralReady(int value)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    deviceState.peripheralReady = value;
    pthread_rwlock_unlock(&deviceStateLock);
}

PrintInfo *ShareStateGetPrintInfo(void)
{
    return &printInfo;
}

void ShareStateClearPrintJob(void)
{
    bzero(&printInfo.job, sizeof(printInfo.job));
}

void ShareStateClearPowerLossFile(void)
{
    bzero((char *)&printInfo + offsetof(PrintInfo, powerLossFile),
          offsetof(PrintInfo, withSelfTest) - offsetof(PrintInfo, powerLossFile));
}

void ShareStateClearStartFlags(void)
{
    bzero(&printInfo.withSelfTest, offsetof(PrintInfo, boxObject) - offsetof(PrintInfo, withSelfTest));
}

int ShareStateFreePrintInfo(void)
{
    if (printInfo.printState.text != NULL)
        free(printInfo.printState.text);
    if (printInfo.printStateMessage.text != NULL)
        free(printInfo.printStateMessage.text);
    if (printInfo.printFileName.text != NULL)
        free(printInfo.printFileName.text);
    if (printInfo.sdcardFilePath.text != NULL)
        free(printInfo.sdcardFilePath.text);
    if (printInfo.homedAxes.text != NULL)
        free(printInfo.homedAxes.text);
    if (printInfo.state.text != NULL)
        free(printInfo.state.text);
    if (printInfo.stateMessage.text != NULL)
        free(printInfo.stateMessage.text);
    return 0;
}

int ShareStateNotifyPrintJob(void)
{
    MsgFrame frame;

    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_STATE, 5011);
    size_t size = offsetof(MsgFrame, data);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    return 0;
}

bool ShareStateGetColorMatchRefresh(void)
{
    return refreshColorMatch;
}

void ShareStateSetColorMatchRefresh(bool refresh)
{
    refreshColorMatch = refresh;
}

void ShareStateAddPrepareStep(unsigned int step)
{
    pthread_rwlock_wrlock(&prepareStepListLock);
    PrepareStep *record = malloc(sizeof(PrepareStep));
    if (record != NULL) {
        record->step = step;
        ring_clear(&record->link);
        ring_put_last(&record->link, &prepareStepList);
    }
    pthread_rwlock_unlock(&prepareStepListLock);
}

void ShareStateClearPrepareSteps(void)
{
    struct ring_link *link;
    struct ring_link *following;

    pthread_rwlock_wrlock(&prepareStepListLock);
    RING_EACH_LINK_TAKING(link, following, &prepareStepList) {
        PrepareStep *record = RING_RECORD(link, PrepareStep, link);
        ring_take(link);
        free(record);
    }
    ring_clear(&prepareStepList);
    memset(deviceState.prepareStep, 0, sizeof(deviceState.prepareStep));
    deviceState.prepareStepCount = 0;
    deviceState.prepareStepIndex = 0;
    pthread_rwlock_unlock(&prepareStepListLock);
}

int ShareStateGetPrepareStepCount(void)
{
    pthread_rwlock_rdlock(&prepareStepListLock);
    int count = 0;
    struct ring_link *link;
    RING_EACH_LINK(link, &prepareStepList) {
        count++;
    }
    pthread_rwlock_unlock(&prepareStepListLock);
    return count;
}

unsigned int ShareStateGetPrepareStep(int index)
{
    pthread_rwlock_rdlock(&prepareStepListLock);
    unsigned int step = 0;
    int i = 0;
    struct ring_link *link;
    RING_EACH_LINK(link, &prepareStepList) {
        if (i == index) {
            PrepareStep *record = RING_RECORD(link, PrepareStep, link);
            step = record->step;
            break;
        }
        i++;
    }
    pthread_rwlock_unlock(&prepareStepListLock);
    return step;
}

int ShareStateCopyPrepareSteps(unsigned int *steps, int max)
{
    pthread_rwlock_rdlock(&prepareStepListLock);
    int count = 0;
    struct ring_link *link;
    RING_EACH_LINK(link, &prepareStepList) {
        if (count >= max)
            break;
        PrepareStep *record = RING_RECORD(link, PrepareStep, link);
        steps[count] = record->step;
        count++;
    }
    pthread_rwlock_unlock(&prepareStepListLock);
    return count;
}

int ShareStateGetPrepareStepTotal(void)
{
    return ShareStateGetPrepareStepCount();
}

void ShareStateSyncPrepareStepArrayToPrintState(void)
{
    pthread_rwlock_rdlock(&prepareStepListLock);
    memset(deviceState.prepareStep, 0, sizeof(deviceState.prepareStep));
    int count = 0;
    struct ring_link *link;
    RING_EACH_LINK(link, &prepareStepList) {
        if (count >= 30)
            break;
        PrepareStep *record = RING_RECORD(link, PrepareStep, link);
        deviceState.prepareStep[count] = record->step;
        count++;
    }
    deviceState.prepareStepCount = count;
    if (deviceState.prepareStepCount > 0) {
        char text[256] = {0};
        int length = 0;
        for (int i = 0; i < deviceState.prepareStepCount && i < 30; i++) {
            length += snprintf(text + length, sizeof(text) - length, "%s%d", i > 0 ? "," : "", deviceState.prepareStep[i]);
            if ((size_t)length >= sizeof(text) - 10)
                break;
        }
        logcImpl(1, "Base/ShareState/ShareState.c:1329", "[SyncPrepareStepArrayToPrintState] count=%d, array=[%s]",
                 deviceState.prepareStepCount, text);
    } else {
        logcImpl(1, "Base/ShareState/ShareState.c:1331", "[SyncPrepareStepArrayToPrintState] count=0, array=[]");
    }
    pthread_rwlock_unlock(&prepareStepListLock);
}

void ShareStateInsertPrepareStep(int index, unsigned int step)
{
    pthread_rwlock_wrlock(&prepareStepListLock);
    PrepareStep *record = malloc(sizeof(PrepareStep));
    if (record != NULL) {
        record->step = step;
        ring_clear(&record->link);
        int i = 0;
        struct ring_link *link;
        RING_EACH_LINK(link, &prepareStepList) {
            if (i == index) {
                ring_put_first(&record->link, link->prev);
                break;
            }
            i++;
        }
        if (i < index)
            ring_put_last(&record->link, &prepareStepList);
    }
    pthread_rwlock_unlock(&prepareStepListLock);
}

void ShareStateRemovePrepareStepAt(int index)
{
    pthread_rwlock_wrlock(&prepareStepListLock);
    int i = 0;
    struct ring_link *link;
    struct ring_link *following;
    RING_EACH_LINK_TAKING(link, following, &prepareStepList) {
        if (i == index) {
            PrepareStep *record = RING_RECORD(link, PrepareStep, link);
            ring_take(link);
            free(record);
            break;
        }
        i++;
    }
    pthread_rwlock_unlock(&prepareStepListLock);
}

void ShareStateRemovePrepareStep(unsigned int step)
{
    struct ring_link *link;
    struct ring_link *following;

    pthread_rwlock_wrlock(&prepareStepListLock);
    RING_EACH_LINK_TAKING(link, following, &prepareStepList) {
        PrepareStep *record = RING_RECORD(link, PrepareStep, link);
        if (record->step == step) {
            ring_take(link);
            free(record);
            break;
        }
    }
    pthread_rwlock_unlock(&prepareStepListLock);
}

void ShareStateSetPrepareStepIndex(int index)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    if (index < -1)
        deviceState.prepareStepIndex = -1;
    else if (index > deviceState.prepareStepCount)
        deviceState.prepareStepIndex = deviceState.prepareStepCount;
    else
        deviceState.prepareStepIndex = index;
    int now = deviceState.prepareStepIndex;
    logcImpl(1, "Base/ShareState/ShareState.c:1424", "PrepareStep index=%d, arrayValue=%d completed", now,
             deviceState.prepareStep[now]);
    pthread_rwlock_unlock(&deviceStateLock);
}

int ShareStateNextPrepareStep(void)
{
    pthread_rwlock_wrlock(&deviceStateLock);
    int next = deviceState.prepareStepIndex + 1;
    if (next > deviceState.prepareStepCount)
        deviceState.prepareStepIndex = deviceState.prepareStepCount;
    else
        deviceState.prepareStepIndex = next;
    int now = deviceState.prepareStepIndex;
    logcImpl(1, "Base/ShareState/ShareState.c:1448", "PrepareStep index=%d, arrayValue=%d completed", now,
             deviceState.prepareStep[now]);
    pthread_rwlock_unlock(&deviceStateLock);
    return now;
}

int ShareStateGetPrepareStepIndex(void)
{
    pthread_rwlock_rdlock(&deviceStateLock);
    int index = deviceState.prepareStepIndex;
    pthread_rwlock_unlock(&deviceStateLock);
    return index;
}

void ShareStatePlayAudio(int number)
{
    AudioNum audioNum = AUDIO_NUM__INIT;
    audioNum.data = number;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = audio_num__pack(&audioNum, packed);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, 5007, packed, len);
    size_t size = len + offsetof(MsgFrame, data);
    MSG_SEND(MSG_ORIGIN_AUDIO, frame, size);
}
