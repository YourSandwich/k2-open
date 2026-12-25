/* Usage records of a print's steps: key512 the job, key513 and key514 the preparation, key515 and key516 the first
 * layer, key518 a change to another filament channel, key520 the end. One print's state lies in one block. Names are
 * ours where no log text gives them. GPLv3. */
#include "DataTrackingPrintLifecycle.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AiMode.h"
#include "AppPrint.h"
#include "DataTracking.h"
#include "DataTrackingCfs.h"
#include "DataTrackingKeys.h"
#include "DataTrackingPrintControl.h"
#include "DataTrackingUtils.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "logc.h"

static struct {
    bool taskStarted;        /* key512 */
    bool preparationStarted; /* key513 */
    bool preparationDone;    /* key514 */
    bool printStarted;       /* key515 */
    bool firstLayerDone;     /* key516 */
    bool completed;          /* key520 */
    unsigned int printId;
    long long preparationStart;
    long long stageStart;
    int stage;
    long long preheatMs;
    long long levelingMs;
    long long cleaningMs;
    bool armed; /* key515 waits for the first layer */
    long long firstLayerStart;
    int layer;
    bool switching; /* a channel was unloaded, the next one is awaited */
    int oldChannel;
    char oldBoxSn[64];
    long long switchStart;
    int targetChannel;
    int channel;
} session;

static void ResetSession(void)
{
    memset(&session, 0, sizeof(session));
    session.stage = -1;
    session.oldChannel = -1;
    session.targetChannel = -1;
    session.channel = -1;
}

/* A channel counts the slots of all boxes: 0 is A of the first box, 4 is A of the second. */
static int SlotOf(int channel)
{
    if (channel < 0)
        return -1;
    return channel % 4;
}

static int BoxOf(int channel)
{
    if (channel < 0)
        return -1;
    return channel / 4 + 1;
}

static void CopyBoxSn(char *out, size_t size, unsigned char box)
{
    if (out == NULL || size == 0)
        return;
    *out = '\0';
    const char *sn = DataTrackingCfsBoxSn(box);
    if (sn != NULL && *sn != '\0')
        snprintf(out, size, "%s", sn);
}

/* Stock reads nothing here: the callers always go on to their next source. */
static bool ReadNozzleTemps(int *current, int *target)
{
    if (current != NULL)
        *current = 0;
    if (target != NULL)
        *target = 0;
    return false;
}

static int NozzleTemp(void)
{
    int current = 0;
    int target = 0;
    if (ReadNozzleTemps(&current, &target)) {
        if (current > 0)
            return current;
        if (target > 0)
            return target;
    }
    DeviceState state = ShareStateGetDeviceState();
    int temp = state.nozzleTemp[0] / 100;
    if (temp > 0)
        return temp;
    PrintInfoJob *job = &ShareStateGetPrintInfo()->job;
    if (job->wholeNozzleTemp > 0)
        return job->wholeNozzleTemp;
    if (job->extruderTemp > 0.0)
        return (int)(job->extruderTemp + 0.5);
    return 0;
}

static int BedTemp(void)
{
    DeviceState state = ShareStateGetDeviceState();
    int temp = state.bedTemp[0] / 100;
    if (temp > 0)
        return temp;
    PrintInfoJob *job = &ShareStateGetPrintInfo()->job;
    if (job->wholeBedTemp > 0)
        return job->wholeBedTemp;
    if (job->bedTemp > 0.0)
        return (int)(job->bedTemp + 0.5);
    return 0;
}

static int NozzleTarget(void)
{
    PrintInfoJob *job = &ShareStateGetPrintInfo()->job;
    if (job->extruderTemp > 0.0)
        return (int)(job->extruderTemp + 0.5);
    if (job->wholeNozzleTemp > 0)
        return job->wholeNozzleTemp;
    int current = 0;
    int target = 0;
    if (ReadNozzleTemps(&current, &target) && target > 0)
        return target;
    return NozzleTemp();
}

static int BedTarget(void)
{
    PrintInfoJob *job = &ShareStateGetPrintInfo()->job;
    if (job->bedTemp > 0.0)
        return (int)(job->bedTemp + 0.5);
    if (job->wholeBedTemp > 0)
        return job->wholeBedTemp;
    return BedTemp();
}

static bool NeedsBedTemp(void)
{
    return SaveFileGetSystemConfig().model != 0x3fe;
}

static void AddStageTime(int stage, long long now)
{
    if (session.stageStart <= 0 || stage < 0)
        return;
    long long duration = now - session.stageStart;
    if (duration < 0)
        duration = 0;
    switch (stage) {
    case 9:
    case 23:
    case 43:
    case 46:
        session.preheatMs += duration;
        break;
    case 5:
        session.levelingMs += duration;
        break;
    case 3:
        session.cleaningMs += duration;
        break;
    default:
        break;
    }
}

static const char *StageName(int stage)
{
    switch (stage) {
    case 1:
        return "foreign_body";
    case 2:
        return "rough_g28";
    case 3:
        return "nozzle_clear";
    case 4:
        return "accurate_g28";
    case 5:
        return "leveling";
    case 6:
        return "laser_calibration";
    case 7:
        return "check_belt";
    case 8:
        return "resonance_test";
    case 9:
        return "wait_bed_steady";
    case 10:
        return "check_material";
    case 20:
        return "flow_pa_detect";
    case 21:
        return "flow_scan_table";
    case 22:
        return "flow_print_line";
    case 23:
        return "flow_cool_down";
    case 24:
        return "flow_scan_model";
    case 25:
        return "flow_ai_calculate";
    case 30:
        return "flow_em_detect";
    case 40:
        return "first_floor_detect";
    case 41:
        return "floor_scan_table";
    case 42:
        return "floor_print_line";
    case 43:
        return "floor_cool_down";
    case 44:
        return "floor_scan_model";
    case 45:
        return "floor_ai_calculate";
    case 46:
        return "floor_heat_up";
    case 100:
        return "finish_printing";
    default:
        return "other";
    }
}

static int ChannelOf(int box, char slot)
{
    if (box <= 0 || box > 4)
        return -1;
    slot = toupper(slot);
    if (slot < 'A' || slot > 'D')
        return -1;
    return (box - 1) * 4 + (slot - 'A');
}

static bool IsSlot(const char *text)
{
    return text != NULL && text[0] != '\0' && text[1] == '\0' && toupper(text[0]) >= 'A' && toupper(text[0]) <= 'D';
}

static bool IsNone(const char *text)
{
    return text == NULL || *text == '\0' || strcmp(text, "None") == 0 || strcmp(text, "none") == 0;
}

static bool IsPrinting(void)
{
    int state = AppPrintGetDevState();
    return state == 1 || state == 2 || state == 12;
}

static const char *SwitchReason(void)
{
    if (ShareStateGetPrintInfo()->multiColorMap[0] != '\0')
        return "color_change";
    return "other";
}

static void EndSwitch(int channel)
{
    session.switching = false;
    session.oldChannel = -1;
    session.oldBoxSn[0] = '\0';
    session.switchStart = 0;
    session.targetChannel = -1;
    if (channel >= 0)
        session.channel = channel;
}

/* "T1A", "1A" or a bare channel number */
static bool ReadChannel(const char *text, int *channel)
{
    if (text == NULL || *text == '\0' || channel == NULL)
        return false;
    const char *at = text;
    if (*at == 'T' || *at == 't')
        at++;
    if (at[0] >= '1' && at[0] <= '4' && at[1] >= 'A' && at[1] <= 'D' &&
        (at[2] == '\0' || at[2] == '"' || at[2] == '\'' || at[2] == ' ')) {
        *channel = ChannelOf(at[0] - '0', at[1]);
        return *channel >= 0;
    }
    if (at[0] >= '0' && at[0] <= '9' && at[1] == '\0') {
        *channel = at[0] - '0';
        return true;
    }
    return false;
}

static bool ReadBoxAndSlot(const char *values, int *channel)
{
    if (values == NULL || *values == '\0' || channel == NULL)
        return false;
    int box = 0;
    char slot = 0;
    if ((sscanf(values, "[ %d , \"%c\"", &box, &slot) >= 2 || sscanf(values, "[%d,\"%c\"", &box, &slot) >= 2 ||
         sscanf(values, "[ %d , '%c'", &box, &slot) >= 2) &&
        box > 0 && box <= 4 && slot != 0) {
        *channel = ChannelOf(box, slot);
        return *channel >= 0;
    }
    return false;
}

static bool FindChannel(const char *text, int *channel)
{
    if (text == NULL || *text == '\0' || channel == NULL)
        return false;
    for (const char *at = text; *at != '\0'; at++) {
        if ((*at == 'T' || *at == 't') && ReadChannel(at, channel))
            return true;
    }
    return false;
}

static void SetTarget(int channel)
{
    if (channel >= 0)
        session.targetChannel = channel;
}

static bool ReportSwitch(TrackingResult result, int oldChannel, int newChannel, int newBox, long long now)
{
    if (!session.printStarted || oldChannel < 0 || newChannel < 0)
        return false;
    long long start = session.switchStart > 0 ? session.switchStart : now;
    long long duration = now - start;
    if (duration < 0)
        duration = 0;
    const char *oldSn = session.oldBoxSn[0] != '\0' ? session.oldBoxSn : NULL;
    if (oldSn == NULL) {
        int oldBox = BoxOf(oldChannel);
        if (oldBox > 0)
            oldSn = DataTrackingCfsBoxSn(oldBox);
    }
    if (newBox <= 0)
        newBox = BoxOf(newChannel);
    const char *newSn = newBox > 0 ? DataTrackingCfsBoxSn(newBox) : NULL;
    if (newSn == NULL || *newSn == '\0') {
        logcImpl(2, "Control/DataTrackingPrintLifecycle.c:364",
                 "DataTrackingPrintLifecycle key518 skip: missing new_cfs_box_sn box=%d result=%d", newBox, result);
        EndSwitch(result == TRACKING_RESULT_SUCCESS ? newChannel : oldChannel);
        return false;
    }
    DataTrackingKey518(SlotOf(oldChannel), SlotOf(newChannel), duration, result, SwitchReason(), oldSn, oldChannel,
                       newSn, newChannel, start, now);
    logcImpl(1, "Control/DataTrackingPrintLifecycle.c:376",
             "DataTrackingPrintLifecycle key518 auto_toolhead_switched result=%s oldT=%d newT=%d oldCh=%d newCh=%d "
             "duration=%lld reason=%s newSn=%s",
             result == TRACKING_RESULT_SUCCESS ? "success" : "failed", SlotOf(oldChannel), SlotOf(newChannel),
             oldChannel, newChannel, duration, SwitchReason(), newSn);
    EndSwitch(result == TRACKING_RESULT_SUCCESS ? newChannel : oldChannel);
    return true;
}

static int BoxFaultTarget(const char *values, const char *msg)
{
    if (session.targetChannel >= 0)
        return session.targetChannel;
    int channel = -1;
    if (ReadBoxAndSlot(values, &channel))
        return channel;
    if (FindChannel(msg, &channel))
        return channel;
    return -1;
}

static bool ReadSlotNumber(const char *values, int box, int *channel)
{
    if (values == NULL || *values == '\0' || channel == NULL || box <= 0 || box > 4)
        return false;
    int slot = 0;
    if (sscanf(values, "[ %d ]", &slot) < 1 && sscanf(values, "[%d]", &slot) < 1)
        return false;
    if (slot <= 0 || slot > 4)
        return false;
    *channel = ChannelOf(box, slot + '@');
    return *channel >= 0;
}

static int ToolheadFaultTarget(const char *values, const char *msg)
{
    int channel = BoxFaultTarget(values, msg);
    if (channel >= 0)
        return channel;
    if (session.oldChannel >= 0) {
        int box = BoxOf(session.oldChannel);
        if (ReadSlotNumber(values, box, &channel))
            return channel;
    }
    return -1;
}

static bool IsSwitching(void)
{
    if (!IsPrinting())
        return false;
    if (!session.taskStarted && !session.printStarted)
        return false;
    if (!session.switching || session.oldChannel < 0)
        return false;
    return true;
}

static void FailSwitch(int target)
{
    SetTarget(target);
    ReportSwitch(TRACKING_RESULT_FAILED, session.oldChannel, target, BoxOf(target), DataTrackingNowMs());
}

/* The sum of the weights in "1.2, 3.4;5/6". */
static float SumWeights(const char *text)
{
    if (text == NULL || *text == '\0')
        return 0.0f;
    float sum = 0.0f;
    const char *at = text;
    while (*at != '\0') {
        while (*at == ' ' || *at == ',' || *at == ';' || *at == '/')
            at++;
        if (*at == '\0')
            break;
        char *end = NULL;
        float weight = strtof(at, &end);
        if (at == end)
            break;
        if (weight > 0.0f)
            sum += weight;
        at = end;
    }
    return sum;
}

static void CollectEnd(bool *multiColor, long long *start, long long *end, long long *duration, int *progress,
                       int *layer, float *used, float *total)
{
    PrintInfo *info = ShareStateGetPrintInfo();
    PrintInfoJob *job = &info->job;
    DeviceState state = ShareStateGetDeviceState();
    *multiColor = DataTrackingIsMultiColor(job->multiColorMap);
    long long now = DataTrackingNowMs();
    *end = now;
    if (job->startTime != 0)
        *start = (long long)job->startTime * 1000;
    else if (job->printId != 0)
        *start = (long long)job->printId * 1000;
    else
        *start = now;
    double seconds = info->printDuration;
    if (seconds > 0.0)
        *duration = (long long)(seconds * 1000.0);
    else if (*end > *start)
        *duration = *end - *start;
    else
        *duration = 0;
    int percent = state.printProgress / 100;
    if (percent < 100)
        percent = 100;
    *progress = percent;
    int layers = session.layer;
    if (layers <= 0 && state.currentLayer != 0)
        layers = state.currentLayer;
    if (layers <= 0 && state.layerCount != 0)
        layers = state.layerCount;
    *layer = layers;
    float weight = 0.0f;
    if (job->filamentWeight > 0.0)
        weight = (float)job->filamentWeight;
    else
        weight = SumWeights(job->filamentWeights);
    *total = weight;
    if (weight > 0.0f) {
        float share = (float)percent;
        if (share < 0.0f)
            share = 0.0f;
        if (share > 100.0f)
            share = 100.0f;
        *used = share / 100.0f * weight;
    } else {
        *used = 0.0f;
    }
}

static void ReportPrintStarted(void);

void DataTrackingPrintLifecycleTaskStarted(void)
{
    unsigned int printId = ShareStateGetPrintInfo()->startTime;
    if (session.taskStarted && printId == session.printId && printId != 0) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:539",
                 "DataTrackingPrintLifecycle key512 skip: already reported print_id=%s", DataTrackingPrintId());
        return;
    }
    bool restore = session.armed && !session.printStarted &&
                   (printId == 0 || printId != session.printId || !session.taskStarted);
    bool armed = session.armed;
    bool printStarted = session.printStarted;
    bool firstLayerDone = session.firstLayerDone;
    long long firstLayerStart = session.firstLayerStart;
    int layer = session.layer;
    ResetSession();
    session.printId = printId;
    DataTrackingPrintControlStart();
    DataTrackingKey512OfJob();
    session.taskStarted = true;
    logcImpl(1, "Control/DataTrackingPrintLifecycle.c:564",
             "DataTrackingPrintLifecycle key512 print_task_started print_id=%s", DataTrackingPrintId());
    if (restore) {
        session.armed = armed && !printStarted;
        session.printStarted = printStarted;
        session.firstLayerDone = firstLayerDone;
        session.firstLayerStart = firstLayerStart;
        session.layer = layer;
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:573",
                 "DataTrackingPrintLifecycle key512 restore print phase armed=%d key515=%d key516=%d", session.armed,
                 printStarted, firstLayerDone);
        if (session.armed && (ShareStateGetDeviceState().currentLayer != 0 || ShareStateGetPrintInfo()->layer > 0))
            ReportPrintStarted();
    }
}

void DataTrackingPrintLifecyclePreparationStarted(void)
{
    if (session.preparationStarted) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:583",
                 "DataTrackingPrintLifecycle key513 skip: already reported");
        return;
    }
    int steps = ShareStateGetPrepareStepCount();
    if (steps <= 0)
        steps = 1;
    if (steps > 1)
        steps--;
    int nozzle = NozzleTarget();
    int bed = BedTarget();
    long long now = DataTrackingNowMs();
    DataTrackingKey513(steps, nozzle, bed);
    session.preparationStarted = true;
    session.preparationStart = now;
    session.stageStart = now;
    session.stage = ShareStateGetDeviceState().prepareStage;
    session.preheatMs = 0;
    session.levelingMs = 0;
    session.cleaningMs = 0;
    logcImpl(1, "Control/DataTrackingPrintLifecycle.c:607",
             "DataTrackingPrintLifecycle key513 preparation_started steps=%d nozzle=%d bed=%d", steps, nozzle, bed);
}

void DataTrackingPrintLifecycleStage(int stage)
{
    if (!session.preparationStarted || session.preparationDone)
        return;
    if (stage == session.stage)
        return;
    long long now = DataTrackingNowMs();
    AddStageTime(session.stage, now);
    session.stage = stage;
    session.stageStart = now;
}

void DataTrackingPrintLifecyclePreparationCompleted(TrackingResult result, char *cause)
{
    if (!session.preparationStarted) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:627",
                 "DataTrackingPrintLifecycle key514 skip: preparation not started");
        return;
    }
    if (session.preparationDone) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:631",
                 "DataTrackingPrintLifecycle key514 skip: already reported");
        return;
    }
    long long now = DataTrackingNowMs();
    AddStageTime(session.stage, now);
    long long total = 0;
    if (session.preparationStart > 0 && now >= session.preparationStart)
        total = now - session.preparationStart;
    if (total <= 0)
        total = 1;
    const char *failedStep = NULL;
    if (result != TRACKING_RESULT_SUCCESS) {
        if (cause != NULL && *cause != '\0')
            failedStep = cause;
        else
            failedStep = StageName(ShareStateGetDeviceState().prepareStage);
    }
    DataTrackingKey514(result, session.preheatMs, session.levelingMs, session.cleaningMs, total, now, failedStep);
    session.preparationDone = true;
    logcImpl(1, "Control/DataTrackingPrintLifecycle.c:659",
             "DataTrackingPrintLifecycle key514 preparation_completed result=%d total=%lld preheat=%lld level=%lld "
             "clean=%lld",
             (int)result, total, session.preheatMs, session.levelingMs, session.cleaningMs);
    if (result == TRACKING_RESULT_CANCELED && session.taskStarted && !session.printStarted &&
        DataTrackingPrintControlGetUserStop())
        DataTrackingPrintControlCancel();
}

static void ReportPrintStarted(void)
{
    if (session.printStarted)
        return;
    if (!session.armed) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:676", "DataTrackingPrintLifecycle key515 skip: not armed");
        return;
    }
    PrintInfoJob *job = &ShareStateGetPrintInfo()->job;
    int nozzle = NozzleTemp();
    int bed = NeedsBedTemp() ? BedTemp() : 0;
    if (nozzle <= 0 || (NeedsBedTemp() && bed <= 0)) {
        logcImpl(2, "Control/DataTrackingPrintLifecycle.c:685",
                 "DataTrackingPrintLifecycle key515 skip: invalid temps nozzle=%d bed=%d", nozzle, bed);
        return;
    }
    float height = (float)job->firstLayerHeightMm;
    if (height <= 0.0f)
        height = (float)job->layerHeightMm;
    if (height <= 0.0f)
        height = -1.0f;
    DataTrackingKey515(nozzle, bed, height, -1);
    session.printStarted = true;
    if (session.firstLayerStart == 0)
        session.firstLayerStart = DataTrackingNowMs();
    logcImpl(1, "Control/DataTrackingPrintLifecycle.c:700",
             "DataTrackingPrintLifecycle key515 print_started nozzle=%d bed=%d height=%.3f", nozzle, bed, height);
}

void DataTrackingPrintLifecyclePrintStarted(void)
{
    if (session.printStarted) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:706",
                 "DataTrackingPrintLifecycle key515 skip: already reported");
        return;
    }
    session.armed = true;
    if (session.firstLayerStart == 0)
        session.firstLayerStart = DataTrackingNowMs();
    logcImpl(1, "Control/DataTrackingPrintLifecycle.c:714", "DataTrackingPrintLifecycle key515 armed, wait layer>=1");
    if (ShareStateGetDeviceState().currentLayer != 0 || ShareStateGetPrintInfo()->layer > 0)
        ReportPrintStarted();
}

static void ReportFirstLayer(void)
{
    ReportPrintStarted();
    if (session.firstLayerDone) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:726",
                 "DataTrackingPrintLifecycle key516 skip: already reported");
        return;
    }
    long long now = DataTrackingNowMs();
    long long duration = 0;
    if (session.firstLayerStart > 0 && now >= session.firstLayerStart)
        duration = now - session.firstLayerStart;
    if (duration <= 0)
        duration = 1;
    int nozzle = NozzleTemp();
    int bed = NeedsBedTemp() ? BedTemp() : 0;
    if (nozzle <= 0)
        nozzle = NozzleTarget();
    if (NeedsBedTemp() && bed <= 0)
        bed = BedTarget();
    DataTrackingKey516(duration, nozzle, bed, TRACKING_RESULT_SUCCESS, now);
    session.firstLayerDone = true;
    if (session.layer <= 0)
        session.layer = 1;
    logcImpl(1, "Control/DataTrackingPrintLifecycle.c:749",
             "DataTrackingPrintLifecycle key516 first_layer_completed duration=%lld nozzle=%d bed=%d", duration, nozzle,
             bed);
}

static void ReachLayer(int layer)
{
    if (layer > session.layer)
        session.layer = layer;
    if (layer > 0)
        ReportPrintStarted();
}

static void LeaveFirstLayer(int lastLayer, int layer)
{
    if (lastLayer > 1 || layer <= 1 || session.firstLayerDone)
        return;
    DataTrackingCapture(0);
    ReportFirstLayer();
}

void DataTrackingPrintLifecycleLayer(int lastLayer, int layer)
{
    if (layer <= lastLayer) {
        if (layer > 0)
            ReachLayer(layer);
        return;
    }
    if (ShareStateGetPrintInfo()->powerLossStart == 1 && lastLayer == 0 && layer > 1 && !session.firstLayerDone) {
        session.firstLayerDone = true;
        if (!session.printStarted) {
            session.printStarted = true;
            session.armed = true;
        }
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:789",
                 "DataTrackingPrintLifecycle key516 skip: power loss resume past first layer (layer=%d)", layer);
    }
    if (layer > lastLayer + 1)
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:794",
                 "DataTrackingPrintLifecycle layer jump %d→%d, fill gaps", lastLayer, layer);
    int last = lastLayer;
    for (int i = lastLayer + 1; i <= layer; i++) {
        ReachLayer(i);
        LeaveFirstLayer(last, i);
        last = i;
    }
}

void DataTrackingPrintLifecycleSlot(int box, const char *before, const char *after)
{
    if (!IsPrinting())
        return;
    if (!session.taskStarted && !session.printStarted)
        return;
    long long now = DataTrackingNowMs();
    bool wasSlot = IsSlot(before);
    bool isSlot = IsSlot(after);
    bool isNone = IsNone(after);
    if (wasSlot && isNone) {
        int channel = ChannelOf(box, *before);
        if (channel >= 0) {
            session.switching = true;
            session.oldChannel = channel;
            CopyBoxSn(session.oldBoxSn, sizeof(session.oldBoxSn), box);
            session.switchStart = now;
            session.targetChannel = -1;
            session.channel = channel;
        }
        return;
    }
    if (!isSlot)
        return;
    int channel = ChannelOf(box, *after);
    if (channel < 0)
        return;
    int oldChannel = -1;
    if (session.switching && session.oldChannel >= 0) {
        oldChannel = session.oldChannel;
    } else if (wasSlot) {
        oldChannel = ChannelOf(box, *before);
    } else if (session.channel >= 0 && channel != session.channel) {
        oldChannel = session.channel;
    } else {
        session.channel = channel;
        return;
    }
    if (oldChannel < 0) {
        session.channel = channel;
        return;
    }
    if (oldChannel == channel) {
        if (session.switching && session.printStarted) {
            int target = session.targetChannel;
            if (target < 0 || target == oldChannel) {
                logcImpl(2, "Control/DataTrackingPrintLifecycle.c:865",
                         "DataTrackingPrintLifecycle key518 failed skip: revert to oldCh=%d without target",
                         oldChannel);
                EndSwitch(channel);
            } else {
                ReportSwitch(TRACKING_RESULT_FAILED, oldChannel, target, box, now);
            }
        } else {
            session.channel = channel;
            return;
        }
        return;
    }
    if (!session.printStarted) {
        EndSwitch(channel);
        return;
    }
    SetTarget(channel);
    ReportSwitch(TRACKING_RESULT_SUCCESS, oldChannel, channel, box, now);
}

void DataTrackingPrintLifecycleBoxFault(int key, char *values, char *msg)
{
    if (!IsSwitching())
        return;
    if (key < 834 || key > 865)
        return;
    int target = BoxFaultTarget(values, msg);
    if (target < 0) {
        logcImpl(2, "Control/DataTrackingPrintLifecycle.c:897",
                 "DataTrackingPrintLifecycle key518 failed skip: klipper key=%d no target", key);
        return;
    }
    FailSwitch(target);
}

void DataTrackingPrintLifecycleToolheadFault(int key, char *values, char *msg)
{
    if (key < 3202 || key > 3209)
        return;
    if (!IsSwitching())
        return;
    int target = ToolheadFaultTarget(values, msg);
    if (target < 0) {
        logcImpl(2, "Control/DataTrackingPrintLifecycle.c:915",
                 "DataTrackingPrintLifecycle key518 failed skip: toolhead fault=%d no target", key);
        return;
    }
    FailSwitch(target);
}

int64_t DataTrackingPrintLifecycleStartMs(void)
{
    return session.firstLayerStart;
}

bool DataTrackingPrintLifecycleActive(void)
{
    return session.taskStarted || session.printStarted;
}

void DataTrackingPrintLifecycleCompleted(void)
{
    if (session.completed) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:935",
                 "DataTrackingPrintLifecycle key520 skip: already reported");
        return;
    }
    if (DataTrackingPrintControlEndReported()) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:939",
                 "DataTrackingPrintLifecycle key520 skip: end already reported by control");
        return;
    }
    if (!session.taskStarted && !session.printStarted) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:948",
                 "DataTrackingPrintLifecycle key520 skip: no active print session");
        return;
    }
    if (ShareStateGetPrintInfo()->startTime == 0) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:952",
                 "DataTrackingPrintLifecycle key520 skip: invalid startTime=0");
        return;
    }
    if (session.taskStarted && !session.firstLayerDone) {
        logcImpl(1, "Control/DataTrackingPrintLifecycle.c:958",
                 "DataTrackingPrintLifecycle key516 backfill before key520");
        ReportFirstLayer();
    }
    bool multiColor = false;
    long long start = 0;
    long long end = 0;
    long long duration = 0;
    int progress = 100;
    int layer = 0;
    float used = 0.0f;
    float total = 0.0f;
    CollectEnd(&multiColor, &start, &end, &duration, &progress, &layer, &used, &total);
    float estimated = total > 0.0f ? total : -1.0f;
    DataTrackingKey520(duration, end, TRACKING_RESULT_SUCCESS, progress, layer, used, multiColor, start, estimated);
    session.completed = true;
    DataTrackingPrintControlMarkEnd();
    logcImpl(1, "Control/DataTrackingPrintLifecycle.c:977",
             "DataTrackingPrintLifecycle key520 print_completed duration=%lld layer=%d filament=%.2f", duration, layer,
             used);
}
