/* Rewrites fault codes and decides which of them the screen shows as a popup: a code that was closed comes back only
 * after the operation its rule names. Other managers call it; it has no thread of its own. GPLv3. */
#include "FaultCodeFilterManager.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include "AiMode.h"
#include "AppPrint.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "TimeUtils.h"
#include "logc.h"
#include "std_event_signal.h"

typedef struct FaultRuleDefault {
    unsigned int code;
    int trigger;
    int recovery;
} FaultRuleDefault;

typedef struct FaultRule {
    unsigned int code;
    int trigger;
    int recovery;
    bool active;
    unsigned long long activeMs;
    bool processed;
} FaultRule;

typedef struct FaultStatus {
    bool running;
    bool printing;
    DeviceStateFault fault;
    DeviceStateFault faultPopup;
    bool clearFault;
    int printControl;
    bool startPrint;
    bool nozzleHeat;
    bool bedHeat;
    bool chamberHeat;
    int nozzleTarget;
    int bedTarget;
    int chamberTarget;
    bool axisMove;
    bool fanControl;
    bool lightControl;
    bool nonNozzleTemp;
    bool nonClearFault;
    bool interaction;
    unsigned long long updateMs;
} FaultStatus;

typedef struct FaultConversion {
    unsigned int from;
    unsigned int to;
} FaultConversion;

typedef struct FaultFilter {
    DeviceStateFault lastFault;
    FaultRule rules[100];
    unsigned int ruleCount;
    FaultStatus status;
    pthread_mutex_t lock;
    bool inited;
    bool autoReset;
    FaultConversion conversions[100];
    unsigned int conversionCount;
    EventSignal checked;
    bool signalInited;
    bool signalAwaited;
    unsigned long long activeRules;
    unsigned long long processedRules;
    unsigned long long totalChecks;
    unsigned long long conversionTotal;
} FaultFilter;

static const FaultRuleDefault faultRuleDefaults[] = {
    {2509, FAULT_TRIGGER_NOZZLE_HEAT, FAULT_RECOVERY_POWER_CYCLE},
    {2511, FAULT_TRIGGER_CHAMBER_HEAT, FAULT_RECOVERY_POWER_CYCLE},
    {2515, FAULT_TRIGGER_NOZZLE_HEAT, FAULT_RECOVERY_POWER_CYCLE},
    {2516, FAULT_TRIGGER_BED_HEAT, FAULT_RECOVERY_POWER_CYCLE},
    {2564, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {2566, FAULT_TRIGGER_AXIS_MOVE, FAULT_RECOVERY_NONE},
    {2567, FAULT_TRIGGER_AXIS_MOVE, FAULT_RECOVERY_NONE},
    {2568, FAULT_TRIGGER_AXIS_MOVE, FAULT_RECOVERY_NONE},
    {2798, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {2571, FAULT_TRIGGER_ANY, FAULT_RECOVERY_CLOSE_POPUP},
    {109, FAULT_TRIGGER_NOZZLE_HEAT_OR_RESUME, FAULT_RECOVERY_SELF},
    {2000, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {2001, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {2060, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {2092, FAULT_TRIGGER_ANY, FAULT_RECOVERY_NONE},
    {2093, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {2094, FAULT_TRIGGER_ANY, FAULT_RECOVERY_NONE},
    {2294, FAULT_TRIGGER_ANY, FAULT_RECOVERY_NONE},
    {2353, FAULT_TRIGGER_ANY, FAULT_RECOVERY_NONE},
    {2354, FAULT_TRIGGER_ANY, FAULT_RECOVERY_NONE},
    {2355, FAULT_TRIGGER_ANY, FAULT_RECOVERY_NONE},
    {3000, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {3001, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {3002, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {110, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
    {111, FAULT_TRIGGER_ANY, FAULT_RECOVERY_POWER_CYCLE},
};

static FaultFilter filter;

static void FaultFilterResetStatus(void);
static void FaultFilterLogDebugInfo(void);

static void FaultFilterLock(void)
{
    if (filter.inited) {
        pthread_mutex_lock(&filter.lock);
    }
}

static void FaultFilterUnlock(void)
{
    if (filter.inited) {
        pthread_mutex_unlock(&filter.lock);
    }
}

static FaultRule *FaultFilterFindRule(unsigned int code)
{
    for (unsigned int i = 0; i < filter.ruleCount; i++) {
        if (code == filter.rules[i].code) {
            return &filter.rules[i];
        }
    }
    return NULL;
}

unsigned long long FaultFilterNowMs(void)
{
    TimeUtils *clock = TimeUtilsCreate();
    unsigned long long now = clock->nowMs(clock);
    TimeUtilsDestroy(clock);
    return now;
}

static int FaultFilterRecordConversion(unsigned int from, unsigned int to)
{
    if (filter.conversionCount >= 100) {
        logcImpl(2, "Control/FaultCodeFilterManager.c:135", "Failed to record conversion: conversion table is full");
        return -1;
    }
    for (unsigned int i = 0; i < filter.conversionCount; i++) {
        if (to == filter.conversions[i].to && from == filter.conversions[i].from) {
            return 0;
        }
    }
    filter.conversions[filter.conversionCount].from = from;
    filter.conversions[filter.conversionCount].to = to;
    filter.conversionCount++;
    logcImpl(1, "Control/FaultCodeFilterManager.c:153", "Recorded fault code conversion: %d -> %d", from, to);
    return 0;
}

static unsigned int FaultFilterOriginalCode(unsigned int code)
{
    for (unsigned int i = 0; i < filter.conversionCount; i++) {
        if (code == filter.conversions[i].to) {
            return filter.conversions[i].from;
        }
    }
    return code;
}

static bool FaultFilterTriggerMet(FaultRule *rule)
{
    if (rule == NULL) {
        return false;
    }
    FaultStatus *status = &filter.status;
    bool heating;
    bool resuming;
    switch (rule->trigger) {
    case FAULT_TRIGGER_ANY:
        return status->nonClearFault;
    case FAULT_TRIGGER_PRINT:
        return status->startPrint || status->printControl != 0;
    case FAULT_TRIGGER_NOZZLE_HEAT:
        return status->nozzleHeat && status->nozzleTarget > 0;
    case FAULT_TRIGGER_NOZZLE_HEAT_OR_RESUME:
        heating = status->nozzleHeat && status->nozzleTarget > 0;
        resuming = status->printControl == 3 || status->printControl == 4;
        return heating || resuming;
    case FAULT_TRIGGER_BED_HEAT:
        return status->bedHeat && status->bedTarget > 0;
    case FAULT_TRIGGER_CHAMBER_HEAT:
        return status->chamberHeat && status->chamberTarget > 0;
    case FAULT_TRIGGER_AXIS_MOVE:
        return status->axisMove;
    case FAULT_TRIGGER_NOT_CLEAR:
        return status->nonClearFault;
    }
    return false;
}

static void FaultFilterOnInteraction(MsgFrame *msg)
{
    if (msg == NULL) {
        return;
    }
    filter.status.interaction = true;
    filter.status.updateMs = FaultFilterNowMs();
}

int FaultCodeFilterManagerInit(void)
{
    if (filter.inited) {
        return 0;
    }
    memset(&filter, 0, sizeof(filter));
    if (pthread_mutex_init(&filter.lock, NULL) != 0) {
        return -1;
    }
    if (!filter.signalInited) {
        if (EventSignalInit(&filter.checked) != 0) {
            logcImpl(3, "Control/FaultCodeFilterManager.c:259", "Failed to initialize message process signal");
            pthread_mutex_destroy(&filter.lock);
            return -1;
        }
        filter.signalInited = true;
        filter.signalAwaited = false;
        logcImpl(1, "Control/FaultCodeFilterManager.c:265", "Message process signal initialized successfully");
    }
    memset(&filter.lastFault, 0, sizeof(filter.lastFault));
    filter.ruleCount = 0;
    for (unsigned int i = 0; i < 26 && filter.ruleCount < 100; i++) {
        FaultRule *rule = &filter.rules[filter.ruleCount];
        rule->code = faultRuleDefaults[i].code;
        rule->trigger = faultRuleDefaults[i].trigger;
        rule->recovery = faultRuleDefaults[i].recovery;
        rule->active = false;
        rule->activeMs = 0;
        rule->processed = false;
        filter.ruleCount++;
    }
    filter.status.updateMs = FaultFilterNowMs();
    filter.activeRules = 0;
    filter.processedRules = 0;
    filter.totalChecks = 0;
    filter.conversionTotal = 0;
    filter.conversionCount = 0;
    filter.autoReset = true;
    filter.inited = true;
    return 0;
}

void FaultCodeFilterManagerDeinit(void)
{
    if (!filter.inited) {
        return;
    }
    pthread_mutex_lock(&filter.lock);
    filter.inited = false;
    pthread_mutex_unlock(&filter.lock);
    pthread_mutex_destroy(&filter.lock);
    if (filter.signalInited) {
        filter.checked.destroy(&filter.checked);
        filter.signalInited = false;
        filter.signalAwaited = false;
        logcImpl(1, "Control/FaultCodeFilterManager.c:326", "Message process signal destroyed successfully");
    }
    memset(&filter, 0, sizeof(filter));
}

static bool FaultFilterShouldShow(DeviceStateFault *fault)
{
    bool show = true;
    bool autoReset = false;
    if (!filter.inited || fault == NULL) {
        return true;
    }
    FaultRule *rule = FaultFilterFindRule(fault->code);
    FaultStatus *status = &filter.status;
    if (rule == NULL) {
        show = true;
    } else if (!rule->active) {
        rule->active = true;
        rule->activeMs = FaultFilterNowMs();
        rule->processed = false;
        filter.activeRules++;
        logcImpl(1, "Control/FaultCodeFilterManager.c:357", "Fault code %d first Active", fault->code);
        show = true;
    } else if (rule->processed) {
        logcImpl(1, "Control/FaultCodeFilterManager.c:361", "Checking trigger condition for fault code %d",
                 fault->code);
        if (status->clearFault) {
            logcImpl(1, "Control/FaultCodeFilterManager.c:365",
                     "Fault code %d has clear fault code operation, showing Fault code 0", fault->code);
            show = true;
        } else {
            bool met = FaultFilterTriggerMet(rule);
            if (met) {
                rule->processed = false;
                logcImpl(1, "Control/FaultCodeFilterManager.c:373",
                         "Fault code %d trigger condition met, allowing display", fault->code);
                show = true;
            } else {
                logcImpl(1, "Control/FaultCodeFilterManager.c:377",
                         "Fault code %d will be filtered due to trigger condition not met, not allowing display",
                         fault->code);
                show = false;
            }
        }
    } else {
        logcImpl(1, "Control/FaultCodeFilterManager.c:384",
                 "Fault code %d is active but not processed, not showing popup", fault->code);
        show = false;
    }
    autoReset = filter.autoReset;
    if (autoReset) {
        FaultFilterResetStatus();
    }
    return show;
}

static bool FaultFilterMarkProcessed(unsigned int code, bool *unknown)
{
    if (!filter.inited) {
        return false;
    }
    FaultRule *rule = FaultFilterFindRule(code);
    if (rule != NULL) {
        if (!rule->active) {
            logcImpl(1, "Control/FaultCodeFilterManager.c:421", "Fault code %d rule found but not active", code);
            return false;
        }
        if (!rule->processed) {
            rule->processed = true;
            logcImpl(1, "Control/FaultCodeFilterManager.c:427", "Fault code %d marked as processed", code);
            filter.processedRules++;
        }
        return true;
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:432",
             "Fault code %d cannot be marked as processed directly: rule not found", code);
    unsigned int original = FaultFilterOriginalCode(code);
    if (original != code) {
        logcImpl(1, "Control/FaultCodeFilterManager.c:437", "Found original fault code %d for converted code %d",
                 original, code);
        FaultRule *originalRule = FaultFilterFindRule(original);
        if (originalRule != NULL) {
            if (!originalRule->active) {
                logcImpl(1, "Control/FaultCodeFilterManager.c:443", "Original fault code %d rule found but not active",
                         original);
                return false;
            }
            if (!originalRule->processed) {
                originalRule->processed = true;
                logcImpl(1, "Control/FaultCodeFilterManager.c:448",
                         "Original fault code %d marked as processed via converted code %d", original, code);
                filter.processedRules++;
            }
            return true;
        }
        logcImpl(1, "Control/FaultCodeFilterManager.c:453",
                 "Original fault code %d cannot be marked as processed: rule not found", original);
    } else {
        logcImpl(1, "Control/FaultCodeFilterManager.c:456",
                 "Updating fault code %d to error state manager without rule matching", code);
        *unknown = true;
    }
    return true;
}

void FaultCodeFilterManagerUpdateStatus(ShareStatePicture *picture)
{
    if (picture == NULL || !filter.inited) {
        return;
    }
    FaultFilterLock();
    FaultStatus *status = &filter.status;
    DeviceState *device = &picture->deviceState;
    status->running = device->printState == 1 || device->printState == 2;
    status->printing = device->klipperPrint == 1;
    status->fault = device->fault;
    status->faultPopup = device->faultPopup;
    status->updateMs = FaultFilterNowMs();
    FaultFilterUnlock();
}

static void FaultFilterResetStatus(void)
{
    if (!filter.inited) {
        return;
    }
    FaultStatus *status = &filter.status;
    status->clearFault = false;
    status->printControl = 0;
    status->startPrint = false;
    status->nozzleHeat = false;
    status->bedHeat = false;
    status->chamberHeat = false;
    status->nozzleTarget = 0;
    status->bedTarget = 0;
    status->chamberTarget = 0;
    status->axisMove = false;
    status->fanControl = false;
    status->lightControl = false;
    status->nonNozzleTemp = false;
    status->nonClearFault = false;
    status->interaction = false;
    status->updateMs = FaultFilterNowMs();
    logcImpl(1, "Control/FaultCodeFilterManager.c:546", "System status has been reset, last update time: %llu ms",
             status->updateMs);
}

static int FaultFilterOnOtherMessage(MsgFrame *msg)
{
    if (msg == NULL || !filter.inited) {
        return -1;
    }
    FaultFilterLock();
    FaultFilterOnInteraction(msg);
    FaultFilterUnlock();
    return 0;
}

static FaultStatus FaultFilterGetStatus(void)
{
    FaultStatus status = {0};
    if (!filter.inited) {
        return status;
    }
    status = filter.status;
    return status;
}

void FaultCodeFilterManagerResetRules(void)
{
    if (!filter.inited) {
        return;
    }
    FaultFilterLock();
    for (unsigned int i = 0; i < filter.ruleCount; i++) {
        FaultRule *rule = &filter.rules[i];
        rule->active = false;
        rule->activeMs = 0;
        rule->processed = false;
    }
    filter.activeRules = 0;
    filter.processedRules = 0;
    FaultFilterUnlock();
}

void FaultCodeFilterManagerExpire(void)
{
    if (!filter.inited) {
        return;
    }
    FaultFilterLock();
    unsigned long long now = FaultFilterNowMs();
    unsigned long long expireMs = 3600000;
    FaultStatus *status = &filter.status;
    if (now - status->updateMs > 30000) {
        status->fanControl = false;
        status->lightControl = false;
        status->startPrint = false;
    }
    for (unsigned int i = 0; i < filter.ruleCount; i++) {
        FaultRule *rule = &filter.rules[i];
        if (rule->active && rule->processed && now - rule->activeMs > expireMs) {
            rule->active = false;
            rule->activeMs = 0;
            rule->processed = false;
            filter.activeRules--;
            filter.processedRules--;
        }
    }
    FaultFilterUnlock();
}

void FaultCodeFilterManagerPowerCycled(void)
{
    if (!filter.inited) {
        return;
    }
    FaultFilterLock();
    for (unsigned int i = 0; i < filter.ruleCount; i++) {
        FaultRule *rule = &filter.rules[i];
        if (rule->recovery == FAULT_RECOVERY_POWER_CYCLE) {
            rule->active = false;
            rule->processed = false;
            rule->activeMs = 0;
        }
    }
    FaultFilterUnlock();
}

void FaultCodeFilterManagerSelfRecovered(unsigned int code)
{
    if (!filter.inited) {
        return;
    }
    FaultFilterLock();
    FaultRule *rule = FaultFilterFindRule(code);
    if (rule != NULL && rule->recovery == FAULT_RECOVERY_SELF) {
        rule->active = false;
        rule->processed = false;
        rule->activeMs = 0;
    }
    FaultFilterUnlock();
}

void FaultCodeFilterManagerRetried(unsigned int code)
{
    if (!filter.inited) {
        return;
    }
    FaultFilterLock();
    FaultRule *rule = FaultFilterFindRule(code);
    if (rule != NULL && rule->recovery == FAULT_RECOVERY_RETRY) {
        rule->active = false;
        rule->processed = false;
        rule->activeMs = 0;
    }
    FaultFilterUnlock();
}

int FaultCodeFilterManagerGetRecovery(unsigned int code)
{
    if (!filter.inited) {
        return 0;
    }
    FaultFilterLock();
    FaultRule *rule = FaultFilterFindRule(code);
    int recovery = rule != NULL ? rule->recovery : 0;
    FaultFilterUnlock();
    return recovery;
}

int FaultCodeFilterManagerResetRule(unsigned int code)
{
    if (!filter.inited) {
        return -1;
    }
    FaultFilterLock();
    FaultRule *rule = FaultFilterFindRule(code);
    if (rule != NULL) {
        if (rule->active) {
            filter.activeRules--;
            if (rule->processed) {
                filter.processedRules--;
            }
        }
        rule->active = false;
        rule->processed = false;
        rule->activeMs = 0;
        FaultFilterUnlock();
        return 0;
    }
    FaultFilterUnlock();
    return -1;
}

int FaultCodeFilterManagerSetRule(unsigned int code, int trigger, int recovery)
{
    if (!filter.inited || filter.ruleCount >= 100) {
        return -1;
    }
    FaultFilterLock();
    FaultRule *rule = FaultFilterFindRule(code);
    if (rule != NULL) {
        rule->recovery = recovery;
        rule->trigger = trigger;
        FaultFilterUnlock();
        return 0;
    }
    FaultRule *added = &filter.rules[filter.ruleCount];
    added->code = code;
    added->trigger = trigger;
    added->recovery = recovery;
    added->active = false;
    added->activeMs = 0;
    added->processed = false;
    filter.ruleCount++;
    FaultFilterUnlock();
    return 0;
}

/* Stock empties the two texts with an empty format. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-zero-length"
static bool FaultFilterConvert(DeviceStateFault *fault)
{
    if (fault == NULL || !filter.inited) {
        return false;
    }
    bool converted = false;
    unsigned int original = fault->code;
    FaultRule *rule __attribute__((unused)) = FaultFilterFindRule(fault->code);
    FaultStatus *status = &filter.status;
    if (status->clearFault) {
        logcImpl(1, "Control/FaultCodeFilterManager.c:839",
                 "Converting fault code %d to 0 because it's active and has clear fault code operation", fault->code);
        fault->code = 0;
        fault->error = 0;
        snprintf(fault->msg, sizeof(fault->msg), "");
        snprintf(fault->value, sizeof(fault->value), "");
        converted = true;
        return converted;
    }
    switch (fault->code) {
    case 2564:
        if ((status->nozzleHeat && status->nozzleTarget > 0) || status->startPrint) {
            logcImpl(1, "Control/FaultCodeFilterManager.c:855",
                     "Fault code 2564: Nozzle is heating, target temperature is %d°C, keeping original fault code",
                     status->nozzleTarget);
            fault->code = 2564;
            converted = true;
        } else if (status->nonNozzleTemp) {
            logcImpl(1, "Control/FaultCodeFilterManager.c:861",
                     "Converting fault code 2564 to 2060 due to special condition");
            fault->code = 2060;
            fault->error = 0;
            snprintf(fault->msg, sizeof(fault->msg), "System error");
            snprintf(fault->value, sizeof(fault->value), "");
            converted = true;
            FaultFilterRecordConversion(original, fault->code);
        }
        break;
    case 2521:
    case 2522:
    case 2532:
    case 2536:
        logcImpl(1, "Control/FaultCodeFilterManager.c:879", "Converting hardware strain gauge fault code %d to 2536",
                 fault->code);
        if (fault->code != 2536) {
            fault->code = 2536;
            fault->error = 0;
            converted = true;
        }
        break;
    case 2520:
    case 2523:
    case 2524:
    case 2526:
    case 2527:
    case 2529:
    case 2533:
    case 2537:
        logcImpl(1, "Control/FaultCodeFilterManager.c:899",
                 "Converting external interference strain gauge fault code %d to 2537", fault->code);
        if (fault->code != 2537) {
            fault->code = 2537;
            fault->error = 0;
            converted = true;
        }
        break;
    case 2358:
        logcImpl(1, "Control/FaultCodeFilterManager.c:912",
                 "Converting external material rack runout fault code %d to 116", fault->code);
        fault->code = 116;
        fault->error = 0;
        converted = true;
        break;
    case 2513:
    case 2514:
        logcImpl(1, "Control/FaultCodeFilterManager.c:924", "Converting command parameter fault code %d to 2455",
                 fault->code);
        fault->code = 2455;
        fault->error = 0;
        converted = true;
        break;
    case 2020:
        logcImpl(1, "Control/FaultCodeFilterManager.c:935", "Converting homing error 2020 fault code %d to 2581",
                 fault->code);
        fault->code = 2581;
        fault->error = 0;
        converted = true;
        break;
    case 2349:
        logcImpl(1, "Control/FaultCodeFilterManager.c:944", "Converting auto leveling fault code %d to 2536",
                 fault->code);
        fault->code = 2536;
        fault->error = 0;
        converted = true;
        break;
    case 2353:
    case 2354:
        logcImpl(1, "Control/FaultCodeFilterManager.c:954", "Converting stepper/motion control fault code %d to 2355",
                 fault->code);
        fault->code = 2355;
        fault->error = 0;
        converted = true;
        break;
    case 2560:
        logcImpl(1, "Control/FaultCodeFilterManager.c:963", "Converting main MCU communication fault code %d to 110",
                 fault->code);
        fault->code = 110;
        fault->error = 0;
        converted = true;
        break;
    case 2561:
        logcImpl(1, "Control/FaultCodeFilterManager.c:972", "Converting nozzle MCU communication fault code %d to 111",
                 fault->code);
        fault->code = 111;
        fault->error = 0;
        converted = true;
        break;
    case 2562:
        logcImpl(1, "Control/FaultCodeFilterManager.c:981", "Converting bed MCU communication fault code %d to 112",
                 fault->code);
        fault->code = 112;
        fault->error = 0;
        converted = true;
        break;
    case 2763:
        logcImpl(1, "Control/FaultCodeFilterManager.c:990",
                 "Converting leveling gcode load/parse fault code %d to 2571", fault->code);
        fault->code = 2571;
        fault->error = 0;
        converted = true;
        break;
    default:
        if (fault->code >= 2245 && fault->code < 2256) {
            logcImpl(1, "Control/FaultCodeFilterManager.c:1000", "Converting command parameter fault code %d to 2455",
                     fault->code);
            fault->code = 2455;
            fault->error = 0;
            converted = true;
        }
        break;
    }
    return converted;
}
#pragma GCC diagnostic pop

bool FaultCodeCheckForErrorManager(int *code, char *msg, char *value, bool *isProcessed)
{
    if (!filter.inited) {
        logcImpl(2, "Control/FaultCodeFilterManager.c:1022", "Fault code filter manager not initialized");
        if (isProcessed != NULL) {
            *isProcessed = false;
        }
        return true;
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:1026", "FaultCodeCheckForErrorManager-------------------start");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1027", "Received fault code check request: code=%d",
             code != NULL ? *code : -1);
    if (code == NULL || *code == 0 || *code == 0) {
        logcImpl(1, "Control/FaultCodeFilterManager.c:1029", "Clearing fault code");
        if (isProcessed != NULL) {
            *isProcessed = true;
        }
        if (filter.signalInited && filter.signalAwaited) {
            filter.checked.raise(&filter.checked);
            logcImpl(1, "Control/FaultCodeFilterManager.c:1035",
                     "FaultCodeCheckForErrorManager: sent signal to waiting ProcessTriEndMessage");
        }
        return true;
    }
    FaultFilterLock();
    filter.totalChecks++;
    DeviceStateFault fault = {0};
    fault.code = *code;
    fault.error = 0;
    if (msg != NULL) {
        snprintf(fault.msg, sizeof(fault.msg), "%s", msg);
        logcImpl(1, "Control/FaultCodeFilterManager.c:1052", "Original fault message: %s", msg);
    }
    if (value != NULL) {
        snprintf(fault.value, sizeof(fault.value), "%s", value);
        logcImpl(1, "Control/FaultCodeFilterManager.c:1056", "Original fault value: %s", value);
    }
    DeviceStateFault original = fault;
    if (FaultFilterConvert(&fault)) {
        filter.conversionTotal++;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1066", "Fault code converted from %d to %d", original.code,
                 fault.code);
        *code = fault.code;
        if (fault.code == 0) {
            filter.lastFault = original;
            filter.lastFault.isProcessed = true;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1073", "Saved last non-zero fault code: %d", original.code);
        }
        if (msg != NULL) {
            logcImpl(1, "Control/FaultCodeFilterManager.c:1077", "Fault code message before: %s, after: %s", msg,
                     fault.msg);
            snprintf(msg, 1024, "%s", fault.msg);
            logcImpl(1, "Control/FaultCodeFilterManager.c:1079", "Fault code message updated: %s", msg);
        }
        if (value != NULL) {
            logcImpl(1, "Control/FaultCodeFilterManager.c:1082", "Fault code value before: %s, after: %s", value,
                     fault.value);
            snprintf(value, 1024, "%s", fault.value);
            logcImpl(1, "Control/FaultCodeFilterManager.c:1084", "Fault code value updated: %s", value);
        }
    }
    FaultRule *rule = FaultFilterFindRule(original.code);
    if (rule == NULL) {
        logcImpl(2, "Control/FaultCodeFilterManager.c:1091",
                 "No rule found for fault code %d, default to showing popup", original.code);
        FaultFilterResetStatus();
        if (isProcessed != NULL) {
            *isProcessed = false;
        }
        FaultFilterUnlock();
        return true;
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:1102",
             "Found filter rule for fault code %d, trigger condition: %d, recovery mechanism: %d", original.code,
             rule->trigger, rule->recovery);
    switch (rule->recovery) {
    case FAULT_RECOVERY_SELF:
        logcImpl(1, "Control/FaultCodeFilterManager.c:1105", "Fault code %d is self-recovery, handling automatically",
                 original.code);
        break;
    case FAULT_RECOVERY_POWER_CYCLE:
        logcImpl(1, "Control/FaultCodeFilterManager.c:1110", "Fault code %d requires power cycle recovery",
                 original.code);
        break;
    case FAULT_RECOVERY_RETRY:
        logcImpl(1, "Control/FaultCodeFilterManager.c:1114", "Fault code %d supports retry recovery", original.code);
        break;
    case FAULT_RECOVERY_CLOSE_POPUP:
        logcImpl(1, "Control/FaultCodeFilterManager.c:1118", "Fault code %d supports close popup recovery",
                 original.code);
        break;
    default:
        logcImpl(1, "Control/FaultCodeFilterManager.c:1122", "Fault code %d has no specific recovery mechanism",
                 original.code);
        break;
    }
    FaultFilterLogDebugInfo();
    bool show = FaultFilterShouldShow(&original);
    if (isProcessed != NULL) {
        if (rule != NULL && rule->active) {
            *isProcessed = rule->processed;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1134",
                     "Rule active, Setting [isProcessed=%s] for fault code %d", *isProcessed ? "true" : "false",
                     original.code);
        } else {
            *isProcessed = false;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1137",
                     "Rule not active, Setting [isProcessed=%s] for fault code %d", *isProcessed ? "true" : "false",
                     original.code);
        }
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:1141", "Fault code %d should show popup: %s", original.code,
             show ? "true" : "false");
    FaultFilterUnlock();
    if (filter.signalInited && filter.signalAwaited) {
        filter.checked.raise(&filter.checked);
        logcImpl(1, "Control/FaultCodeFilterManager.c:1148",
                 "FaultCodeCheckForErrorManager: sent signal to waiting ProcessTriEndMessage");
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:1151", "FaultCodeCheckForErrorManager-------------------end");
    return show;
}

static void UpdateFilterFromDisControl(DisControlPrint *print)
{
    if (print == NULL || !filter.inited) {
        return;
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:1164", "UpdateFilterFromDisControl-------------------start");
    FaultFilterLock();
    bool unknown = false;
    size_t fields = CountProtobufMessageFields((ProtobufCMessage *)print);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1170", "Display control print message has %d fields", fields);
    if (fields == 0) {
        FaultFilterUnlock();
        return;
    }
    FaultStatus *status = &filter.status;
    status->updateMs = FaultFilterNowMs();
    status->interaction = true;
    if (print->nozzletemp != NULL) {
        status->nozzleHeat = true;
        status->nozzleTarget = print->nozzletemp->extruder;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1185", "Display: Nozzle heating operation detected");
    }
    if (print->bedtemp != NULL) {
        status->bedHeat = true;
        status->bedTarget = print->bedtemp->heater_bed;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1190", "Display: Bed heating operation detected");
    }
    if (print->chambertargettemp != NULL) {
        status->chamberHeat = true;
        status->chamberTarget = print->chambertargettemp->chamber;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1195", "Display: Chamber heating operation detected");
    }
    if (print->has_returnhome || print->has_axismove) {
        status->axisMove = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1199", "Display: Axis movement operation detected");
    }
    if (print->fancontrol != NULL) {
        status->fanControl = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1203", "Display: Fan control operation detected");
    }
    if (print->syssetting != NULL) {
        SystemSetting *setting = print->syssetting;
        if (setting->has_lightsw) {
            status->lightControl = true;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1211", "Display: Light operation detected");
        }
    }
    if (print->has_printctr) {
        status->printControl = print->printctr;
        switch (print->printctr) {
        case 1:
            logcImpl(1, "Control/FaultCodeFilterManager.c:1220", "Display: Print stop operation detected");
            break;
        case 2:
            logcImpl(1, "Control/FaultCodeFilterManager.c:1223", "Display: Print pause operation detected");
            break;
        case 3:
            logcImpl(1, "Control/FaultCodeFilterManager.c:1226", "Display: Print resume operation detected");
            break;
        case 4:
        case 5:
        case 6:
            logcImpl(1, "Control/FaultCodeFilterManager.c:1231", "Display: Print control operation detected (type: %d)",
                     print->printctr);
            break;
        }
    }
    if (print->print != NULL) {
        status->startPrint = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1238", "Display: Start print operation detected");
    }
    if (print->nozzletemp == NULL && !print->has_clearfaultcode && fields != 0) {
        status->nonNozzleTemp = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1244", "Display: Non-nozzletemp operation detected");
    }
    if (print->has_clearfaultcode) {
        if (print->has_popup_fault_code) {
            bool processed = FaultFilterMarkProcessed(print->popup_fault_code, &unknown);
            if (processed) {
                status->clearFault = true;
                logcImpl(1, "Control/FaultCodeFilterManager.c:1254",
                         "Display: Clear fault code operation detected, processed=%d", processed);
            }
        } else {
            status->interaction = false;
        }
    } else {
        status->nonClearFault = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1261", "Display: Non-clear fault code operation detected");
    }
    FaultFilterUnlock();
    logcImpl(1, "Control/FaultCodeFilterManager.c:1265", "UpdateFilterFromDisControl-------------------end");
    if (unknown) {
        char msg[1024] = {0};
        AppPrintSetFault(print->popup_fault_code, msg, NULL, 0);
    }
}

static void UpdateFilterFromAppControl(AppControlPrint *print)
{
    if (print == NULL || !filter.inited) {
        return;
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:1283", "UpdateFilterFromAppControl-------------------start");
    FaultFilterLock();
    bool unknown __attribute__((unused)) = false;
    size_t fields = CountProtobufMessageFields((ProtobufCMessage *)print);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1289", "App control print message has %d fields", fields);
    if (fields == 0) {
        FaultFilterUnlock();
        return;
    }
    FaultStatus *status = &filter.status;
    status->updateMs = FaultFilterNowMs();
    status->interaction = true;
    if (print->nozzletemp != NULL) {
        status->nozzleHeat = true;
        status->nozzleTarget = print->nozzletemp->extruder;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1305", "App: Nozzle heating operation detected");
    }
    if (print->bedtemp != NULL) {
        status->bedHeat = true;
        status->bedTarget = print->bedtemp->heater_bed;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1311", "App: Bed heating operation detected");
    }
    if (print->chambertargettemp != NULL) {
        status->chamberHeat = true;
        status->chamberTarget = print->chambertargettemp->chamber;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1316", "App: Chamber heating operation detected");
    }
    if (print->has_setposition || print->has_autohome) {
        status->axisMove = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1321", "App: Axis movement operation detected");
    }
    if (print->fan != NULL) {
        status->fanControl = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1325", "App: Fan control operation detected");
    }
    if (print->has_lightsw) {
        status->lightControl = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1330", "App: Light operation detected");
    }
    if (print->has_stop && print->stop != 0) {
        status->printControl = 1;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1336", "App: Print stop operation detected");
    }
    if (print->has_pause) {
        if (print->pause != 0) {
            status->printControl = 2;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1342", "App: Print pause operation detected");
        } else {
            status->printControl = 3;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1345", "App: Print resume operation detected");
        }
    }
    if (print->has_powerloss) {
        if (print->powerloss != 0) {
            status->printControl = 4;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1352", "App: Power loss control operation detected");
        } else {
            status->printControl = 5;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1355", "App: Power loss control operation detected");
        }
    }
    if (print->has_print || print->has_opgcodefile) {
        status->startPrint = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1360", "App: Start print operation detected");
    }
    if (print->nozzletemp == NULL && !print->has_clearfaultcode && fields != 0) {
        status->nonNozzleTemp = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1366", "App: Non-nozzletemp operation detected");
    }
    if (!print->has_clearfaultcode) {
        status->nonClearFault = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1378", "App: Non-clear fault code operation detected");
    }
    FaultFilterUnlock();
    logcImpl(1, "Control/FaultCodeFilterManager.c:1382", "UpdateFilterFromAppControl-------------------end");
}

static void UpdateFilterFromWebControl(WebControlPrint *print)
{
    if (print == NULL || !filter.inited) {
        return;
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:1399", "UpdateFilterFromWebControl-------------------start");
    FaultFilterLock();
    bool unknown __attribute__((unused)) = false;
    size_t fields = CountProtobufMessageFields((ProtobufCMessage *)print);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1405", "Web control print message has %d fields", fields);
    if (fields == 0) {
        FaultFilterUnlock();
        return;
    }
    FaultStatus *status = &filter.status;
    status->updateMs = FaultFilterNowMs();
    status->interaction = true;
    if (print->nozzletemp != NULL) {
        status->nozzleHeat = true;
        status->nozzleTarget = print->nozzletemp->extruder;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1421", "Web: Nozzle heating operation detected");
    }
    if (print->bedtemp != NULL) {
        status->bedHeat = true;
        status->bedTarget = print->bedtemp->heater_bed;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1427", "Web: Bed heating operation detected");
    }
    if (print->chambertargettemp != NULL) {
        status->chamberHeat = true;
        status->chamberTarget = print->chambertargettemp->chamber;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1433", "Web: Chamber heating operation detected");
    }
    if (print->has_setposition || print->has_autohome) {
        status->axisMove = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1438", "Web: Axis movement operation detected");
    }
    if (print->fan != NULL) {
        status->fanControl = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1442", "Web: Fan control operation detected");
    }
    if (print->has_lightsw) {
        status->lightControl = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1446", "Web: Light operation detected");
    }
    if (print->has_stop && print->stop != 0) {
        status->printControl = 1;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1452", "Web: Print stop operation detected");
    }
    if (print->has_pause) {
        if (print->pause != 0) {
            status->printControl = 2;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1458", "Web: Print pause operation detected");
        } else {
            status->printControl = 3;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1461", "Web: Print resume operation detected");
        }
    }
    if (print->has_offcontinue) {
        if (print->offcontinue != 0) {
            status->printControl = 4;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1468", "App: Power loss control operation detected");
        } else {
            status->printControl = 5;
            logcImpl(1, "Control/FaultCodeFilterManager.c:1471", "App: Power loss control operation detected");
        }
    }
    if (print->has_print || print->has_opgcodefile) {
        status->startPrint = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1476", "Web: Start print operation detected");
    }
    if (print->nozzletemp == NULL && !print->has_clearfaultcode && fields != 0) {
        status->nonNozzleTemp = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1482", "Web: Non-nozzletemp operation detected");
    }
    if (!print->has_clearfaultcode) {
        status->nonClearFault = true;
        logcImpl(1, "Control/FaultCodeFilterManager.c:1494", "Web: Non-clear fault code operation detected");
    }
    FaultFilterUnlock();
    logcImpl(1, "Control/FaultCodeFilterManager.c:1498", "UpdateFilterFromWebControl-------------------end");
}

int ProcessTriEndMessageForFilter(MsgFrame *msg)
{
    if (msg == NULL || (void *)msg->data == NULL) {
        return -1;
    }
    FaultStatus *status = &filter.status;
    unsigned int code = status->fault.code;
    bool known = false;
    for (unsigned int i = 0; i < 26; i++) {
        if (code == faultRuleDefaults[i].code) {
            known = true;
            break;
        }
    }
    if (filter.signalInited && filter.signalAwaited && known) {
        logcImpl(1, "Control/FaultCodeFilterManager.c:1532",
                 "ProcessTriEndMessageForFilter FaultCode[%d]: waiting for FaultCodeCheck to complete", code);
        int event = filter.checked.wait(&filter.checked, 2000);
        if (event == -1) {
            logcImpl(2, "Control/FaultCodeFilterManager.c:1538",
                     "ProcessTriEndMessageForFilter: timeout waiting for FaultCodeCheck");
        } else {
            logcImpl(1, "Control/FaultCodeFilterManager.c:1540",
                     "ProcessTriEndMessageForFilter: received signal from FaultCodeCheck, event=%d", event);
        }
        filter.signalAwaited = false;
    }
    logcImpl(1, "Control/FaultCodeFilterManager.c:1546", "ProcessTriEndMessageForFilter: origin=%d, len=%d",
             msg->origin, msg->len);
    DisControlPrint *request;
    AppControlPrint *request2;
    WebControlPrint *request3;
    switch (msg->origin) {
    case MSG_ORIGIN_DISPLAY_SERVER:
        request = dis_control_print__unpack(NULL, msg->len, msg->data);
        if (request != NULL) {
            UpdateFilterFromDisControl(request);
            dis_control_print__free_unpacked(request, NULL);
        }
        break;
    case MSG_ORIGIN_APP_SERVER:
        request2 = app_control_print__unpack(NULL, msg->len, msg->data);
        if (request2 != NULL) {
            UpdateFilterFromAppControl(request2);
            app_control_print__free_unpacked(request2, NULL);
        }
        break;
    case MSG_ORIGIN_WEB_SERVER:
        request3 = web_control_print__unpack(NULL, msg->len, msg->data);
        if (request3 != NULL) {
            UpdateFilterFromWebControl(request3);
            web_control_print__free_unpacked(request3, NULL);
        }
        break;
    default:
        FaultFilterOnOtherMessage(msg);
        break;
    }
    if (filter.signalInited) {
        filter.signalAwaited = true;
    }
    return 0;
}

static void FaultFilterLogDebugInfo(void)
{
    FaultStatus status = FaultFilterGetStatus();
    logcImpl(1, "Control/FaultCodeFilterManager.c:1599", "=== 错误码过滤器调试信息 ===");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1600", "*** 系统状态:");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1601", "  机器运行: %s", status.running ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1602", "  打印中: %s", status.printing ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1606", "  当前错误码: %d, value: %s, isProcessed: %d",
             status.fault.code, status.fault.value, status.fault.isProcessed);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1610", "  弹窗错误码: %d, value: %s, isProcessed: %d",
             status.faultPopup.code, status.faultPopup.value, status.faultPopup.isProcessed);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1611", "  清除错误码操作: %s", status.clearFault ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1612", "  打印控制: %d", status.printControl);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1613", "  打印启动: %s", status.startPrint ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1614", "  喷嘴加热: %s (目标: %d°C)", status.nozzleHeat ? "是" : "否",
             status.nozzleTarget);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1615", "  热床加热: %s (目标: %d°C)", status.bedHeat ? "是" : "否",
             status.bedTarget);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1616", "  腔体加热: %s (目标: %d°C)",
             status.chamberHeat ? "是" : "否", status.chamberTarget);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1617", "  轴运动: %s", status.axisMove ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1618", "  风扇操作: %s", status.fanControl ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1619", "  灯光操作: %s", status.lightControl ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1620", "  非喷嘴加热操作: %s", status.nonNozzleTemp ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1621", "  非清除错误码操作: %s", status.nonClearFault ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1622", "  交互操作: %s", status.interaction ? "是" : "否");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1623", "  最后更新时间: %llu ms", status.updateMs);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1625", "*** 过滤统计:");
    logcImpl(1, "Control/FaultCodeFilterManager.c:1626", "  激活规则数: %llu", filter.activeRules);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1627", "  已处理规则数: %llu", filter.processedRules);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1628", "  总检查次数: %llu", filter.totalChecks);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1629", "  转换次数: %llu", filter.conversionTotal);
    logcImpl(1, "Control/FaultCodeFilterManager.c:1630", "=======================");
}

bool FaultCodeFilterManagerGetLastFault(DeviceStateFault *fault)
{
    if (!filter.inited || fault == NULL) {
        return false;
    }
    FaultFilterLock();
    bool known = filter.lastFault.code != 0;
    if (known) {
        memcpy(fault, &filter.lastFault, sizeof(*fault));
        logcImpl(1, "Control/FaultCodeFilterManager.c:1650", "Retrieved last non-zero fault code: %d, isProcessed: %d",
                 fault->code, fault->isProcessed);
    }
    FaultFilterUnlock();
    return known;
}

void FaultCodeFilterManagerSetAutoReset(bool on)
{
    if (!filter.inited) {
        return;
    }
    filter.autoReset = on;
}

bool FaultCodeFilterManagerGetAutoReset(void)
{
    bool on = true;
    if (!filter.inited) {
        return on;
    }
    on = filter.autoReset;
    return on;
}
