/* Spaghetti ("pasta") detection by the camera AI: master-server 1.1.8.0's Control/PastaDetectV2.c, 1:1 reference. It
 * decides, AppPrint.c acts on the returned action. Names are ours (stock is stripped). GPLv3. */
#ifndef PASTADETECTV2_H
#define PASTADETECTV2_H

#include <stdbool.h>
#include <stdint.h>

enum {
    PASTA_IDLE,
    PASTA_REGULAR_MONITORING,
    PASTA_HIGH_FREQUENCY_REVIEW,
    PASTA_FAULT_RAISED,
    PASTA_RESUME_EXTRA_CHECK,
    PASTA_QUIET_PERIOD,
};

enum {
    PASTA_ACTION_NONE,
    PASTA_ACTION_DETECT,
    PASTA_ACTION_FAULT,
    PASTA_ACTION_CLEAR_FAULT,
    PASTA_ACTION_QUIET,
    PASTA_ACTION_STEP1,
};

/* AppPrint's gate, filled by PastaDetectV2Adapter.c on every tick. */
typedef struct {
    bool modeOn;
    bool printing;
    bool camera;
    bool progress;
    bool selfTestDone;
    bool switchOn;
    bool aiIdle;
} PastaDetectV2Conditions;

typedef struct {
    int level;
    float step1;
    float review;
    float confirm;
} PastaDetectV2Thresholds;

/* One AI detection; flag passes through to the action unread. */
typedef struct {
    bool valid;
    bool hit;
    int hitCount;
    int rawCount;
    float threshold;
    float maxProb;
    bool flag;
    char unused15[0x218 - 0x15]; /* cleared, never used */
} PastaDetectV2Result;

typedef struct {
    int code;
    float threshold;
    int hits;
    bool flag;
} PastaDetectV2Action;

void PastaDetectV2Init(void);
void PastaDetectV2Reset(void);
void PastaDetectV2Deinit(void);
void PastaDetectV2SetConditions(const PastaDetectV2Conditions *conditions);
void PastaDetectV2SetThresholds(const PastaDetectV2Thresholds *thresholds);
void PastaDetectV2SetPaused(void);
bool PastaDetectV2GetPaused(void);
PastaDetectV2Action PastaDetectV2Tick(uint64_t nowMs);
PastaDetectV2Action PastaDetectV2OnResult(const PastaDetectV2Result *result, uint64_t nowMs);
PastaDetectV2Action PastaDetectV2OnResume(uint64_t nowMs);
PastaDetectV2Action PastaDetectV2PrintEnd(void);
PastaDetectV2Action PastaDetectV2Stop(void);
int PastaDetectV2GetState(void);
const char *PastaDetectV2StateName(int state);

/* PastaDetectV2Adapter.c: true when AppPrint's mode, print state, camera, progress and self test fit. */
bool PastaDetectV2AdapterCanAlarm(void);

#endif
