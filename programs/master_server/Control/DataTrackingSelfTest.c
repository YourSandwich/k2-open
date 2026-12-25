/* Usage record key509: how long a self-test took and how many of its steps passed. Two of them: the one before a print
 * and the one of a new printer ("boot"). Names are ours where no log text gives them. GPLv3. */
#include "DataTrackingSelfTest.h"

#include <stdbool.h>

#include "DataTrackingKeys.h"
#include "DataTrackingUtils.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "logc.h"

static bool active;
static bool reported;
static unsigned long long startMs;
static int failedItems;
static bool bootActive;
static bool bootReported;
static unsigned long long bootStartMs;

void DataTrackingSelfTestReset(void)
{
    active = false;
    reported = false;
    startMs = 0;
    failedItems = 0;
}

void DataTrackingSelfTestBegin(__attribute__((unused)) const char *start)
{
    if (active && !reported) {
        logcImpl(1, "Control/DataTrackingSelfTest.c:33", "DataTrackingSelfTest begin skip: session already active");
        return;
    }
    if (ShareStateGetPrintInfo()->withSelfTest == 0) {
        logcImpl(1, "Control/DataTrackingSelfTest.c:38", "DataTrackingSelfTest begin skip: withSelfTest off");
        DataTrackingSelfTestReset();
        return;
    }
    active = true;
    reported = false;
    failedItems = 0;
    startMs = DataTrackingNowMs();
    logcImpl(1, "Control/DataTrackingSelfTest.c:49", "DataTrackingSelfTest session begin (key508 deferred)");
}

void DataTrackingSelfTestMarkFailed(void)
{
    if (!active || reported) {
        return;
    }
    failedItems++;
    logcImpl(1, "Control/DataTrackingSelfTest.c:57", "DataTrackingSelfTest mark failed_items=%d", failedItems);
}

void DataTrackingSelfTestEnd(TrackingResult result)
{
    if (!active) {
        logcImpl(1, "Control/DataTrackingSelfTest.c:63", "DataTrackingSelfTest key509 skip: no active session");
        return;
    }
    if (reported) {
        logcImpl(1, "Control/DataTrackingSelfTest.c:67", "DataTrackingSelfTest key509 skip: already reported");
        return;
    }
    unsigned long long now = DataTrackingNowMs();
    unsigned long long duration = now > startMs ? now - startMs : 0;
    if (duration == 0) {
        duration = 1;
    }
    int steps = ShareStateGetPrepareStepCount();
    int step = ShareStateGetPrepareStepIndex();
    int passed = 0;
    int failed = failedItems;
    if (failed < 0) {
        failed = 0;
    }
    if (result == TRACKING_RESULT_SUCCESS) {
        passed = steps > 0 ? steps : 0;
    } else {
        passed = step > 0 ? step : 0;
        if (steps > 0 && passed > steps) {
            passed = steps;
        }
        if (result == TRACKING_RESULT_FAILED && failed <= 0) {
            failed = 1;
        }
    }
    DataTrackingKey509(duration, passed, failed, result);
    reported = true;
    active = false;
    logcImpl(1, "Control/DataTrackingSelfTest.c:102",
             "DataTrackingSelfTest key509 result=%d duration=%llu passed=%d failed=%d", (int)result, duration, passed,
             failed);
}

void DataTrackingSelfTestBootBegin(void)
{
    if (bootActive && !bootReported) {
        logcImpl(1, "Control/DataTrackingSelfTest.c:108",
                 "DataTrackingSelfTest boot begin skip: session already active");
        return;
    }
    bootActive = true;
    bootReported = false;
    bootStartMs = DataTrackingNowMs();
    logcImpl(1, "Control/DataTrackingSelfTest.c:115", "DataTrackingSelfTest boot session begin (key508 deferred)");
}

void DataTrackingSelfTestBootEnd(TrackingResult result)
{
    if (!bootActive) {
        logcImpl(1, "Control/DataTrackingSelfTest.c:121", "DataTrackingSelfTest boot key509 skip: no active session");
        return;
    }
    if (bootReported) {
        logcImpl(1, "Control/DataTrackingSelfTest.c:125", "DataTrackingSelfTest boot key509 skip: already reported");
        return;
    }
    unsigned long long now = DataTrackingNowMs();
    unsigned long long duration = now > bootStartMs ? now - bootStartMs : 0;
    if (duration == 0) {
        duration = 1;
    }
    int items = 1;
    int model = SaveFileGetSystemConfig().model;
    if (model == 1020 || model == 1015 || model == 1014 || model == 1017) {
        items = 8;
    } else if (model == 1022) {
        items = 3;
    }
    int passed = 0;
    int failed = 0;
    if (result == TRACKING_RESULT_SUCCESS) {
        passed = items;
    } else if (result == TRACKING_RESULT_FAILED) {
        failed = items;
    }
    DataTrackingKey509(duration, passed, failed, result);
    bootReported = true;
    bootActive = false;
    logcImpl(1, "Control/DataTrackingSelfTest.c:153",
             "DataTrackingSelfTest boot key509 result=%d duration=%llu passed=%d failed=%d", (int)result, duration,
             passed, failed);
}
