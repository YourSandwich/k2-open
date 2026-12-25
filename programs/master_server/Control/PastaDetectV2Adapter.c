/* Feeds the spaghetti detection: the thresholds of a sensitivity level, whether the print is in a state to be watched,
 * and what the camera program found. AppPrint.c calls it; it has no thread and no state. GPLv3. */
#include "PastaDetectV2Adapter.h"

#include <string.h>

#include "AiMode.h"
#include "AppPrint.h"
#include "ShareState.h"
#include "logc.h"

void PastaDetectV2AdapterThresholds(int level, PastaDetectV2Thresholds *thresholds)
{
    if (thresholds == NULL) {
        return;
    }
    memset(thresholds, 0, sizeof(*thresholds));
    if (level == 2) {
        thresholds->level = 1;
        thresholds->step1 = 0.5f;
        thresholds->review = 0.6f;
        thresholds->confirm = 0.6f;
    } else {
        thresholds->level = 0;
        thresholds->step1 = 0.6f;
        thresholds->review = 0.7f;
        thresholds->confirm = 0.7f;
    }
}

void PastaDetectV2AdapterConditions(bool switchOn, bool aiIdle, PastaDetectV2Conditions *conditions)
{
    if (conditions == NULL) {
        return;
    }
    memset(conditions, 0, sizeof(*conditions));
    conditions->modeOn = AppPrintGetDevMode() != 0;
    conditions->printing = AppPrintGetDevState() == 1;
    conditions->camera = ShareStateGetDeviceState().cameraIsExist[0] != 0;
    conditions->progress = ShareStateGetDeviceState().printProgress > 0;
    conditions->selfTestDone = ShareStateGetDeviceState().prepareStage > 99;
    conditions->switchOn = switchOn;
    conditions->aiIdle = aiIdle;
}

bool PastaDetectV2AdapterCanAlarm(void)
{
    DeviceState state = ShareStateGetDeviceState();
    int mode = AppPrintGetDevMode();
    int devState = AppPrintGetDevState();
    bool modeOk = mode != 0;
    bool stateOk = devState == 1;
    bool camera = state.cameraIsExist[0] != 0;
    bool progress = state.printProgress > 0;
    bool selfTest = state.prepareStage > 99;
    bool ok = modeOk && stateOk && camera && progress && selfTest;

    if (!ok) {
        logcImpl(1, "Control/PastaDetectV2Adapter.c:77",
                 "pasta detect v2 | 实时监控态 | 不满足 | mode=%d modeOk=%d state=%d stateOk=%d camera=%d progress=%d "
                 "selfTest=%d",
                 mode, modeOk, devState, stateOk, camera, state.printProgress, state.prepareStage);
    }
    return ok;
}

void PastaDetectV2AdapterResult(const AiDetection *detections, int count, float threshold, bool copyImages, int kind,
                                PastaDetectV2Result *result)
{
    if (result == NULL) {
        return;
    }
    memset(result, 0, sizeof(*result));
    result->valid = detections != NULL && count >= 0;
    result->rawCount = count;
    result->threshold = threshold;
    if (!result->valid) {
        return;
    }
    for (int i = 0; i < count; i++) {
        if (detections[i].label != 0) {
            continue;
        }
        if (detections[i].prob > result->maxProb) {
            result->maxProb = detections[i].prob;
        }
        if (threshold > detections[i].prob) {
            continue;
        }
        result->hitCount++;
    }
    result->hit = result->hitCount > 0;
    if (copyImages && result->hit) {
        result->flag = AppPrintCopyCameraImages(kind) == 0;
    }
}
