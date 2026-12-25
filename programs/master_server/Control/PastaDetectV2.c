/* Spaghetti ("pasta") detection by the camera AI: master-server 1.1.8.0's Control/PastaDetectV2.c (0x50224-0x51e4c;
 * 1.1.7.0 0x4f44c-0x51074), 1:1 reference in stock's function order. GPLv3. */
#include "PastaDetectV2.h"

#include <pthread.h>
#include <stddef.h>
#include <string.h>

#include "AiMode.h"
#include "logc.h"

#define PASTA_STEP1_INTERVAL_MS 20000
#define PASTA_REVIEW_INTERVAL_MS 5000
#define PASTA_QUIET_PERIOD_MS 1200000

typedef struct {
    bool inited;
    pthread_mutex_t lock;
    int state;
    int quietReview;
    PastaDetectV2Conditions conditions;
    PastaDetectV2Thresholds thresholds;
    uint64_t lastMs;
    uint64_t quietStartMs;
    int consecutive;
    bool pending;
    bool faultRaised;
    bool paused;
} PastaDetectV2State;

static PastaDetectV2State pasta;

static PastaDetectV2Action PastaDetectV2ActionMake(int code, float threshold, int hits, bool flag)
{
    PastaDetectV2Action action;

    action.code = code;
    action.threshold = threshold;
    action.hits = hits;
    action.flag = flag;
    return action;
}

static void PastaDetectV2ClearState(PastaDetectV2State *s)
{
    s->state = PASTA_IDLE;
    s->quietReview = 0;
    s->lastMs = 0;
    s->quietStartMs = 0;
    s->consecutive = 0;
    s->pending = false;
    s->faultRaised = false;
    s->paused = false;
}

static bool PastaDetectV2SessionValid(const PastaDetectV2State *s)
{
    return s->conditions.modeOn && s->conditions.camera && s->conditions.progress && s->conditions.selfTestDone &&
           s->conditions.switchOn;
}

static bool PastaDetectV2Working(const PastaDetectV2State *s)
{
    return PastaDetectV2SessionValid(s) && s->conditions.printing;
}

static float PastaDetectV2ReviewThreshold(const PastaDetectV2State *s)
{
    if (s->consecutive < 2)
        return s->thresholds.review;
    return s->thresholds.confirm;
}

static void PastaDetectV2EnterStep1(PastaDetectV2State *s, uint64_t nowMs)
{
    s->state = PASTA_REGULAR_MONITORING;
    s->consecutive = 0;
    s->pending = false;
    s->lastMs = nowMs;
}

/* Stock carries it with no caller. */
static __attribute__((unused)) void PastaDetectV2EnterQuiet(PastaDetectV2State *s, uint64_t nowMs)
{
    s->state = PASTA_QUIET_PERIOD;
    s->quietReview = 0;
    s->consecutive = 0;
    s->pending = false;
    s->lastMs = nowMs;
}

static PastaDetectV2Action PastaDetectV2StartDetection(PastaDetectV2State *s, uint64_t nowMs, float threshold)
{
    uint64_t elapsed = 0;

    if (s->lastMs != 0 && nowMs >= s->lastMs)
        elapsed = nowMs - s->lastMs;
    s->pending = true;
    s->lastMs = nowMs;
    if (s->state == PASTA_REGULAR_MONITORING)
        logcImpl(1, "Control/PastaDetectV2.c:171",
                 "pasta detect v2 | Step1常规监控 | 发起检测 | threshold=%.2f elapsed_ms=%llu", threshold, elapsed);
    else if (s->state == PASTA_HIGH_FREQUENCY_REVIEW)
        logcImpl(1, "Control/PastaDetectV2.c:176",
                 "pasta detect v2 | Step2高频复判 | 发起检测 | threshold=%.2f consecutive=%d elapsed_ms=%llu",
                 threshold, s->consecutive, elapsed);
    else if (s->state == PASTA_RESUME_EXTRA_CHECK)
        logcImpl(1, "Control/PastaDetectV2.c:180",
                 "pasta detect v2 | Step6继续打印 | 发起额外检测 | threshold=%.2f elapsed_ms=%llu", threshold, elapsed);
    else if (s->state == PASTA_QUIET_PERIOD)
        logcImpl(1, "Control/PastaDetectV2.c:186",
                 "pasta detect v2 | 20min免打扰 | 继续检测不报警 | phase=%d threshold=%.2f consecutive=%d "
                 "elapsed_ms=%llu",
                 s->quietReview, threshold, s->consecutive, elapsed);
    return PastaDetectV2ActionMake(PASTA_ACTION_DETECT, threshold, 0, false);
}

static PastaDetectV2Action PastaDetectV2OnStep1Result(PastaDetectV2State *s, const PastaDetectV2Result *r)
{
    if (!r->valid)
        return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, 0, false);
    if (!r->hit) {
        logcImpl(1, "Control/PastaDetectV2.c:206",
                 "pasta detect v2 | Step1常规监控 | 未命中 | 继续Step1 | thresholdUsed=%.2f hitCount=%d "
                 "maxRawProb=%.3f rawResultCount=%d",
                 r->threshold, r->hitCount, r->maxProb, r->rawCount);
        s->consecutive = 0;
        if (s->faultRaised) {
            s->faultRaised = false;
            return PastaDetectV2ActionMake(PASTA_ACTION_CLEAR_FAULT, r->threshold, 0, false);
        }
        return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, 0, false);
    }
    s->consecutive = 1;
    s->state = PASTA_HIGH_FREQUENCY_REVIEW;
    logcImpl(1, "Control/PastaDetectV2.c:220",
             "pasta detect v2 | Step1常规监控 | 命中 | 进入Step2 | thresholdUsed=%.2f hitCount=%d maxRawProb=%.3f "
             "rawResultCount=%d",
             r->threshold, r->hitCount, r->maxProb, r->rawCount);
    return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, r->hitCount, r->flag);
}

static PastaDetectV2Action PastaDetectV2OnStep2Result(PastaDetectV2State *s, const PastaDetectV2Result *r)
{
    if (!r->valid || !r->hit) {
        logcImpl(1, "Control/PastaDetectV2.c:238",
                 "pasta detect v2 | Step2高频复判 | 未命中 | 回到Step1 | thresholdUsed=%.2f hitCount=%d "
                 "maxRawProb=%.3f rawResultCount=%d",
                 r->threshold, r->hitCount, r->maxProb, r->rawCount);
        PastaDetectV2EnterStep1(s, s->lastMs);
        return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, 0, false);
    }
    s->consecutive++;
    if (s->consecutive < 3) {
        logcImpl(1, "Control/PastaDetectV2.c:249",
                 "pasta detect v2 | Step2高频复判 | 命中 | 保持Step2 | thresholdUsed=%.2f hitCount=%d "
                 "maxRawProb=%.3f rawResultCount=%d consecutive=%d",
                 r->threshold, r->hitCount, r->maxProb, r->rawCount, s->consecutive);
        return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, r->hitCount, r->flag);
    }
    if (!PastaDetectV2AdapterCanAlarm()) {
        logcImpl(1, "Control/PastaDetectV2.c:256",
                 "pasta detect v2 | Step2高频复判 | 打印已结束 | 放弃故障确认 | thresholdUsed=%.2f hitCount=%d "
                 "maxRawProb=%.3f",
                 r->threshold, r->hitCount, r->maxProb);
        PastaDetectV2ClearState(s);
        return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, 0, false);
    }
    s->state = PASTA_FAULT_RAISED;
    s->consecutive = 0;
    s->faultRaised = true;
    logcImpl(2, "Control/PastaDetectV2.c:267",
             "pasta detect v2 | Step2高频复判 | 连续三次命中 | 进入Step3暂停 | thresholdUsed=%.2f hitCount=%d "
             "maxRawProb=%.3f rawResultCount=%d",
             r->threshold, r->hitCount, r->maxProb, r->rawCount);
    return PastaDetectV2ActionMake(PASTA_ACTION_FAULT, r->threshold, r->hitCount, r->flag);
}

static PastaDetectV2Action PastaDetectV2OnQuietResult(PastaDetectV2State *s, const PastaDetectV2Result *r)
{
    if (!r->valid)
        return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, 0, false);
    if (s->quietReview == 0) {
        if (!r->hit) {
            s->consecutive = 0;
            return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, 0, false);
        }
        s->consecutive = 1;
        s->quietReview = 1;
        return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, r->hitCount, r->flag);
    }
    if (!r->hit) {
        s->quietReview = 0;
        s->consecutive = 0;
        return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, 0, false);
    }
    s->consecutive++;
    if (s->consecutive > 2) {
        s->quietReview = 0;
        s->consecutive = 0;
    }
    return PastaDetectV2ActionMake(PASTA_ACTION_NONE, r->threshold, r->hitCount, r->flag);
}

void PastaDetectV2Init(void)
{
    PastaDetectV2State *s = &pasta;

    if (s->inited)
        return;
    memset(s, 0, sizeof(*s));
    pthread_mutex_init(&s->lock, NULL);
    s->thresholds.level = 0;
    s->thresholds.step1 = 0.6f;
    s->thresholds.review = 0.6f;
    s->thresholds.confirm = 0.7f;
    s->inited = true;
}

void PastaDetectV2Reset(void)
{
    PastaDetectV2State *s = &pasta;

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    PastaDetectV2ClearState(s);
    pthread_mutex_unlock(&s->lock);
}

void PastaDetectV2Deinit(void)
{
    PastaDetectV2State *s = &pasta;

    if (!s->inited)
        return;
    pthread_mutex_lock(&s->lock);
    PastaDetectV2ClearState(s);
    s->inited = false;
    pthread_mutex_unlock(&s->lock);
    pthread_mutex_destroy(&s->lock);
}

void PastaDetectV2SetConditions(const PastaDetectV2Conditions *conditions)
{
    PastaDetectV2State *s = &pasta;

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    if (conditions != NULL)
        s->conditions = *conditions;
    pthread_mutex_unlock(&s->lock);
}

void PastaDetectV2SetThresholds(const PastaDetectV2Thresholds *thresholds)
{
    PastaDetectV2State *s = &pasta;

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    if (thresholds != NULL)
        s->thresholds = *thresholds;
    pthread_mutex_unlock(&s->lock);
}

void PastaDetectV2SetPaused(void)
{
    PastaDetectV2State *s = &pasta;

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    s->paused = true;
    pthread_mutex_unlock(&s->lock);
}

bool PastaDetectV2GetPaused(void)
{
    PastaDetectV2State *s = &pasta;
    bool paused = false;

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    paused = s->paused;
    pthread_mutex_unlock(&s->lock);
    return paused;
}

PastaDetectV2Action PastaDetectV2Tick(uint64_t nowMs)
{
    PastaDetectV2State *s = &pasta;
    PastaDetectV2Action action = PastaDetectV2ActionMake(PASTA_ACTION_NONE, 0.0f, 0, false);
    bool valid;
    bool working;

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    valid = PastaDetectV2SessionValid(s);
    working = PastaDetectV2Working(s);
    if (!valid) {
        if (s->state != PASTA_IDLE)
            logcImpl(1, "Control/PastaDetectV2.c:437", "pasta detect v2 | 会话失效 | 状态复位 | state=%s",
                     PastaDetectV2StateName(s->state));
        if (s->faultRaised)
            action = PastaDetectV2ActionMake(PASTA_ACTION_CLEAR_FAULT, 0.0f, 0, false);
        PastaDetectV2ClearState(s);
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (!working && s->state == PASTA_QUIET_PERIOD) {
        if (nowMs - s->quietStartMs >= PASTA_QUIET_PERIOD_MS) {
            PastaDetectV2EnterStep1(s, nowMs);
            logcImpl(1, "Control/PastaDetectV2.c:448", "pasta detect v2 | 20min免打扰 | 到期 | 回到Step1");
            action = PastaDetectV2ActionMake(PASTA_ACTION_STEP1, 0.0f, 0, false);
        }
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (!working && s->state != PASTA_FAULT_RAISED && s->state != PASTA_RESUME_EXTRA_CHECK) {
        if (s->state != PASTA_IDLE)
            logcImpl(1, "Control/PastaDetectV2.c:459", "pasta detect v2 | 非工作态 | 状态复位 | state=%s",
                     PastaDetectV2StateName(s->state));
        if (s->faultRaised)
            action = PastaDetectV2ActionMake(PASTA_ACTION_CLEAR_FAULT, 0.0f, 0, false);
        PastaDetectV2ClearState(s);
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (s->state == PASTA_IDLE) {
        s->state = PASTA_REGULAR_MONITORING;
        s->lastMs = nowMs;
        logcImpl(1, "Control/PastaDetectV2.c:471", "pasta detect v2 | 打印开始 | 进入Step1");
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (s->state == PASTA_FAULT_RAISED) {
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (s->pending) {
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (s->state == PASTA_RESUME_EXTRA_CHECK) {
        if (s->conditions.aiIdle)
            action = PastaDetectV2StartDetection(s, nowMs, s->thresholds.step1);
        else
            logcImpl(1, "Control/PastaDetectV2.c:491", "pasta detect v2 | Step6继续打印 | 延后额外检测 | reason=AI任务忙");
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (s->state == PASTA_QUIET_PERIOD) {
        if (nowMs - s->quietStartMs >= PASTA_QUIET_PERIOD_MS) {
            PastaDetectV2EnterStep1(s, nowMs);
            logcImpl(1, "Control/PastaDetectV2.c:501", "pasta detect v2 | 20min免打扰 | 到期 | 回到Step1");
            action = PastaDetectV2ActionMake(PASTA_ACTION_STEP1, 0.0f, 0, false);
            pthread_mutex_unlock(&s->lock);
            return action;
        }
        if (s->quietReview == 0) {
            if (s->conditions.aiIdle && nowMs - s->lastMs >= PASTA_STEP1_INTERVAL_MS)
                action = PastaDetectV2StartDetection(s, nowMs, s->thresholds.step1);
        } else if (s->conditions.aiIdle && nowMs - s->lastMs >= PASTA_REVIEW_INTERVAL_MS) {
            action = PastaDetectV2StartDetection(s, nowMs, PastaDetectV2ReviewThreshold(s));
        }
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (s->state == PASTA_REGULAR_MONITORING) {
        if (s->conditions.aiIdle && nowMs - s->lastMs >= PASTA_STEP1_INTERVAL_MS)
            action = PastaDetectV2StartDetection(s, nowMs, s->thresholds.step1);
        pthread_mutex_unlock(&s->lock);
        return action;
    }
    if (s->conditions.aiIdle && nowMs - s->lastMs >= PASTA_REVIEW_INTERVAL_MS)
        action = PastaDetectV2StartDetection(s, nowMs, PastaDetectV2ReviewThreshold(s));
    pthread_mutex_unlock(&s->lock);
    return action;
}

PastaDetectV2Action PastaDetectV2OnResult(const PastaDetectV2Result *result, uint64_t nowMs)
{
    PastaDetectV2State *s = &pasta;
    PastaDetectV2Action action = PastaDetectV2ActionMake(PASTA_ACTION_NONE, 0.0f, 0, false);

    if (!s->inited)
        PastaDetectV2Init();
    if (result == NULL)
        return action;
    pthread_mutex_lock(&s->lock);
    s->pending = false;
    switch (s->state) {
    case PASTA_REGULAR_MONITORING:
        action = PastaDetectV2OnStep1Result(s, result);
        break;
    case PASTA_HIGH_FREQUENCY_REVIEW:
        action = PastaDetectV2OnStep2Result(s, result);
        break;
    case PASTA_RESUME_EXTRA_CHECK:
        if (result->valid && result->hit) {
            s->state = PASTA_QUIET_PERIOD;
            s->quietReview = 0;
            s->quietStartMs = nowMs;
            s->consecutive = 0;
            s->lastMs = nowMs;
            logcImpl(1, "Control/PastaDetectV2.c:576",
                     "pasta detect v2 | Step6继续打印 | 命中 | 进入20min免打扰 | thresholdUsed=%.2f hitCount=%d "
                     "maxRawProb=%.3f rawResultCount=%d",
                     result->threshold, result->hitCount, result->maxProb, result->rawCount);
            action = PastaDetectV2ActionMake(PASTA_ACTION_QUIET, result->threshold, result->hitCount, result->flag);
        } else {
            logcImpl(1, "Control/PastaDetectV2.c:583",
                     "pasta detect v2 | Step6继续打印 | 未命中 | 回到Step1 | thresholdUsed=%.2f hitCount=%d "
                     "maxRawProb=%.3f rawResultCount=%d",
                     result->threshold, result->hitCount, result->maxProb, result->rawCount);
            PastaDetectV2EnterStep1(s, nowMs);
            action = PastaDetectV2ActionMake(PASTA_ACTION_STEP1, result->threshold, 0, false);
        }
        break;
    case PASTA_QUIET_PERIOD:
        action = PastaDetectV2OnQuietResult(s, result);
        break;
    default:
        break;
    }
    pthread_mutex_unlock(&s->lock);
    return action;
}

PastaDetectV2Action PastaDetectV2OnResume(uint64_t nowMs)
{
    PastaDetectV2State *s = &pasta;
    PastaDetectV2Action action = PastaDetectV2ActionMake(PASTA_ACTION_NONE, 0.0f, 0, false);

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    if (s->state == PASTA_FAULT_RAISED && s->paused) {
        s->paused = false;
        s->state = PASTA_RESUME_EXTRA_CHECK;
        s->consecutive = 0;
        s->pending = false;
        s->lastMs = nowMs;
        logcImpl(1, "Control/PastaDetectV2.c:620", "pasta detect v2 | 恢复打印事件 | 进入Step6");
        if (s->conditions.aiIdle)
            action = PastaDetectV2StartDetection(s, nowMs, s->thresholds.step1);
        else
            logcImpl(1, "Control/PastaDetectV2.c:624", "pasta detect v2 | Step6继续打印 | 等待额外检测 | reason=AI任务忙");
    } else {
        logcImpl(1, "Control/PastaDetectV2.c:629", "pasta detect v2 | 恢复打印事件 | 忽略 | state=%s armed=%d",
                 PastaDetectV2StateName(s->state), s->paused);
    }
    pthread_mutex_unlock(&s->lock);
    return action;
}

PastaDetectV2Action PastaDetectV2PrintEnd(void)
{
    PastaDetectV2State *s = &pasta;
    PastaDetectV2Action action = PastaDetectV2ActionMake(PASTA_ACTION_NONE, 0.0f, 0, false);

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    if (s->faultRaised)
        action = PastaDetectV2ActionMake(PASTA_ACTION_CLEAR_FAULT, 0.0f, 0, false);
    PastaDetectV2ClearState(s);
    pthread_mutex_unlock(&s->lock);
    return action;
}

PastaDetectV2Action PastaDetectV2Stop(void)
{
    return PastaDetectV2PrintEnd();
}

int PastaDetectV2GetState(void)
{
    PastaDetectV2State *s = &pasta;
    int state = PASTA_IDLE;

    if (!s->inited)
        PastaDetectV2Init();
    pthread_mutex_lock(&s->lock);
    state = s->state;
    pthread_mutex_unlock(&s->lock);
    return state;
}

const char *PastaDetectV2StateName(int state)
{
    switch (state) {
    case PASTA_IDLE:
        return "Idle";
    case PASTA_REGULAR_MONITORING:
        return "RegularMonitoring";
    case PASTA_HIGH_FREQUENCY_REVIEW:
        return "HighFrequencyReview";
    case PASTA_FAULT_RAISED:
        return "FaultRaised";
    case PASTA_RESUME_EXTRA_CHECK:
        return "ResumeExtraCheck";
    case PASTA_QUIET_PERIOD:
        return "QuietPeriod";
    default:
        return "Unknown";
    }
}
