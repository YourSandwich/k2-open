/* What every usage record needs: the time, the print's name, the frame {reqId, code, dn, data} and the file of the day
 * it is written to. Names are ours where no log text gives them. GPLv3. */
#include "DataTrackingUtils.h"

#include <json-c/json.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "FileManager.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "logc.h"

static char printId[128];

uint64_t DataTrackingNowMs(void)
{
    uint64_t ms = 0;
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    ms = (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000ULL;
    return ms;
}

intptr_t DataTrackingFieldOrZero(struct json_object *obj, const char *key)
{
    if (obj != NULL) {
        struct json_object *field = json_object_object_get(obj, key);
        if (field != NULL)
            return (intptr_t)json_object_get(field);
    }
    return (intptr_t)json_object_new_int(0);
}

struct json_object *DataTrackingFieldOrEmpty(struct json_object *obj, const char *key)
{
    if (obj != NULL) {
        struct json_object *field = json_object_object_get(obj, key);
        if (field != NULL)
            return json_object_get(field);
    }
    return json_object_new_string("");
}

char *DataTrackingPrintId(void)
{
    SystemConfig config = SaveFileGetSystemConfig();
    snprintf(printId, sizeof(printId), "%s_%d", config.dn, ShareStateGetPrintInfo()->startTime);
    return printId;
}

bool DataTrackingIsMultiColor(const char *colorMap)
{
    if (SaveFileGetSystemConfig().model == 0x3fe)
        return false;
    if (colorMap == NULL || *colorMap == '\0')
        return false;
    return strlen(colorMap) > 7;
}

/* No header declares it: DataTracking.c takes the result for an integer. */
struct json_object *DataTrackingNewRecord(struct json_object *data, const char *code)
{
    struct json_object *record = json_object_new_object();
    char now[32] = {0};
    snprintf(now, sizeof(now), "%lld", DataTrackingNowMs());
    json_object_object_add(record, "reqId", json_object_new_string(now));
    json_object_object_add(record, "code", json_object_new_string(code));
    SystemConfig config = SaveFileGetSystemConfig();
    json_object_object_add(record, "dn", json_object_new_string(config.dn));
    json_object_object_add(record, "data", data);
    return record;
}

static int AppendRecord(const char *path, struct json_object *record)
{
    FILE *file = fopen(path, "a");
    if (file == NULL)
        return -1;
    const char *text = json_object_to_json_string_ext(record, JSON_C_TO_STRING_PRETTY);
    if (text == NULL) {
        fclose(file);
        return -1;
    }
    size_t result = fputs(text, file);
    if (result == (size_t)EOF) {
        fclose(file);
        return -1;
    }
    result = fputc(3, file); /* ETX between two records */
    if (result == (size_t)EOF) {
        fclose(file);
        return -1;
    }
    if (fclose(file) != 0)
        return -1;
    return 0;
}

static char *Today(char *day, size_t size)
{
    time_t now = time(NULL);
    if (now == (time_t)-1)
        return NULL;
    struct tm *local = localtime(&now);
    if (local == NULL)
        return NULL;
    const char *format = "%Y%m%d";
    if (strftime(day, size, format, local) == 0)
        return NULL;
    return day;
}

void DataTrackingPutFile(struct json_object *record, const char *prefix)
{
    char text[128] = {0};
    const char *day = Today(text, sizeof(text));
    char path[256] = {0};
    if (day != NULL && strcmp(day, "20250101") > 0) {
        snprintf(path, sizeof(path), "%s/%s-%s.json", FileManagerGetGuiConfigPath(), prefix, day);
        if (AppendRecord(path, record) != 0)
            logcImpl(3, "Control/DataTrackingUtils.c:143", "putDataTrackingFile file(%s) err\n", path);
    } else {
        logcImpl(3, "Control/DataTrackingUtils.c:146", "putDataTrackingFile time(%s) err\n", day != NULL ? day : "");
    }
}

void DataTrackingPut(int key, const char *code, struct json_object *data)
{
    if (key == 0 || code == NULL || data == NULL)
        return;
    struct json_object *record = DataTrackingNewRecord(data, code);
    if (record == NULL)
        return;
    logcImpl(1, "Control/DataTrackingUtils.c:156", "dataTracking key %d tofile:%s\n", key,
             json_object_to_json_string_ext(record, JSON_C_TO_STRING_PRETTY));
    DataTrackingPutFile(record, "pipe");
    json_object_put(record);
}
