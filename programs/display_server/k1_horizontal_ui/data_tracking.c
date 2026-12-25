/* Records of use, as JSON lines in the printer's own files.
 * display-server 1.1.8.0's k1_horizontal_ui/data_tracking.c (0x4db1c-0x4ea78), 1:1 reference. GPLv3. */
#include "data_tracking.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <json-c/json.h>

#include "common.h"
#include "custom.h"
#include "FileManager.h"
#include "logc.h"
#include "multiColor.h"
#include "SaveFile.h"
#include "ServerMessage.h"

static char faultKey[128];
static char faultText[128];
static int faultCode; /* of the picture on its way; faultKey is empty when there is none */
static char printId[128];

/* the record's text and the byte 3 behind it: no newline parts them */
static int AppendRecord(const char *path, struct json_object *record)
{
    FILE *file = fopen(path, "a");
    if (file == NULL) {
        return -1;
    }
    const char *text = json_object_to_json_string(record);
    if (text == NULL) {
        fclose(file);
        return -1;
    }
    size_t result;
    result = fputs(text, file);
    if (result == (size_t)EOF) {
        fclose(file);
        return -1;
    }
    result = fputc(3, file);
    if (result == (size_t)EOF) {
        fclose(file);
        return -1;
    }
    if (fclose(file) != 0) {
        return -1;
    }
    return 0;
}

static char *GetDay(char *text, size_t size)
{
    time_t now = time(NULL);
    if (now == -1) {
        return NULL;
    }
    struct tm *date = localtime(&now);
    if (date == NULL) {
        return NULL;
    }
    const char *format = "%Y%m%d";
    if (strftime(text, size, format, date) == 0) {
        return NULL;
    }
    return text;
}

static long long NowMs(void)
{
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    long long ms = (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000ULL;
    return ms;
}

static void WriteStatistic(struct json_object *record)
{
    char today[128] = {0};
    char *day = GetDay(today, sizeof(today));
    char path[256] = {0};
    if (day != NULL && strcmp(day, "20250101") > 0) {
        snprintf(path, sizeof(path), "%s/statistic-%s.json", FileManagerGetGuiConfigPath(), day);
        if (AppendRecord(path, record) != 0) {
            logcImpl(3, "k1_horizontal_ui/data_tracking.c:88", "write_error_file file(%s) err\n", path);
        }
    } else {
        logcImpl(3, "k1_horizontal_ui/data_tracking.c:91", "write_error_file time(%s) err\n", day != NULL ? day : "");
    }
}

static void WritePipe(struct json_object *record)
{
    char today[128] = {0};
    char *day = GetDay(today, sizeof(today));
    char path[256] = {0};
    if (day != NULL && strcmp(day, "20250101") > 0) {
        snprintf(path, sizeof(path), "%s/pipe-%s.json", FileManagerGetGuiConfigPath(), day);
        if (AppendRecord(path, record) != 0) {
            logcImpl(3, "k1_horizontal_ui/data_tracking.c:103", "write_error_file file(%s) err\n", path);
        }
    } else {
        logcImpl(3, "k1_horizontal_ui/data_tracking.c:106", "write_error_file time(%s) err\n", day != NULL ? day : "");
    }
}

static char *GetPrintId(void)
{
    snprintf(printId, sizeof(printId), "%s_%d", GetConfig().dn, GetPrintRecord().startTime);
    return printId;
}

/* a thread: a picture of the bed, and what the camera check said about it */
static void *TakeFaultPicture(void *arg)
{
    (void)arg;
    int kind = 0;
    int reason = -1;
    char *picture = CommonCameraCapture(0, "error_capture", "errorPhoto", FileManagerGetGuiConfigPath());
    if (picture == NULL) {
        return NULL;
    }
    struct json_object *record = json_object_new_object();
    char time[32] = {0};
    snprintf(time, sizeof(time), "%lld", NowMs());
    json_object_object_add(record, "reqId", json_object_new_string(time));
    json_object_object_add(record, "code", json_object_new_string("key610"));
    json_object_object_add(record, "dn", json_object_new_string(GetSystemConfig().dn));
    struct json_object *data = json_object_new_object();
    json_object_object_add(record, "data", data);
    json_object_object_add(data, "callback_type", json_object_new_string("anomaly"));
    switch (faultCode) {
    case 101:
        reason = 3;
        kind = 4;
        break;
    case 104:
        reason = 2;
        kind = 2;
        break;
    case 123:
        reason = 2;
        kind = 1;
        break;
    case 124:
        reason = 2;
        kind = 3;
        break;
    case 500:
        reason = 3;
        kind = 4;
        break;
    }
    if (reason == 3 || reason == 2) {
        json_object_object_add(data, "trigger_reason", json_object_new_int(reason));
        if (faultText[0] != '\0') {
            struct json_object *root = json_tokener_parse(faultText);
            if (root != NULL) {
                struct json_object *prob = json_object_object_get(root, "prob");
                float confidence = prob != NULL ? (float)json_object_get_double(prob) : 0.0f;
                json_object_object_add(data, "confidence", json_object_new_double(confidence));
                json_object_put(root);
            }
        }
    }
    json_object_object_add(data, "error_code", json_object_new_string(faultKey));
    json_object_object_add(data, "detection_result", json_object_new_int(kind));
    json_object_object_add(data, "print_id", json_object_new_string(GetPrintId()));
    json_object_object_add(data, "file_name", json_object_new_string(picture));
    PrintRecord print = GetPrintRecord();
    if (print.cloudTaskId[0] != '\0') {
        if (print.startWay == 3 || print.startWay == 4) {
            json_object_object_add(data, "cloud_print_task_id", json_object_new_string(print.cloudTaskId));
        }
    }
    if (print.gcodeId[0] != '\0') {
        json_object_object_add(data, "gcode_print_id", json_object_new_string(print.gcodeId));
    }
    json_object_object_add(data, "current_layer_height", json_object_new_int(GetDeviceState().currentLayer));
    json_object_object_add(data, "print_stage", json_object_new_int(2));
    logcImpl(0, "k1_horizontal_ui/data_tracking.c:206", "dataTracking:%s", json_object_to_json_string(record));
    WritePipe(record);
    json_object_put(record);
    __builtin_memset(faultKey, 0, sizeof(faultKey));
    __builtin_memset(faultText, 0, sizeof(faultText));
    faultCode = 0;
    return NULL;
}

static bool StartFaultPicture(const char *key, int code, const char *text)
{
    pthread_t thread = -1;
    if (key == NULL) {
        return false;
    }
    if (faultKey[0] != '\0') {
        return false;
    }
    logcImpl(1, "k1_horizontal_ui/data_tracking.c:221", "data_tracking_error_code_photo %s\n", key);
    strcpy(faultKey, key);
    if (text != NULL && strlen(text) <= sizeof(faultText) - 1) {
        strcpy(faultText, text);
    } else {
        faultText[0] = '\0';
    }
    faultCode = code;
    pthread_create(&thread, NULL, TakeFaultPicture, NULL);
    pthread_detach(thread);
    return false;
}

void TrackFault(int code, const char *key, const char *text)
{
    if (key == NULL) {
        return;
    }
    struct json_object *record = json_object_new_object();
    char time[32] = {0};
    snprintf(time, sizeof(time), "%lld", NowMs());
    json_object_object_add(record, "reqId", json_object_new_string(time));
    json_object_object_add(record, "code", json_object_new_string(key));
    struct json_object *data = json_object_new_object();
    json_object_object_add(record, "data", data);
    char id[128] = {0};
    if (!IsPrintIdle()) {
        snprintf(id, sizeof(id), "%s_%d", GetSystemConfig().dn, GetPrintRecord().startTime);
    }
    json_object_object_add(data, "print_id", json_object_new_string(id));
    WriteStatistic(record);
    json_object_put(record);
    StartFaultPicture(key, code, text);
}

void TrackAppraisal(int type, const char *message, int print)
{
    if (message == NULL || print == 0) {
        return;
    }
    struct json_object *record = json_object_new_object();
    char time[32] = {0};
    snprintf(time, sizeof(time), "%lld", NowMs());
    json_object_object_add(record, "reqId", json_object_new_string(time));
    json_object_object_add(record, "code", json_object_new_string("Key724"));
    struct json_object *data = json_object_new_object();
    json_object_object_add(record, "data", data);
    char id[128] = {0};
    snprintf(id, sizeof(id), "%s_%d", GetSystemConfig().dn, print);
    json_object_object_add(data, "print_id", json_object_new_string(id));
    json_object_object_add(data, "type", json_object_new_int(type));
    json_object_object_add(data, "fd_msg", json_object_new_string(message));
    logcImpl(1, "k1_horizontal_ui/data_tracking.c:273", "-------appraisal json string : %s",
             json_object_to_json_string(record));
    WritePipe(record);
    json_object_put(record);
}
