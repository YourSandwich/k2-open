/* Usage record key553: how a system update went and how long it took. The update under way is kept in
 * key553_session.json, since the printer restarts before it can report. Names are ours where no log text gives them.
 * GPLv3. */
#include "DataTrackingFirmware.h"

#include <json-c/json.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "DataTrackingKeys.h"
#include "DataTrackingUtils.h"
#include "FileManager.h"
#include "SaveFile.h"
#include "SystemCmd.h"
#include "logc.h"

static struct {
    bool active;
    bool reported;
    bool manual;
    char method[8];
    char current[64];
    char target[64];
    long long start;
} session;

static void ClearSession(void)
{
    memset(&session, 0, sizeof(session));
}

static void CopyText(char *out, size_t size, const char *text)
{
    if (out == NULL || size == 0)
        return;
    if (text == NULL || *text == '\0') {
        *out = '\0';
        return;
    }
    snprintf(out, size, "%s", text);
}

/* The session file lies beside the upgrade info file. */
static void SessionPath(char *path, size_t size)
{
    if (path == NULL || size == 0)
        return;
    const char *infoPath = FileManagerGetUpgradeInfoPath();
    if (infoPath == NULL || *infoPath == '\0') {
        snprintf(path, size, "/tmp/%s", "key553_session.json");
        return;
    }
    snprintf(path, size, "%s", infoPath);
    char *slash = strrchr(path, '/');
    if (slash != NULL)
        snprintf(slash + 1, size - (slash + 1 - path), "%s", "key553_session.json");
    else
        snprintf(path, size, "/tmp/%s", "key553_session.json");
}

static void RemoveSession(void)
{
    char path[512] = {0};
    SessionPath(path, sizeof(path));
    if (path[0] != '\0' && access(path, F_OK) == 0)
        remove(path);
}

static void SaveSession(void)
{
    char path[512] = {0};
    SessionPath(path, sizeof(path));
    if (path[0] == '\0')
        return;
    char folder[512] = {0};
    snprintf(folder, sizeof(folder), "%s", path);
    char *slash = strrchr(folder, '/');
    if (slash != NULL) {
        *slash = '\0';
        if (folder[0] != '\0' && access(folder, F_OK) != 0) {
            char command[640] = {0};
            snprintf(command, sizeof(command), "mkdir -p '%s'", folder);
            char output[256] = {0};
            SystemCmdGetOutput(command, output, sizeof(output));
        }
    }
    struct json_object *saved = json_object_new_object();
    if (saved == NULL)
        return;
    json_object_object_add(saved, "start_ts", json_object_new_int64(session.start));
    json_object_object_add(saved, "is_manual", json_object_new_boolean(session.manual));
    json_object_object_add(saved, "method", json_object_new_string(session.method));
    if (session.current[0] != '\0')
        json_object_object_add(saved, "current_version", json_object_new_string(session.current));
    if (session.target[0] != '\0')
        json_object_object_add(saved, "target_version", json_object_new_string(session.target));
    if (json_object_to_file_ext(path, saved, JSON_C_TO_STRING_PRETTY) == -1)
        logcImpl(2, "Control/DataTrackingFirmware.c:103", "DataTrackingFirmware persist session fail path=%s", path);
    else
        logcImpl(1, "Control/DataTrackingFirmware.c:105", "DataTrackingFirmware persist session path=%s", path);
    json_object_put(saved);
}

static bool LoadSession(void)
{
    char path[512] = {0};
    SessionPath(path, sizeof(path));
    if (path[0] == '\0' || access(path, F_OK) != 0)
        return false;
    struct json_object *saved = json_object_from_file(path);
    if (saved == NULL || !json_object_is_type(saved, json_type_object)) {
        if (saved != NULL)
            json_object_put(saved);
        return false;
    }
    ClearSession();
    session.active = true;
    struct json_object *startTs = json_object_object_get(saved, "start_ts");
    if (startTs != NULL)
        session.start = json_object_get_int64(startTs);
    struct json_object *isManual = json_object_object_get(saved, "is_manual");
    if (isManual != NULL && json_object_is_type(isManual, json_type_boolean))
        session.manual = json_object_get_boolean(isManual) != 0;
    else
        session.manual = true;
    struct json_object *method = json_object_object_get(saved, "method");
    if (method != NULL && json_object_is_type(method, json_type_string))
        CopyText(session.method, sizeof(session.method), json_object_get_string(method));
    else
        CopyText(session.method, sizeof(session.method), "ota");
    struct json_object *current = json_object_object_get(saved, "current_version");
    if (current != NULL && json_object_is_type(current, json_type_string))
        CopyText(session.current, sizeof(session.current), json_object_get_string(current));
    struct json_object *target = json_object_object_get(saved, "target_version");
    if (target != NULL && json_object_is_type(target, json_type_string))
        CopyText(session.target, sizeof(session.target), json_object_get_string(target));
    json_object_put(saved);
    logcImpl(1, "Control/DataTrackingFirmware.c:154", "DataTrackingFirmware load session method=%s cur=%s target=%s",
             session.method, session.current, session.target);
    return session.method[0] != '\0';
}

static void Report(const char *result, const char *current, const char *target, const char *method, bool manual,
                   long long start, long long end)
{
    if (result == NULL || *result == '\0')
        result = "failed";
    if (current == NULL || *current == '\0')
        current = "unknown";
    if (target == NULL || *target == '\0')
        target = current;
    if (method == NULL || *method == '\0')
        method = "ota";
    if (start <= 0)
        start = end;
    long long duration = end - start;
    if (duration < 0)
        duration = 0;
    DataTrackingKey553(result, current, target, method, duration, start, end, manual);
    logcImpl(1, "Control/DataTrackingFirmware.c:181",
             "DataTrackingFirmware key553 result=%s method=%s cur=%s new=%s manual=%d duration=%lld", result, method,
             current, target, manual ? 1 : 0, duration);
    RemoveSession();
}

void DataTrackingFirmwareStart(const char *method, bool manual, const char *current, const char *target)
{
    ClearSession();
    session.active = true;
    session.manual = manual;
    session.start = DataTrackingNowMs();
    CopyText(session.method, sizeof(session.method), method != NULL && *method != '\0' ? method : "ota");
    CopyText(session.current, sizeof(session.current),
             current != NULL && *current != '\0' ? current : SaveFileGetSystemConfig().sysVersion);
    CopyText(session.target, sizeof(session.target), target != NULL && *target != '\0' ? target : session.current);
    SaveSession();
    logcImpl(1, "Control/DataTrackingFirmware.c:202",
             "DataTrackingFirmware upgrade start method=%s manual=%d cur=%s target=%s", session.method, session.manual,
             session.current, session.target);
}

void DataTrackingFirmwareAddFields(struct json_object *info)
{
    if (info == NULL)
        return;
    if (!session.active && !LoadSession()) {
        json_object_object_add(info, "start_ts", json_object_new_int64(DataTrackingNowMs()));
        json_object_object_add(info, "is_manual", json_object_new_boolean(true));
        json_object_object_add(info, "method", json_object_new_string("ota"));
        return;
    }
    json_object_object_add(info, "start_ts", json_object_new_int64(session.start));
    json_object_object_add(info, "is_manual", json_object_new_boolean(session.manual));
    json_object_object_add(info, "method", json_object_new_string(session.method));
    if (session.target[0] != '\0')
        json_object_object_add(info, "target_version", json_object_new_string(session.target));
}

void DataTrackingFirmwareResult(bool success, bool reboot)
{
    if (reboot) {
        logcImpl(1, "Control/DataTrackingFirmware.c:230", "DataTrackingFirmware key553 defer: system reboot pending");
        return;
    }
    if (!session.active && !LoadSession()) {
        logcImpl(2, "Control/DataTrackingFirmware.c:234", "DataTrackingFirmware key553 skip: no active session");
        return;
    }
    if (session.reported) {
        logcImpl(1, "Control/DataTrackingFirmware.c:238", "DataTrackingFirmware key553 skip: already reported");
        return;
    }
    long long now = DataTrackingNowMs();
    Report(success ? "success" : "failed", session.current, session.target, session.method, session.manual,
           session.start, now);
    session.reported = true;
    session.active = false;
}

void DataTrackingFirmwareAfterReboot(struct json_object *info)
{
    if (info == NULL)
        return;
    char current[64] = {0};
    char target[64] = {0};
    char method[8] = {0};
    bool manual = true;
    long long start = 0;
    struct json_object *sysVersion = json_object_object_get(info, "sysVersion");
    if (sysVersion != NULL && json_object_is_type(sysVersion, json_type_string))
        CopyText(current, sizeof(current), json_object_get_string(sysVersion));
    struct json_object *targetVersion = json_object_object_get(info, "target_version");
    if (targetVersion != NULL && json_object_is_type(targetVersion, json_type_string))
        CopyText(target, sizeof(target), json_object_get_string(targetVersion));
    struct json_object *methodName = json_object_object_get(info, "method");
    if (methodName != NULL && json_object_is_type(methodName, json_type_string))
        CopyText(method, sizeof(method), json_object_get_string(methodName));
    struct json_object *isManual = json_object_object_get(info, "is_manual");
    if (isManual != NULL && json_object_is_type(isManual, json_type_boolean)) {
        manual = json_object_get_boolean(isManual) != 0;
    } else {
        struct json_object *dark = json_object_object_get(info, "dark");
        if (dark != NULL && json_object_get_int(dark) != 0)
            manual = false;
    }
    struct json_object *startTs = json_object_object_get(info, "start_ts");
    if (startTs != NULL)
        start = json_object_get_int64(startTs);
    if ((target[0] == '\0' || start <= 0 || method[0] == '\0') && LoadSession()) {
        if (target[0] == '\0' && session.target[0] != '\0')
            CopyText(target, sizeof(target), session.target);
        if (current[0] == '\0' && session.current[0] != '\0')
            CopyText(current, sizeof(current), session.current);
        if (start <= 0)
            start = session.start;
        if (method[0] == '\0' && session.method[0] != '\0')
            CopyText(method, sizeof(method), session.method);
        manual = session.manual;
    }
    if (method[0] == '\0') {
        struct json_object *ota = json_object_object_get(info, "ota");
        if (ota != NULL && json_object_get_int(ota) == 0)
            CopyText(method, sizeof(method), "sd");
        else
            CopyText(method, sizeof(method), "ota");
    }
    const char *installed = SaveFileGetSystemConfig().sysVersion;
    if (target[0] == '\0' && installed != NULL && *installed != '\0')
        CopyText(target, sizeof(target), installed);
    if (current[0] == '\0')
        CopyText(current, sizeof(current), "unknown");
    long long now = DataTrackingNowMs();
    Report("success", current, target[0] != '\0' ? target : installed, method[0] != '\0' ? method : "ota", manual,
           start, now);
    ClearSession();
}
