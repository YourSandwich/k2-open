/* Empty-print detection for CFS prints: master-server's Control/EmptyPrintDetect.c, 1:1 reference. GPLv3. */
#define _GNU_SOURCE
#include "EmptyPrintDetect.h"

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "AiMode.h"
#include "AppPrint.h"
#include "Main.h"
#include "MasterServer.pb-c.h"
#include "MaterialDetect.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ShareState.h"
#include "logc.h"

static int boxId = -1;
static bool enable = 1;

struct {
    bool reported;
    int e;
    int x;
    int y;
    int xyMove;
    bool eChange;
    double mileage;
    int times;
    int eDistance;
    char useUp;
    pthread_t thread;
    bool running;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
} epd;

_Static_assert(offsetof(__typeof__(epd), mileage) == 0x18, "stock offset");
_Static_assert(offsetof(__typeof__(epd), running) == 0x30, "stock offset");
_Static_assert(offsetof(__typeof__(epd), cond) == 0x50, "stock offset");
_Static_assert(sizeof(epd) == 0x80, "stock size");

void EmptyPrintDetectSet(bool value)
{
    if (value == enable)
        return;
    logcImpl(1, "Control/EmptyPrintDetect.c:48", "EmptyPrintDetect set: %d,old:%d", value, enable);
    enable = value;
}

void EmptyPrintDetectReset(void)
{
    epd.reported = 0;
    epd.times = 0;
    epd.eDistance = 0;
}

static void EmptyPrintDetectPrintState(void)
{
    logcImpl(1, "Control/EmptyPrintDetect.c:61",
             "EmptyPrintDetect boxId: %d ,isemptyprint: %d ,echange: %d,times: %d ,edistancen: %d ,xymove: %d ,klipper: %d",
             boxId, epd.reported, epd.eChange, epd.times, epd.eDistance, epd.xyMove,
             ShareStateGetDeviceState().klipperReady);
}

static void EmptyPrintDetectWake(void)
{
    pthread_mutex_lock(&epd.mutex);
    pthread_cond_signal(&epd.cond);
    pthread_mutex_unlock(&epd.mutex);
}

static void EmptyPrintDetectWait(int seconds)
{
    struct timespec now;
    struct timespec deadline;

    clock_gettime(CLOCK_MONOTONIC, &now);
    deadline.tv_sec = now.tv_sec + seconds;
    deadline.tv_nsec = now.tv_nsec;
    pthread_mutex_lock(&epd.mutex);
    pthread_cond_timedwait(&epd.cond, &epd.mutex, &deadline);
    pthread_mutex_unlock(&epd.mutex);
}

static void *EmptyPrintDetectThread(void *arg)
{
    size_t size;
    unsigned int len;
    int lastE = 0;

    (void)arg;
    pthread_setname_np(pthread_self(), "EmptyPrint");
    while (epd.running) {
        EmptyPrintDetectWait(6);
        if (!MaterialDetectGetBoxEnable() || boxId == -1 || epd.useUp)
            continue;
        if (epd.eChange && boxId > 0) {
            epd.eDistance += abs(lastE - epd.e);
            if (epd.times > 5 && epd.eDistance > 60000 && !epd.reported) {
                AppPrintSetFault(528, "cfs empty print", 0, 0);
                epd.reported = 1;
                if (AppPrintGetDevState() == 1) {
                    GcodeCmd cmd = GCODE_CMD__INIT;
                    unsigned char packed[0x2000] = {0};
                    MsgFrame frame;

                    len = gcode_cmd__pack(&cmd, packed);
                    memset(&frame, 0, sizeof(frame));
                    frame.mtype = 1;
                    frame.origin = MSG_ORIGIN_CONTROLLER;
                    frame.cmd = 6006;
                    frame.len = len;
                    memcpy(frame.data, packed, len > 0x1fff ? 0x2000 : len);
                    size = len + 0x10;
                    MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
                }
            }
            if (epd.times == 0)
                epd.eDistance = 0;
            if (ShareStateGetDeviceState().klipperReady == 1)
                epd.times++;
        }
        if (lastE != epd.e) {
            lastE = epd.e;
            epd.eChange = 1;
        } else {
            epd.eChange = 0;
            epd.times = 0;
        }
        EmptyPrintDetectPrintState();
    }
    return 0;
}

void EmptyPrintDetectStart(void)
{
    pthread_condattr_t attr;
    int ret;

    if (!enable)
        return;
    if (epd.running)
        return;
    memset(&epd, 0, sizeof(epd));
    epd.running = 1;
    /* No pthread_condattr_init, as stock (notes/issues/master_server.md, EmptyPrintDetect.c). */
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&epd.cond, &attr);
    pthread_condattr_destroy(&attr);
    pthread_mutex_init(&epd.mutex, NULL);
    ret = pthread_create(&epd.thread, NULL, EmptyPrintDetectThread, NULL);
    if (ret != 0)
        logcImpl(3, "Control/EmptyPrintDetect.c:154", "EmptyPrintDetect pthread error!\n");
}

void EmptyPrintDetectStop(void)
{
    if (!epd.running)
        return;
    epd.running = 0;
    EmptyPrintDetectWake();
    pthread_join(epd.thread, NULL);
    pthread_mutex_destroy(&epd.mutex);
    pthread_cond_destroy(&epd.cond);
    memset(&epd, 0, sizeof(epd));
}

void EmptyPrintDetectSetPos(int e, int x, int y)
{
    if (!epd.running)
        return;
    epd.e = e;
    if (x == epd.x && y == epd.y) {
        epd.xyMove++;
        if (epd.xyMove > 2)
            epd.times = 0;
    } else {
        epd.x = x;
        epd.y = y;
        epd.xyMove = 0;
    }
}

void EmptyPrintDetectSetMileage(int id, double mileage)
{
    logcImpl(1, "Control/EmptyPrintDetect.c:192", "EmptyPrintDetect SetMileage bid: %d val:%lf\n", id, mileage);
    if (!epd.running)
        return;
    if (!epd.eChange)
        return;
    if (id != boxId)
        return;
    if (mileage != epd.mileage)
        epd.times = 0;
    epd.mileage = mileage;
}

void EmptyPrintDetectSetBoxId(int id)
{
    if (id != boxId) {
        logcImpl(1, "Control/EmptyPrintDetect.c:209", "EmptyPrintDetect SetBoxId id: %d oldid:%d\n", id, boxId);
        epd.times = 0;
        epd.mileage = 0;
        boxId = id;
    }
}

void EmptyPrintDetectSetUseUp(char useUp)
{
    logcImpl(1, "Control/EmptyPrintDetect.c:218", "EmptyPrintDetect SetUseUp boxId: %d, useUp:%d\n", boxId,
             useUp);
    epd.useUp = useUp;
    if (useUp)
        epd.times = 0;
}

int EmptyPrintDetectGetBoxId(void)
{
    return boxId;
}

bool EmptyPrintDetectIsReported(void)
{
    return epd.reported;
}
