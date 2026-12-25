/* Usage records of the first use, key500 to key507: first start, language, network, cloud account, first update. They
 * are sent while the self test of a new printer is due. Names are ours where no log text gives them. GPLv3. */
#include "DataTrackingActivation.h"

#include <json-c/json.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "DataTrackingKeys.h"
#include "DataTrackingUtils.h"
#include "FileManager.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "logc.h"

static long long updateStartMs;
static char updateMethod[16];
static bool ipPending;
static char reportedUser[64];

static bool IsActivationPhase(void)
{
    if (SaveFileGetSystemConfig().selfTestSw != 0) {
        return true;
    }
    if (ShareStateGetDeviceState().deviceStatus == 2) {
        return true;
    }
    return false;
}

static const char *LanguageText(int language)
{
    switch (language) {
    case 0:
        return "zh-CN";
    case 1:
        return "en-US";
    case 2:
        return "de-DE";
    case 3:
        return "es-ES";
    case 4:
        return "fr-FR";
    case 5:
        return "it-IT";
    case 6:
        return "pt-PT";
    case 7:
        return "ru-RU";
    case 8:
        return "tr-TR";
    case 9:
        return "ja-JP";
    case 10:
        return "ko-KR";
    default:
        return "unknown";
    }
}

static bool ReadCloudUserId(char *userId, size_t size)
{
    if (userId == NULL || size == 0) {
        return false;
    }
    userId[0] = '\0';
    const char *paths[2] = {FileManagerGetTbInfoPath(), FileManagerGetUserInfoPath()};
    for (int i = 0; i < 2; i++) {
        if (paths[i] == NULL || access(paths[i], F_OK) != 0) {
            continue;
        }
        char *text = (char *)SystemCmdReadEncryptedFile(paths[i]);
        if (text == NULL) {
            continue;
        }
        struct json_object *root = json_tokener_parse(text);
        free(text);
        if (root == NULL) {
            continue;
        }
        struct json_object *userInfo = json_object_object_get(root, "cxy_user_info");
        struct json_object *id = userInfo != NULL ? json_object_object_get(userInfo, "userId") : NULL;
        bool found = false;
        if (id != NULL) {
            if (json_object_is_type(id, json_type_string)) {
                const char *value = json_object_get_string(id);
                if (value != NULL && value[0] != '\0') {
                    snprintf(userId, size, "%s", value);
                    found = true;
                }
            } else if (json_object_is_type(id, json_type_int)) {
                snprintf(userId, size, "%lld", (long long)json_object_get_int64(id));
                if (userId[0] != '\0' && strcmp(userId, "0") != 0) {
                    found = true;
                }
            }
        }
        json_object_put(root);
        if (found) {
            return true;
        }
    }
    return false;
}

void DataTrackingActivationFirstStart(void)
{
    SystemConfig config = SaveFileGetSystemConfig();
    if (config.selfTestSw == 0) {
        logcImpl(1, "Control/DataTrackingActivation.c:109", "DataTrackingActivation key500 skip: self_test_sw=0");
        return;
    }
    if (config.firstBootTracked != 0) {
        logcImpl(1, "Control/DataTrackingActivation.c:113", "DataTrackingActivation key500 skip: already tracked");
        return;
    }
    DataTrackingKey500(NULL, 0);
    if (SaveFileSetFirstBootTracked() == 0) {
        logcImpl(2, "Control/DataTrackingActivation.c:120", "DataTrackingActivation key500 mark tracked failed");
        return;
    }
    logcImpl(1, "Control/DataTrackingActivation.c:122", "DataTrackingActivation key500 reported");
}

void DataTrackingActivationLanguage(int selected, int previous)
{
    if (!IsActivationPhase()) {
        logcImpl(1, "Control/DataTrackingActivation.c:128", "DataTrackingActivation key501 skip: not activation phase");
        return;
    }
    const char *selectedText = LanguageText(selected);
    const char *previousText = selected != previous ? LanguageText(previous) : NULL;
    DataTrackingKey501(selectedText, previousText);
    logcImpl(1, "Control/DataTrackingActivation.c:139", "DataTrackingActivation key501 selected=%s previous=%s",
             selectedText, previousText != NULL ? previousText : "");
}

void DataTrackingActivationPrivacyAgreed(void)
{
    if (!IsActivationPhase()) {
        logcImpl(1, "Control/DataTrackingActivation.c:145", "DataTrackingActivation key502 skip: not activation phase");
        return;
    }
    DataTrackingKey502();
    logcImpl(1, "Control/DataTrackingActivation.c:150", "DataTrackingActivation key502 reported");
}

void DataTrackingActivationNetworkStart(TrackingNetwork type)
{
    if (!IsActivationPhase()) {
        logcImpl(1, "Control/DataTrackingActivation.c:156", "DataTrackingActivation key503 skip: not activation phase");
        return;
    }
    DataTrackingKey503(type);
    logcImpl(1, "Control/DataTrackingActivation.c:161", "DataTrackingActivation key503 type=%s",
             DataTrackingNetworkText(type));
}

void DataTrackingActivationNetworkResult(int result, const char *ip)
{
    if (!IsActivationPhase()) {
        ipPending = false;
        logcImpl(1, "Control/DataTrackingActivation.c:168",
                 "DataTrackingActivation key504/505 skip: not activation phase");
        return;
    }
    switch (result) {
    case 1:
        if (ip != NULL && ip[0] != '\0') {
            ipPending = false;
            DataTrackingKey504(ip);
            logcImpl(1, "Control/DataTrackingActivation.c:177", "DataTrackingActivation key504 success ip=%s", ip);
            return;
        }
        ipPending = true;
        logcImpl(1, "Control/DataTrackingActivation.c:181", "DataTrackingActivation key504 pending ip");
        return;
    case 2:
        return;
    case 3:
        ipPending = false;
        DataTrackingKey505("wrong_password", "auth");
        logcImpl(1, "Control/DataTrackingActivation.c:189", "DataTrackingActivation key505 wrong_password");
        return;
    case 4:
        ipPending = false;
        DataTrackingKey505("timeout", "connect");
        logcImpl(1, "Control/DataTrackingActivation.c:194", "DataTrackingActivation key505 timeout");
        return;
    case 5:
        ipPending = false;
        DataTrackingKey505("no_ssid", "scan");
        logcImpl(1, "Control/DataTrackingActivation.c:199", "DataTrackingActivation key505 no_ssid");
        return;
    default:
        ipPending = false;
        DataTrackingKey505("fail", "connect");
        logcImpl(1, "Control/DataTrackingActivation.c:205", "DataTrackingActivation key505 fail result=%d", result);
        return;
    }
}

void DataTrackingActivationNetworkIp(const char *ip)
{
    if (!ipPending) {
        return;
    }
    if (ip == NULL || ip[0] == '\0') {
        return;
    }
    if (!IsActivationPhase()) {
        ipPending = false;
        logcImpl(1, "Control/DataTrackingActivation.c:218",
                 "DataTrackingActivation key504 skip ip: not activation phase");
        return;
    }
    ipPending = false;
    DataTrackingKey504(ip);
    logcImpl(1, "Control/DataTrackingActivation.c:224", "DataTrackingActivation key504 success ip=%s", ip);
}

void DataTrackingActivationUser(void)
{
    if (!IsActivationPhase()) {
        logcImpl(1, "Control/DataTrackingActivation.c:230", "DataTrackingActivation key506 skip: not activation phase");
        return;
    }
    char userId[64] = {0};
    if (!ReadCloudUserId(userId, sizeof(userId))) {
        logcImpl(2, "Control/DataTrackingActivation.c:236", "DataTrackingActivation key506 skip: no cxcloud userId");
        return;
    }
    if (reportedUser[0] != '\0' && strcmp(reportedUser, userId) == 0) {
        logcImpl(1, "Control/DataTrackingActivation.c:241",
                 "DataTrackingActivation key506 skip: already reported user=%s", userId);
        return;
    }
    const char *timeZone = SaveFileGetSystemConfig().timeZone;
    if (timeZone == NULL || timeZone[0] == '\0') {
        timeZone = "UTC+8";
    }
    DataTrackingKey506(userId, "active", timeZone);
    snprintf(reportedUser, sizeof(reportedUser), "%s", userId);
    logcImpl(1, "Control/DataTrackingActivation.c:251", "DataTrackingActivation key506 user=%s tz=%s", userId,
             timeZone);
}

void DataTrackingActivationUpdateStart(const char *method)
{
    if (!IsActivationPhase()) {
        return;
    }
    updateStartMs = DataTrackingNowMs();
    updateMethod[0] = '\0';
    if (method != NULL && method[0] != '\0') {
        snprintf(updateMethod, sizeof(updateMethod), "%s", method);
    }
}

void DataTrackingActivationUpdateResult(bool available)
{
    if (!IsActivationPhase()) {
        logcImpl(1, "Control/DataTrackingActivation.c:268", "DataTrackingActivation key507 skip: not activation phase");
        return;
    }
    long long finishMs = DataTrackingNowMs();
    long long startMs = updateStartMs > 0 ? updateStartMs : finishMs;
    const char *method = updateMethod[0] != '\0' ? updateMethod : NULL;
    DataTrackingKey507(available, startMs, finishMs, method);
    logcImpl(1, "Control/DataTrackingActivation.c:278", "DataTrackingActivation key507 available=%d method=%s",
             available ? 1 : 0, method != NULL ? method : "");
    updateStartMs = 0;
    updateMethod[0] = '\0';
}
