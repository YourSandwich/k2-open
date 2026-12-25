/* Print pause, end and error reports to the data tracker (key523, key527, key528): master-server 1.1.8.0's
 * Control/DataTrackingPrintControl.c (0x4ee00-0x4fff4), 1:1 reference in stock's function order. GPLv3. */
#include "DataTrackingPrintControl.h"

#include <stdint.h>
#include <stdlib.h>

#include "DataTrackingKeys.h"
#include "DataTrackingPrintLifecycle.h"
#include "DataTrackingUtils.h"
#include "ShareState.h"
#include "logc.h"

static bool pauseReported;
static bool endReported;
static bool userStop;

void DataTrackingPrintControlStart(void)
{
    pauseReported = false;
    endReported = false;
    userStop = false;
}

void DataTrackingPrintControlSetUserStop(void)
{
    userStop = true;
}

bool DataTrackingPrintControlGetUserStop(void)
{
    return userStop;
}

bool DataTrackingPrintControlEndReported(void)
{
    return endReported;
}

void DataTrackingPrintControlMarkEnd(void)
{
    endReported = true;
    pauseReported = false;
}

void DataTrackingPrintControlResumed(void)
{
    pauseReported = false;
}

/* Stock carries it with no caller. */
static __attribute__((unused)) bool DataTrackingPrintControlPrinting(void)
{
    DeviceState state;

    if (endReported)
        return false;
    state = ShareStateGetDeviceState();
    if (state.deviceStatus == 1)
        return true;
    if (state.klipperPrint == 1 || state.klipperPrint == 2)
        return true;
    switch (state.printState) {
    case 1:
    case 2:
    case 10:
    case 11:
    case 12:
    case 13:
    case 30:
        return true;
    default:
        break;
    }
    return false;
}

static bool DataTrackingHasLoneE(const char *text)
{
    const char *p;
    char prev;
    char next;
    bool before;
    bool after;

    if (text == NULL || *text == '\0')
        return false;
    for (p = text; *p != '\0'; p++) {
        if (*p != 'e' && *p != 'E')
            continue;
        prev = p > text ? p[-1] : '\0';
        next = p[1];
        before = prev == '\0' || prev == '"' || prev == '\'' || prev == '[' || prev == ' ' || prev == ',';
        after = next == '\0' || next == '"' || next == '\'' || next == ']' || next == ' ' || next == ',';
        if (before && after)
            return true;
    }
    return false;
}

static bool DataTrackingRunoutDetected(DeviceState state)
{
    if (state.materialDetect == 1)
        return true;
    if (state.materialDetector[0] == 1 || state.materialDetector[1] == 1)
        return true;
    return false;
}

static const char *DataTrackingPauseReason(const char *reason)
{
    int code;
    DeviceState state;
    DeviceStateFault fault;

    if (reason != NULL && *reason != '\0')
        return reason;
    state = ShareStateGetDeviceState();
    fault = state.fault;
    code = fault.code;
    switch (code) {
    case 116:
    case 126:
    case 127:
        return "filament_runout";
    case 528:
    case 2845:
    case 2945:
    case 3245:
        return "nozzle_clog";
    case 2783:
    case 2784:
    case 2785:
    case 2789:
        if (DataTrackingHasLoneE(fault.value))
            return "nozzle_clog";
        break;
    }
    if (DataTrackingRunoutDetected(state))
        return "filament_runout";
    return "manual";
}

static const char *DataTrackingErrorReason(const char *reason)
{
    DeviceState state;
    int code;

    if (reason != NULL && *reason != '\0')
        return reason;
    state = ShareStateGetDeviceState();
    code = state.fault.code;
    if (code == 0)
        return "other";
    if (code > 2780 && code <= 2797)
        return "hardware_fault";
    return "fatal_error";
}

static float DataTrackingSumNumbers(const char *text)
{
    float sum;
    const char *p;
    float value;
    char *end;

    if (text == NULL || *text == '\0')
        return 0.0f;
    sum = 0.0f;
    p = text;
    while (*p != '\0') {
        while (*p == ' ' || *p == ',' || *p == ';' || *p == '/')
            p++;
        if (*p == '\0')
            break;
        end = NULL;
        value = strtof(p, &end);
        if (p == end)
            break;
        if (value > 0.0f)
            sum += value;
        p = end;
    }
    return sum;
}

static void DataTrackingPrintStats(bool *isMultiColor, int64_t *startMs, int64_t *completeMs, int64_t *durationMs,
                                   int *filamentUsed, int *filamentTotalEstimated, int *filamentWeightTotal,
                                   int *totalLayersPrinted)
{
    float total;
    float progress;
    double ratio;
    PrintInfo *info = ShareStateGetPrintInfo();
    PrintInfoJob *job = (PrintInfoJob *)((char *)info + 0x298);
    DeviceState state = ShareStateGetDeviceState();
    int64_t now;
    double duration;
    int64_t sessionStart;

    *isMultiColor = DataTrackingIsMultiColor(job->multiColorMap);
    now = DataTrackingNowMs();
    *completeMs = now;
    if (job->startTime != 0)
        *startMs = (int64_t)job->startTime * 1000;
    else if (job->printId != 0)
        *startMs = (int64_t)job->printId * 1000;
    else
        *startMs = now;
    duration = info->printDuration;
    if (duration > 0.0) {
        *durationMs = (int64_t)(duration * 1000.0);
    } else {
        sessionStart = DataTrackingPrintLifecycleStartMs();
        if (sessionStart > 0 && sessionStart < *completeMs)
            *durationMs = *completeMs - sessionStart;
        else
            *durationMs = 0;
    }
    total = 0.0f;
    if (job->filamentWeight > 0.0)
        total = (float)job->filamentWeight;
    else
        total = DataTrackingSumNumbers(job->filamentWeights);
    *filamentWeightTotal = (int)(total + 0.5f);
    *filamentTotalEstimated = *filamentWeightTotal;
    progress = (float)state.printProgress / 100.0f;
    if (progress < 0.0f)
        progress = 0.0f;
    if (progress > 100.0f)
        progress = 100.0f;
    if (total > 0.0f) {
        if (progress > 0.0f) {
            *filamentUsed = (int)(progress / 100.0f * total + 0.5f);
        } else if (job->filamentLength > 0.0 && info->filamentUsedPeak > 0.0) {
            ratio = info->filamentUsedPeak / job->filamentLength;
            if (ratio < 0.0)
                ratio = 0.0;
            if (ratio > 1.0)
                ratio = 1.0;
            *filamentUsed = (int)((float)ratio * total + 0.5f);
        } else {
            *filamentUsed = 0;
        }
    } else {
        *filamentUsed = 0;
    }
    *totalLayersPrinted = state.currentLayer;
}

void DataTrackingPrintControlPause(const char *reason)
{
    float progress;
    const char *why;
    int64_t now;
    int layer;
    DeviceState state;

    if (pauseReported) {
        logcImpl(1, "Control/DataTrackingPrintControl.c:267", "DataTrackingPrintControl key523 skip: already reported");
        return;
    }
    state = ShareStateGetDeviceState();
    why = DataTrackingPauseReason(reason);
    now = DataTrackingNowMs();
    progress = (float)state.printProgress / 100.0f;
    if (progress < 0.0f)
        progress = 0.0f;
    if (progress > 100.0f)
        progress = 100.0f;
    layer = state.currentLayer != 0 ? (int)state.currentLayer : -1;
    DataTrackingKey523(why, now, progress, layer);
    pauseReported = true;
    logcImpl(1, "Control/DataTrackingPrintControl.c:285",
             "DataTrackingPrintControl key523 reason=%s progress=%.1f layer=%d", why, progress, layer);
}

void DataTrackingPrintControlCancel(void)
{
    bool isMultiColor;
    int64_t startMs;
    int64_t completeMs;
    int64_t durationMs;
    int filamentUsed;
    int filamentTotalEstimated;
    int filamentWeightTotal;
    int totalLayersPrinted;

    if (endReported) {
        logcImpl(1, "Control/DataTrackingPrintControl.c:291",
                 "DataTrackingPrintControl key527 skip: end already reported");
        return;
    }
    isMultiColor = false;
    startMs = 0;
    completeMs = 0;
    durationMs = 0;
    filamentUsed = 0;
    filamentTotalEstimated = 0;
    filamentWeightTotal = 0;
    totalLayersPrinted = 0;
    DataTrackingPrintStats(&isMultiColor, &startMs, &completeMs, &durationMs, &filamentUsed, &filamentTotalEstimated,
                           &filamentWeightTotal, &totalLayersPrinted);
    DataTrackingKey527(isMultiColor, startMs, completeMs, durationMs, filamentUsed, filamentTotalEstimated,
                       filamentWeightTotal, totalLayersPrinted);
    endReported = true;
    pauseReported = false;
    logcImpl(1, "Control/DataTrackingPrintControl.c:306",
             "DataTrackingPrintControl key527 user_stop=%d duration=%lld layers=%d", userStop, durationMs,
             totalLayersPrinted);
}

void DataTrackingPrintControlError(const char *reason)
{
    const char *why;
    bool isMultiColor;
    int64_t startMs;
    int64_t completeMs;
    int64_t durationMs;
    int filamentUsed;
    int filamentTotalEstimated;
    int filamentWeightTotal;
    int totalLayersPrinted;

    if (endReported) {
        logcImpl(1, "Control/DataTrackingPrintControl.c:312",
                 "DataTrackingPrintControl key528 skip: end already reported");
        return;
    }
    why = DataTrackingErrorReason(reason);
    isMultiColor = false;
    startMs = 0;
    completeMs = 0;
    durationMs = 0;
    filamentUsed = 0;
    filamentTotalEstimated = 0;
    filamentWeightTotal = 0;
    totalLayersPrinted = 0;
    DataTrackingPrintStats(&isMultiColor, &startMs, &completeMs, &durationMs, &filamentUsed, &filamentTotalEstimated,
                           &filamentWeightTotal, &totalLayersPrinted);
    DataTrackingKey528(why, isMultiColor, startMs, completeMs, durationMs, filamentUsed, filamentTotalEstimated,
                       filamentWeightTotal, totalLayersPrinted);
    endReported = true;
    pauseReported = false;
    logcImpl(1, "Control/DataTrackingPrintControl.c:328",
             "DataTrackingPrintControl key528 reason=%s duration=%lld layers=%d", why, durationMs, totalLayersPrinted);
}

void DataTrackingPrintControlKlipperLost(void)
{
    if (DataTrackingPrintControlEndReported()) {
        logcImpl(1, "Control/DataTrackingPrintControl.c:334",
                 "DataTrackingPrintControl key528 klipper lost skip: end already reported");
        return;
    }
    if (!DataTrackingPrintLifecycleActive()) {
        logcImpl(1, "Control/DataTrackingPrintControl.c:339",
                 "DataTrackingPrintControl key528 klipper lost skip: no active print session");
        return;
    }
    DataTrackingPrintControlError("other");
    logcImpl(1, "Control/DataTrackingPrintControl.c:344",
             "DataTrackingPrintControl key528 klipper lost reported as other");
}
