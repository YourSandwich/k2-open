/* Usage record key522: once a day, while the printer does nothing, how much was printed that day and how long it has
 * run in all. The last report's day and the running time are kept in heartbeat_state.json. Names are ours where no log
 * text gives them. GPLv3. */
#include <json-c/json.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysinfo.h>
#include <time.h>
#include <unistd.h>

#include "AiMode.h"
#include "AppPrint.h"
#include "DataTracking.h"
#include "DataTrackingCfs.h"
#include "DataTrackingKeys.h"
#include "FileManager.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "logc.h"

static void StatePath(char *path, size_t size)
{
    const char *folder = FileManagerGetGuiConfigPath();
    if (folder == NULL || *folder == '\0')
        folder = "/tmp";
    snprintf(path, size, "%s/%s", folder, "heartbeat_state.json");
}

static void Today(char *date, size_t size)
{
    time_t now = time(NULL);
    struct tm day;
    localtime_r(&now, &day);
    strftime(date, size, "%Y-%m-%d", &day);
}

static bool IsDate(const char *date)
{
    if (date == NULL || *date == '\0')
        return false;
    int year = 0;
    int month = 0;
    int day = 0;
    if (sscanf(date, "%d-%d-%d", &year, &month, &day) != 3)
        return false;
    if (year < 2024)
        return false;
    if (month < 1 || month > 12 || day < 1 || day > 31)
        return false;
    return true;
}

static void DateOf(time_t when, char *date, size_t size)
{
    struct tm day;
    localtime_r(&when, &day);
    strftime(date, size, "%Y-%m-%d", &day);
}

static long Uptime(void)
{
    struct sysinfo info;
    if (sysinfo(&info) != 0)
        return 0;
    return info.uptime;
}

static bool IsPrintState(int state)
{
    switch (state) {
    case 1:
    case 2:
    case 10:
    case 11:
    case 12:
    case 13:
    case 30:
        return true;
    default:
        return false;
    }
}

static bool IsPrinting(void)
{
    DeviceState state = ShareStateGetDeviceState();
    if (state.deviceStatus == 1)
        return true;
    if (IsPrintState(state.printState))
        return true;
    if (IsPrintState(AppPrintGetDevState()))
        return true;
    return false;
}

static void LoadState(char *date, size_t size, long long *runtimeMs, long *uptime)
{
    if (date != NULL && size != 0)
        *date = '\0';
    if (runtimeMs != NULL)
        *runtimeMs = 0;
    if (uptime != NULL)
        *uptime = 0;
    char path[512];
    StatePath(path, sizeof(path));
    struct json_object *state = json_object_from_file(path);
    if (state == NULL)
        return;
    struct json_object *lastReportDate = json_object_object_get(state, "last_report_date");
    if (lastReportDate != NULL && date != NULL && size != 0) {
        const char *text = json_object_get_string(lastReportDate);
        if (text != NULL)
            snprintf(date, size, "%s", text);
    }
    struct json_object *totalRuntimeMs = json_object_object_get(state, "total_runtime_ms");
    if (totalRuntimeMs != NULL && runtimeMs != NULL)
        *runtimeMs = json_object_get_int64(totalRuntimeMs);
    struct json_object *lastUptimeSec = json_object_object_get(state, "last_uptime_sec");
    if (lastUptimeSec != NULL && uptime != NULL)
        *uptime = (long)json_object_get_int64(lastUptimeSec);
    json_object_put(state);
}

static void SaveState(const char *date, long long runtimeMs, long uptime)
{
    char path[512];
    StatePath(path, sizeof(path));
    struct json_object *state = json_object_new_object();
    if (state == NULL)
        return;
    if (date != NULL && *date != '\0')
        json_object_object_add(state, "last_report_date", json_object_new_string(date));
    json_object_object_add(state, "total_runtime_ms", json_object_new_int64(runtimeMs));
    json_object_object_add(state, "last_uptime_sec", json_object_new_int64(uptime));
    if (json_object_to_file_ext(path, state, JSON_C_TO_STRING_PRETTY) < 0)
        logcImpl(2, "Control/DataTrackingHeartbeat.c:151", "DataTrackingHeartbeat save state fail path=%s", path);
    json_object_put(state);
}

static long long AddRuntime(long long runtimeMs, long lastUptime, long uptime)
{
    long seconds = 0;
    if (uptime > 0) {
        if (lastUptime > 0 && uptime >= lastUptime)
            seconds = uptime - lastUptime;
        else
            seconds = uptime; /* started again since the last report */
    }
    if (seconds < 0)
        seconds = 0;
    if (runtimeMs < 0)
        runtimeMs = 0;
    return runtimeMs + (long long)seconds * 1000;
}

/* The prints of one day in the history, and the newest print whatever its day. */
static void ReadHistory(const char *date, int *count, long long *durationMs, long long *lastStartMs, char *printId,
                        size_t size)
{
    if (count != NULL)
        *count = 0;
    if (durationMs != NULL)
        *durationMs = 0;
    if (lastStartMs != NULL)
        *lastStartMs = 0;
    if (printId != NULL && size != 0)
        *printId = '\0';
    const char *path = FileManagerGetPrintHistoryRecordPath();
    if (path == NULL || access(path, F_OK) != 0)
        return;
    struct json_object *history = json_object_from_file(path);
    if (history == NULL)
        return;
    struct json_object *list = json_object_object_get(history, "list");
    if (list == NULL || !json_object_is_type(list, json_type_array)) {
        json_object_put(history);
        return;
    }
    size_t prints = json_object_array_length(list);
    SystemConfig config = SaveFileGetSystemConfig();
    for (size_t i = 0; i < prints; i++) {
        struct json_object *item = json_object_array_get_idx(list, i);
        if (item == NULL)
            continue;
        struct json_object *startTime = json_object_object_get(item, "starttime");
        if (startTime == NULL)
            continue;
        time_t start = (time_t)json_object_get_int64(startTime);
        if (start <= 0)
            continue;
        if (i == 0) {
            if (lastStartMs != NULL)
                *lastStartMs = (long long)start * 1000;
            if (printId != NULL && size != 0)
                snprintf(printId, size, "%s_%ld", config.dn[0] != '\0' ? config.dn : "unknown", start);
        }
        char startDate[16] = {0};
        DateOf(start, startDate, sizeof(startDate));
        if (date != NULL && strcmp(startDate, date) != 0)
            continue;
        if (count != NULL)
            (*count)++;
        struct json_object *usageTime = json_object_object_get(item, "usagetime");
        if (usageTime != NULL && durationMs != NULL) {
            long long seconds = json_object_get_int64(usageTime);
            if (seconds > 0)
                *durationMs += seconds * 1000;
        }
    }
    json_object_put(history);
}

static int IsCfsConnected(void)
{
    if (DataTrackingCfsIsConnected())
        return 1;
    UpdataPara para = ShareStateGetUpdataPara();
    for (int i = 0; i < 4; i++) {
        if (strcmp(para.materialBox[i].state, "connect") == 0)
            return 1;
    }
    return 0;
}

void DataTrackingHeartbeatTick(void)
{
    if (IsPrinting())
        return;
    char today[16] = {0};
    Today(today, sizeof(today));
    if (!IsDate(today))
        return;
    char lastDate[16] = {0};
    long long runtimeMs = 0;
    long lastUptime = 0;
    LoadState(lastDate, sizeof(lastDate), &runtimeMs, &lastUptime);
    if (lastDate[0] != '\0' && strcmp(lastDate, today) == 0)
        return;
    if (IsDate(lastDate) && strcmp(today, lastDate) < 0)
        return;
    int count = 0;
    long long durationMs = 0;
    long long lastStartMs = 0;
    char lastPrintId[128] = {0};
    ReadHistory(today, &count, &durationMs, &lastStartMs, lastPrintId, sizeof(lastPrintId));
    long uptime = Uptime();
    runtimeMs = AddRuntime(runtimeMs, lastUptime, uptime);
    int cfsConnected = IsCfsConnected();
    const char *printId = lastPrintId[0] != '\0' ? lastPrintId : NULL;
    long long lastPrint = lastStartMs < 0 ? 0 : lastStartMs;
    DataTrackingKey522("online", today, count, durationMs, runtimeMs, cfsConnected, lastPrint, printId);
    SaveState(today, runtimeMs, uptime);
    logcImpl(1, "Control/DataTrackingHeartbeat.c:299",
             "DataTrackingHeartbeat key522 reported date=%s count=%d duration=%lld runtime=%lld cfs=%d", today, count,
             durationMs, runtimeMs, cfsConnected);
}
