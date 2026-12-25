/* The program's start: settings, picture, pages, then the loop that draws; a watch ends the program when the loop stands
 * still. display-server 1.1.8.0's UserMain/ARM_Main.c (0x288d08-0x2896c8), 1:1 reference. GPLv3. */
#include <execinfo.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include "lvgl/lvgl.h"
#include "lv_drivers/display/fbdev.h"
#include "lv_drivers/indev/evdev.h"

#include "custom.h"
#include "FileManager.h"
#include "logc.h"
#include "memCheck.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "ui_Screen_Settings.h"

enum { WIDTH = 480, HEIGHT = 800, MEMORY_CHECK_SECONDS = 60, MEMORY_LIMIT_KB = 153600, STILL_SECONDS = 30 };

static int seenLoops;
static int loops; /* of the drawing loop */
static lv_disp_draw_buf_t drawBuffer;
static lv_color_t pixels1[WIDTH * HEIGHT];
static lv_color_t pixels2[WIDTH * HEIGHT];
static lv_disp_drv_t displayDriver;
static lv_indev_drv_t touchDriver;
static uint64_t startMs;

static void InitDrivers(int direction);
static void EveryMinute(lv_timer_t *timer);

static void DumpBacktrace(int sig)
{
    void *addresses[100];
    unsigned int count;
    count = backtrace(addresses, 100);
    char **symbols = backtrace_symbols(addresses, count);
    logcImpl(3, "UserMain/ARM_Main.c:83", "Received signal %d:\n", sig);
    for (unsigned int i = 0; i < count; i++) {
        logcImpl(3, "UserMain/ARM_Main.c:85", "%s\n", symbols[i]);
    }
    free(symbols);
}

static void blackbox_handler(int sig)
{
    logcImpl(1, "UserMain/ARM_Main.c:97", "Enter blackbox_handler: ");
    logcImpl(1, "UserMain/ARM_Main.c:98", "Got signal name %s, num %d; exiting ...", strsignal(sig), sig);
    if (sig == SIGHUP || sig == SIGPIPE || sig == SIGUSR2 || sig == SIGUSR1) {
        logcImpl(0, "UserMain/ARM_Main.c:102", "ignore signal :%d\r\n", sig);
        return;
    }
    if (sig == SIGABRT || sig == SIGSEGV) {
        DumpBacktrace(sig);
    }
    ServerMessageRelease();
    logcImpl(3, "UserMain/ARM_Main.c:111", "EXIT:!!!\n\n");
    exit(1);
}

static void CatchSignals(void)
{
    signal(SIGBUS, blackbox_handler);
    signal(SIGFPE, blackbox_handler);
    signal(SIGHUP, blackbox_handler);
    signal(SIGILL, blackbox_handler);
    signal(SIGINT, blackbox_handler);
    signal(SIGABRT, blackbox_handler);
    signal(SIGPIPE, blackbox_handler);
    signal(SIGQUIT, blackbox_handler);
    signal(SIGSEGV, blackbox_handler);
    signal(SIGSYS, blackbox_handler);
    signal(SIGTERM, blackbox_handler);
    signal(SIGTRAP, blackbox_handler);
    signal(SIGUSR1, blackbox_handler);
    signal(SIGUSR2, blackbox_handler);
}

/* turned by a quarter against the panel, which stands upright */
static int IsQuarterTurned(SystemConfig config)
{
    switch (config.uiDirection) {
    case LV_DISP_ROT_NONE:
    case LV_DISP_ROT_180:
        return 0;
    case LV_DISP_ROT_90:
    case LV_DISP_ROT_270:
        return 1;
    }
    return 0;
}

static long long NowMs(void)
{
    struct timespec now;
    clock_gettime(CLOCK_TAI, &now);
    long long ms = (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
    return ms;
}

static void *WatchLoop(void *arg)
{
    (void)arg;
    unsigned char still = 0;
    while (1) {
        sleep(1);
        if (seenLoops == loops) {
            still++;
            if (still >= STILL_SECONDS) {
                break;
            }
        } else {
            seenLoops = loops;
            still = 0;
        }
    }
    sleep(1);
    raise(SIGKILL);
    return NULL;
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    CatchSignals();
    FileManagerInit();
    logcSetFileName(FileManagerGetLogPath(), "display-server");
    logcSetLogLevel(0);
    logcSetHeaderPattern("[{YmdHMSF}]-[{l}]-[{t}]-[{s}] ");
    logcSetThreadName("main_thread");
    logcStartPollingThread(1000000000);
    FileManagerMakeWorkDirs();
    ServerMessageInit(NULL);
    WaitForDeviceModel();
    StartDropbear();
    SystemConfig config = GetConfig();
    logcImpl(1, "UserMain/ARM_Main.c:246", "device model = %d", config.model);
    logcImpl(1, "UserMain/ARM_Main.c:247", "ui direction = %d", config.uiDirection);
    logcImpl(1, "UserMain/ARM_Main.c:248", "self test = %d", config.selfTestSw);
    logcImpl(1, "UserMain/ARM_Main.c:249", "z axis direction = %d", config.zDirection);
    lv_init();
    InitDrivers(config.uiDirection);
    UiStart start = {0};
    start.model = config.model;
    start.isQuarterTurned = IsQuarterTurned(config);
    start.firstStart = config.selfTestSw;
    start.zDirection = config.zDirection;
    start.upgradeRemind = config.upgradeRemind;
    start.agreePrivacy = config.agreePrivacy;
    start.serverOption = config.serverLocal;
    CustomInit(start);
    logcImpl(1, "UserMain/ARM_Main.c:268", "UI init finish !!!\n");
    ServerMessageStart();
    pthread_t thread;
    int result = pthread_create(&thread, NULL, WatchLoop, NULL);
    logcImpl(1, "UserMain/ARM_Main.c:274", "----create heart beat pthread res %d", result);
    if (result != 0) {
        logcImpl(3, "UserMain/ARM_Main.c:277", "create heart beat pthread failed!\n");
    }
    MemCheckStart(MEMORY_CHECK_SECONDS, MEMORY_LIMIT_KB, NULL);
    long long last = NowMs();
    while (1) {
        ServerMessageLock();
        lv_tick_inc(NowMs() - last);
        last = NowMs();
        lv_timer_handler();
        ServerMessageUnlock();
        usleep(5000);
        loops++;
    }
}

static void InitDrivers(int direction)
{
    fbdev_init();
    lv_disp_draw_buf_init(&drawBuffer, pixels1, pixels2, WIDTH * HEIGHT);
    lv_disp_drv_init(&displayDriver);
    displayDriver.draw_buf = &drawBuffer;
    displayDriver.flush_cb = fbdev_flush;
    displayDriver.hor_res = WIDTH;
    displayDriver.ver_res = HEIGHT;
    displayDriver.sw_rotate = 1;
    switch (direction) {
    case LV_DISP_ROT_NONE:
        displayDriver.sw_rotate = 0;
        break;
    case LV_DISP_ROT_90:
        displayDriver.rotated = LV_DISP_ROT_90;
        break;
    case LV_DISP_ROT_180:
        displayDriver.rotated = LV_DISP_ROT_180;
        break;
    case LV_DISP_ROT_270:
        displayDriver.rotated = LV_DISP_ROT_270;
        break;
    }
    displayDriver.antialiasing = 1;
    lv_disp_t *display = lv_disp_drv_register(&displayDriver);
    evdev_init();
    lv_indev_drv_init(&touchDriver);
    touchDriver.type = LV_INDEV_TYPE_POINTER;
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wincompatible-pointer-types" /* the driver is older than the library */
    touchDriver.read_cb = evdev_read;
#pragma GCC diagnostic pop
    touchDriver.disp = display;
    lv_indev_drv_register(&touchDriver);
    lv_timer_create(EveryMinute, 60000, NULL);
}

static void EveryMinute(lv_timer_t *timer)
{
    (void)timer;
}

/* LVGL's own example of a clock; nothing calls it. */
uint32_t custom_tick_get(void)
{
    if (startMs == 0) {
        struct timeval start;
        gettimeofday(&start, NULL);
        startMs = (start.tv_sec * 1000000 + start.tv_usec) / 1000;
    }
    struct timeval now;
    gettimeofday(&now, NULL);
    uint64_t nowMs;
    nowMs = (now.tv_sec * 1000000 + now.tv_usec) / 1000;
    uint32_t ms = nowMs - startMs;
    return ms;
}
