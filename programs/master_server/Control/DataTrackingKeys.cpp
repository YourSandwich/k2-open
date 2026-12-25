/* The usage records key500 to key583: each function makes the "data" of one record and hands it to DataTrackingPut. A
 * record that lacks a needed value is not sent. Names are ours, after the fields (stock is stripped). GPLv3. */
#include "DataTrackingKeys.h"

#include <json-c/json.h>
#include <stdio.h>
#include <string.h>
#include <string>

extern "C" {
#include "DataTrackingUtils.h"
#include "FileManager.h"
#include "ShareState.h"
}

#include "JsonSet.hpp"

/* 0x12f5b8 to 0x12f674: only the first is called. */
json_object *to_json(const char *text)
{
    return json_object_new_string(text != NULL ? text : "");
}

json_object *to_json(int value)
{
    return json_object_new_int(value);
}

json_object *to_json(int64_t value)
{
    return json_object_new_int64(value);
}

json_object *to_json(double value)
{
    return json_object_new_double(value);
}

json_object *to_json(bool value)
{
    return json_object_new_boolean(value);
}

/* The setters of JsonSet.hpp with a plain text as the key. */
inline void add_uint64(json_object *data, const char *key, uint64_t value);
inline void add_object(json_object *data, const char *key, json_object *value);

inline void add_now(json_object *data, const char *key)
{
    add_uint64(data, key, DataTrackingNowMs());
}

inline void add_uint64(json_object *data, const char *key, uint64_t value)
{
    set_uint64(data, key, value);
}

inline void add_strings(json_object *data, const char *key, const char *const *values, int count)
{
    if (data == NULL || key == NULL || values == NULL || count < 0) {
        return;
    }
    json_object *array = json_object_new_array();
    for (int i = 0; i < count; i++) {
        json_object_array_add(array, to_json(values[i]));
    }
    add_object(data, key, array);
}

inline void add_string(json_object *data, const char *key, const char *value)
{
    set_string(data, key, value);
}

inline void add_bool(json_object *data, const char *key, bool value)
{
    set_bool(data, key, value);
}

inline void add_int64(json_object *data, const char *key, int64_t value)
{
    set_int64(data, key, value);
}

inline void add_int(json_object *data, const char *key, int value)
{
    set_int(data, key, value);
}

inline void add_flag(json_object *data, const char *key, int value)
{
    set_bool(data, key, value != 0);
}

inline void add_float(json_object *data, const char *key, float value)
{
    set_double(data, key, value);
}

inline void add_object(json_object *data, const char *key, json_object *value)
{
    set_object(data, key, value);
}

static const char *ResultText(TrackingResult result)
{
    switch (result) {
    case TRACKING_RESULT_SUCCESS:
        return "success";
    case TRACKING_RESULT_FAILED:
        return "failed";
    case TRACKING_RESULT_CANCELED:
        return "canceled";
    case TRACKING_RESULT_INTERRUPTED:
        return "interrupted";
    case TRACKING_RESULT_PARTIAL:
        return "partial";
    case TRACKING_RESULT_SKIPPED:
        return "skipped";
    }
    return NULL;
}

/* 0x12f738: the time in ms as text; nothing calls it */
char *NowText(void)
{
    static char text[32];
    snprintf(text, sizeof(text), "%lld", DataTrackingNowMs());
    return text;
}

void DataTrackingKey500(const char *const *cfsSn, int cfsSnCount)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_now(data, "boot_timestamp");
    if (cfsSn != NULL) {
        add_strings(data, "cfs_sn", cfsSn, cfsSnCount);
    }
    DataTrackingPut(500, "key500", data);
}

void DataTrackingKey501(const char *selectedLanguage, const char *previousLanguage)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (selectedLanguage == NULL) {
        return;
    }
    add_string(data, "selected_language", selectedLanguage);
    if (previousLanguage != NULL) {
        add_string(data, "previous_language", previousLanguage);
    }
    DataTrackingPut(501, "key501", data);
}

void DataTrackingKey502(void)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_now(data, "finish_timestamp");
    DataTrackingPut(502, "key502", data);
}

const char *DataTrackingNetworkText(TrackingNetwork type)
{
    switch (type) {
    case TRACKING_NETWORK_WIFI:
        return "wifi";
    case TRACKING_NETWORK_HOTSPOT:
        return "hotspot";
    case TRACKING_NETWORK_OFFLINE:
        return "offline";
    }
    return NULL;
}

void DataTrackingKey503(TrackingNetwork networkType)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    const char *text = DataTrackingNetworkText(networkType);
    if (text == NULL) {
        return;
    }
    add_string(data, "network_type", text);
    DataTrackingPut(503, "key503", data);
}

void DataTrackingKey504(const char *ip)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (ip != NULL) {
        add_string(data, "ip", ip);
    }
    add_now(data, "connection_timestamp");
    DataTrackingPut(504, "key504", data);
}

void DataTrackingKey505(const char *failReason, const char *failStage)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (failReason == NULL) {
        return;
    }
    add_string(data, "fail_reason", failReason);
    if (failStage != NULL) {
        add_string(data, "fail_stage", failStage);
    }
    DataTrackingPut(505, "key505", data);
}

void DataTrackingKey506(const char *cxcloudUser, const char *state, const char *timeZone)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    add_now(data, "activate_timestamp");
    if (state == NULL) {
        return;
    }
    add_string(data, "state", state);
    if (timeZone == NULL) {
        return;
    }
    add_string(data, "time_zone", timeZone);
    DataTrackingPut(506, "key506", data);
}

void DataTrackingKey507(bool isUpdateAvailable, int64_t startTimestamp, int64_t finishTimestamp,
                        const char *updateMethod)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_bool(data, "is_update_available", isUpdateAvailable);
    if (startTimestamp == 0) {
        return;
    }
    add_int64(data, "start_timestamp", startTimestamp);
    if (finishTimestamp == 0) {
        return;
    }
    add_int64(data, "finish_timestamp", finishTimestamp);
    if (updateMethod != NULL) {
        add_string(data, "update_method", updateMethod);
    }
    DataTrackingPut(507, "key507", data);
}

void DataTrackingKey508(const char *triggerType)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (triggerType == NULL) {
        return;
    }
    add_string(data, "trigger_type", triggerType);
    DataTrackingPut(508, "key508", data);
}

void DataTrackingKey509(uint64_t totalTestDuration, int passedItems, int failedItems, TrackingResult testResult)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (totalTestDuration == 0) {
        return;
    }
    add_uint64(data, "total_test_duration", totalTestDuration);
    if (passedItems < 0) {
        return;
    }
    add_int(data, "passed_items", passedItems);
    if (failedItems < 0) {
        return;
    }
    add_int(data, "failed_items", failedItems);
    const char *text = ResultText(testResult);
    if (text == NULL) {
        return;
    }
    add_string(data, "test_result", text);
    DataTrackingPut(509, "key509", data);
}

void DataTrackingKey510(const char *selfTestItem, TrackingResult testResult, int64_t testDuration)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (selfTestItem == NULL) {
        return;
    }
    add_string(data, "self_test_item", selfTestItem);
    const char *text = ResultText(testResult);
    if (text == NULL) {
        return;
    }
    add_string(data, "test_result", text);
    if (testDuration > 0) {
        add_int64(data, "test_duration", testDuration);
    }
    DataTrackingPut(510, "key510", data);
}

void DataTrackingKey511(TrackingResult printResult, int64_t completeDuration, int64_t startTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    const char *text = ResultText(printResult);
    if (text == NULL) {
        return;
    }
    add_string(data, "print_result", text);
    if (completeDuration <= 0) {
        return;
    }
    add_int64(data, "complete_duration", completeDuration);
    if (startTimestamp <= 0) {
        return;
    }
    add_int64(data, "start_timestamp", startTimestamp);
    DataTrackingPut(511, "key511", data);
}

static const char *SourceText(TrackingSource source)
{
    switch (source) {
    case TRACKING_SOURCE_CREALITY_CLOUD:
        return "creality_cloud";
    case TRACKING_SOURCE_CREALITY_PRINT:
        return "creality_print";
    case TRACKING_SOURCE_USB:
        return "usb";
    case TRACKING_SOURCE_TF_CARD:
        return "tf_card";
    case TRACKING_SOURCE_LOCAL_STORAGE:
        return "local_storage";
    }
    return NULL;
}

void DataTrackingKey512OfJob(void)
{
    PrintInfoJob *job = &ShareStateGetPrintInfo()->job;
    bool isMultiColor = job->multiColorMap[0] != 0;
    TrackingSource fileSource = TRACKING_SOURCE_LOCAL_STORAGE;
    char *path = job->filePath;
    if (strstr(path, FileManagerGetMntExUDISKPath()) != NULL) {
        fileSource = TRACKING_SOURCE_USB;
    } else if (strstr(path, FileManagerGetMntSDCARDPath()) != NULL) {
        fileSource = TRACKING_SOURCE_TF_CARD;
    } else if (strstr(path, "cloud") != NULL) {
        fileSource = TRACKING_SOURCE_CREALITY_CLOUD;
    } else if (strstr(path, "creality_print") != NULL) {
        fileSource = TRACKING_SOURCE_CREALITY_PRINT;
    }
    char *fileName = basename(path);
    int64_t fileSize = job->fileSize;
    DataTrackingKey512(isMultiColor, fileSource, -1, NULL, 0, -1, -1, fileName, fileSize);
}

void DataTrackingKey512(bool isMultiColor, TrackingSource fileSource, int nozzleCount, const char *const *usedNozzleIds,
                        int usedNozzleIdsCount, int usedChannelCount, int cfsBoxUsed, const char *fileName,
                        int64_t fileSize)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_now(data, "start_timestamp");
    add_string(data, "print_id", DataTrackingPrintId());
    add_bool(data, "is_multi_color", isMultiColor);
    const char *text = SourceText(fileSource);
    if (text == NULL) {
        return;
    }
    add_string(data, "file_source", text);
    if (nozzleCount >= 0) {
        add_int(data, "nozzle_count", nozzleCount);
    }
    if (usedNozzleIds != NULL) {
        add_strings(data, "used_nozzle_ids", usedNozzleIds, usedNozzleIdsCount);
    }
    if (usedChannelCount >= 0) {
        add_int(data, "used_channel_count", usedChannelCount);
    }
    if (cfsBoxUsed >= 0) {
        add_flag(data, "cfs_box_used", cfsBoxUsed);
    }
    if (fileName != NULL) {
        add_string(data, "file_name", fileName);
    }
    if (fileSize > 0) {
        add_int64(data, "file_size", fileSize);
    }
    DataTrackingPut(512, "key512", data);
}

void DataTrackingKey513(int preparationSteps, int nozzleTempTarget, int bedTempTarget)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    if (preparationSteps <= 0) {
        return;
    }
    add_int(data, "preparation_steps", preparationSteps);
    add_int(data, "nozzle_temp_target", nozzleTempTarget);
    add_int(data, "bed_temp_target", bedTempTarget);
    DataTrackingPut(513, "key513", data);
}

void DataTrackingKey514(TrackingResult testResult, int64_t preheatingDuration, int64_t levelingDuration,
                        int64_t cleaningDuration, int64_t totalPreparationDuration, int64_t completeTimestamp,
                        const char *failedStep)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    const char *text = ResultText(testResult);
    if (text == NULL) {
        return;
    }
    add_string(data, "test_result", text);
    add_int64(data, "preheating_duration", preheatingDuration);
    add_int64(data, "leveling_duration", levelingDuration);
    add_int64(data, "cleaning_duration", cleaningDuration);
    add_int64(data, "total_preparation_duration", totalPreparationDuration);
    add_int64(data, "complete_timestamp", completeTimestamp);
    if (failedStep != NULL) {
        add_string(data, "failed_step", failedStep);
    }
    DataTrackingPut(514, "key514", data);
}

void DataTrackingKey515(int nozzleTempStart, int bedTempStart, float firstLayerHeight, int firstLayerSpeed)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    if (nozzleTempStart <= 0) {
        return;
    }
    add_int(data, "nozzle_temp_start", nozzleTempStart);
    if (bedTempStart <= 0) {
        return;
    }
    add_int(data, "bed_temp_start", bedTempStart);
    if (firstLayerHeight > 0.0f) {
        add_float(data, "first_layer_height", firstLayerHeight);
    }
    if (firstLayerSpeed > 0) {
        add_int(data, "first_layer_speed", firstLayerSpeed);
    }
    DataTrackingPut(515, "key515", data);
}

void DataTrackingKey516(int64_t firstLayerDuration, int nozzleTempAvg, int bedTempAvg, TrackingResult testResult,
                        int64_t completeTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    add_int64(data, "first_layer_duration", firstLayerDuration);
    add_int(data, "nozzle_temp_avg", nozzleTempAvg);
    add_int(data, "bed_temp_avg", bedTempAvg);
    const char *text = ResultText(testResult);
    if (text == NULL) {
        return;
    }
    add_string(data, "test_result", text);
    add_int64(data, "complete_timestamp", completeTimestamp);
    DataTrackingPut(516, "key516", data);
}

void DataTrackingKey517(int progressPercent, int currentLayer, int totalLayers, int64_t elapsedTime,
                        int64_t remainingTime, int nozzleTempCurrent, int bedTempCurrent, int printSpeedCurrent,
                        float filamentUsedTotal, int64_t updateTimestamp, float xPosition, float yPosition,
                        float zPosition, const char *positionError)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    add_int(data, "progress_percent", progressPercent);
    add_int(data, "current_layer", currentLayer);
    add_int(data, "total_layers", totalLayers);
    add_int64(data, "elapsed_time", elapsedTime);
    add_int64(data, "remaining_time", remainingTime);
    add_int(data, "nozzle_temp_current", nozzleTempCurrent);
    add_int(data, "bed_temp_current", bedTempCurrent);
    add_int(data, "print_speed_current", printSpeedCurrent);
    add_float(data, "filament_used_total", filamentUsedTotal);
    add_int64(data, "update_timestamp", updateTimestamp);
    add_float(data, "x_position", xPosition);
    add_float(data, "y_position", yPosition);
    add_float(data, "z_position", zPosition);
    if (positionError != NULL) {
        add_string(data, "position_error", positionError);
    }
    DataTrackingPut(517, "key517", data);
}

void DataTrackingKey518(int oldToolheadId, int newToolheadId, int64_t switchDuration, TrackingResult testResult,
                        const char *switchReason, const char *oldCfsBoxSn, int oldChannelId, const char *newCfsBoxSn,
                        int newChannelId, int64_t startTimestamp, int64_t completeTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    add_int(data, "old_toolhead_id", oldToolheadId);
    add_int(data, "new_toolhead_id", newToolheadId);
    add_int64(data, "switch_duration", switchDuration);
    const char *text = ResultText(testResult);
    if (text == NULL) {
        return;
    }
    add_string(data, "test_result", text);
    if (switchReason == NULL) {
        return;
    }
    add_string(data, "switch_reason", switchReason);
    if (oldCfsBoxSn != NULL) {
        add_string(data, "old_cfs_box_sn", oldCfsBoxSn);
    }
    if (oldChannelId >= 0) {
        add_int(data, "old_channel_id", oldChannelId);
    }
    if (newCfsBoxSn == NULL) {
        return;
    }
    add_string(data, "new_cfs_box_sn", newCfsBoxSn);
    add_int(data, "new_channel_id", newChannelId);
    add_int64(data, "start_timestamp", startTimestamp);
    add_int64(data, "complete_timestamp", completeTimestamp);
    DataTrackingPut(518, "key518", data);
}

void DataTrackingKey519(int oldChannelId, int newChannelId, const char *filamentType, const char *filamentColor,
                        int changeDurationMs, TrackingResult testResult, const char *changeMethod, int isPreemptive,
                        float filamentWaste)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    add_int(data, "old_channel_id", oldChannelId);
    add_int(data, "new_channel_id", newChannelId);
    add_string(data, "filament_type", filamentType);
    add_string(data, "filament_color", filamentColor);
    add_int(data, "change_duration_ms", changeDurationMs);
    const char *text = ResultText(testResult);
    if (text == NULL) {
        return;
    }
    add_string(data, "test_result", text);
    if (changeMethod == NULL) {
        return;
    }
    add_string(data, "change_method", changeMethod);
    if (isPreemptive >= 0) {
        add_flag(data, "is_preemptive", isPreemptive);
    }
    if (filamentWaste > 0.0f) {
        add_float(data, "filament_waste", filamentWaste);
    }
    DataTrackingPut(519, "key519", data);
}

void DataTrackingKey520(int64_t printDuration, int64_t completeTimestamp, TrackingResult result, int progressAtEnd,
                        int layerAtEnd, float filamentUsed, int isMultiColor, int64_t startTimestamp,
                        float filamentTotalEstimated)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_int64(data, "print_duration", printDuration);
    add_int64(data, "complete_timestamp", completeTimestamp);
    const char *text = ResultText(result);
    if (text == NULL) {
        return;
    }
    add_string(data, "result", text);
    add_int(data, "progress_at_end", progressAtEnd);
    add_int(data, "layer_at_end", layerAtEnd);
    add_float(data, "filament_used", filamentUsed);
    add_string(data, "print_id", DataTrackingPrintId());
    if (isMultiColor >= 0) {
        add_flag(data, "is_multi_color", isMultiColor);
    }
    if (startTimestamp > 0) {
        add_int64(data, "start_timestamp", startTimestamp);
    }
    if (filamentTotalEstimated > 0.0f) {
        add_float(data, "filament_total_estimated", filamentTotalEstimated);
    }
    DataTrackingPut(520, "key520", data);
}

void DataTrackingKey521(int ratingOverall, int64_t submissionTimestamp, bool isSkipped, int64_t reviewTimestamp,
                        const char *ratingDimensions, const char *feedbackText)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    add_int(data, "rating_overall", ratingOverall);
    add_int64(data, "submission_timestamp", submissionTimestamp);
    add_bool(data, "is_skipped", isSkipped);
    add_int64(data, "review_timestamp", reviewTimestamp);
    if (ratingDimensions != NULL) {
        add_string(data, "rating_dimensions", ratingDimensions);
    }
    if (feedbackText != NULL) {
        add_string(data, "feedback_text", feedbackText);
    }
    DataTrackingPut(521, "key521", data);
}

void DataTrackingKey522(const char *onlineStatus, const char *reportDate, int dailyPrintCount,
                        int64_t dailyPrintDuration, int64_t totalRuntime, int cfsConnected, int64_t lastPrintTimestamp,
                        const char *latestPrintId)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (onlineStatus == NULL) {
        return;
    }
    add_string(data, "online_status", onlineStatus);
    if (reportDate == NULL) {
        return;
    }
    add_string(data, "report_date", reportDate);
    add_int(data, "daily_print_count", dailyPrintCount);
    add_int64(data, "daily_print_duration", dailyPrintDuration);
    add_int64(data, "total_runtime", totalRuntime);
    if (cfsConnected >= 0) {
        add_flag(data, "cfs_connected", cfsConnected);
    }
    if (lastPrintTimestamp > 0) {
        add_int64(data, "last_print_timestamp", lastPrintTimestamp);
    }
    if (latestPrintId != NULL) {
        add_string(data, "latest_print_id", latestPrintId);
    }
    DataTrackingPut(522, "key522", data);
}

void DataTrackingKey523(const char *pauseReason, int64_t pauseTimestamp, float progressAtPause, int layerAtPause)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    if (pauseReason == NULL) {
        return;
    }
    add_string(data, "pause_reason", pauseReason);
    add_int64(data, "pause_timestamp", pauseTimestamp);
    add_float(data, "progress_at_pause", progressAtPause);
    if (layerAtPause > 0) {
        add_int(data, "layer_at_pause", layerAtPause);
    }
    DataTrackingPut(523, "key523", data);
}

void DataTrackingKey524(int64_t resumeTimestamp, int64_t pauseDuration, const char *resumeResult)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    add_int64(data, "resume_timestamp", resumeTimestamp);
    add_int64(data, "pause_duration", pauseDuration);
    if (resumeResult == NULL) {
        return;
    }
    add_string(data, "resume_result", resumeResult);
    DataTrackingPut(524, "key524", data);
}

void DataTrackingKey525(int64_t pauseDuration, const char *resumeResult)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    add_int64(data, "pause_duration", pauseDuration);
    if (resumeResult == NULL) {
        return;
    }
    add_string(data, "resume_result", resumeResult);
    DataTrackingPut(525, "key525", data);
}

void DataTrackingKey526(const char *targetComponent, int fromTemp, int toTemp, int64_t adjustTimestamp,
                        float progressAtAdjust)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    if (targetComponent == NULL) {
        return;
    }
    add_string(data, "target_component", targetComponent);
    add_int(data, "from_temp", fromTemp);
    add_int(data, "to_temp", toTemp);
    add_int64(data, "adjust_timestamp", adjustTimestamp);
    if (progressAtAdjust >= 0.0f) {
        add_float(data, "progress_at_adjust", progressAtAdjust);
    }
    DataTrackingPut(526, "key526", data);
}

void DataTrackingKey527(bool isMultiColor, int64_t startTimestamp, int64_t completeTimestamp, int64_t printDuration,
                        int filamentUsed, int filamentTotalEstimated, int filamentWeightTotal, int totalLayersPrinted)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    add_bool(data, "is_multi_color", isMultiColor);
    add_int64(data, "start_timestamp", startTimestamp);
    add_int64(data, "complete_timestamp", completeTimestamp);
    add_int64(data, "print_duration", printDuration);
    add_int(data, "filament_used", filamentUsed);
    add_int(data, "filament_total_estimated", filamentTotalEstimated);
    add_int(data, "filament_weight_total", filamentWeightTotal);
    add_int(data, "total_layers_printed", totalLayersPrinted);
    DataTrackingPut(527, "key527", data);
}

void DataTrackingKey528(const char *terminateReason, bool isMultiColor, int64_t startTimestamp,
                        int64_t completeTimestamp, int64_t printDuration, int filamentUsed, int filamentTotalEstimated,
                        int filamentWeightTotal, int totalLayersPrinted)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    if (terminateReason == NULL) {
        return;
    }
    add_string(data, "terminate_reason", terminateReason);
    add_bool(data, "is_multi_color", isMultiColor);
    add_int64(data, "start_timestamp", startTimestamp);
    add_int64(data, "complete_timestamp", completeTimestamp);
    add_int64(data, "print_duration", printDuration);
    add_int(data, "filament_used", filamentUsed);
    add_int(data, "filament_total_estimated", filamentTotalEstimated);
    add_int(data, "filament_weight_total", filamentWeightTotal);
    add_int(data, "total_layers_printed", totalLayersPrinted);
    DataTrackingPut(528, "key528", data);
}

void DataTrackingKey529(const char *warningType, const char *warningDescription, int64_t warningTimestamp,
                        const char *warningLevel)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    if (warningType == NULL) {
        return;
    }
    add_string(data, "warning_type", warningType);
    if (warningDescription != NULL) {
        add_string(data, "warning_description", warningDescription);
    }
    add_int64(data, "warning_timestamp", warningTimestamp);
    if (warningLevel == NULL) {
        return;
    }
    add_string(data, "warning_level", warningLevel);
    DataTrackingPut(529, "key529", data);
}

void DataTrackingKey530(const char *actionType, int fromValue, int toValue, int64_t adjustTimestamp,
                        float progressAtAdjust)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_string(data, "print_id", DataTrackingPrintId());
    if (actionType == NULL) {
        return;
    }
    add_string(data, "action_type", actionType);
    add_int(data, "from_value", fromValue);
    add_int(data, "to_value", toValue);
    add_int64(data, "adjust_timestamp", adjustTimestamp);
    if (progressAtAdjust >= 0.0f) {
        add_float(data, "progress_at_adjust", progressAtAdjust);
    }
    DataTrackingPut(530, "key530", data);
}

void DataTrackingKey531(const char *cxcloudUser, const char *calibrationType, const char *result,
                        float averageDeviation, float maxDeviation, int64_t calibrationDuration, int precisionQualified)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (calibrationType == NULL) {
        return;
    }
    add_string(data, "calibration_type", calibrationType);
    if (result == NULL) {
        return;
    }
    add_string(data, "result", result);
    add_float(data, "average_deviation", averageDeviation);
    add_float(data, "max_deviation", maxDeviation);
    add_int64(data, "calibration_duration", calibrationDuration);
    if (precisionQualified >= 0) {
        add_flag(data, "precision_qualified", precisionQualified);
    }
    DataTrackingPut(531, "key531", data);
}

void DataTrackingKey532(const char *cxcloudUser, const char *calibrationType, const char *result, float targetTension,
                        float actualTension, int64_t calibrationDuration)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (calibrationType == NULL) {
        return;
    }
    add_string(data, "calibration_type", calibrationType);
    if (result == NULL) {
        return;
    }
    add_string(data, "result", result);
    add_float(data, "target_tension", targetTension);
    add_float(data, "actual_tension", actualTension);
    add_int64(data, "calibration_duration", calibrationDuration);
    DataTrackingPut(532, "key532", data);
}

void DataTrackingKey533(const char *cxcloudUser, const char *calibrationType, const char *result, int curCount,
                        float cutSuccessRate, int64_t calibrationDuration)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (calibrationType == NULL) {
        return;
    }
    add_string(data, "calibration_type", calibrationType);
    if (result == NULL) {
        return;
    }
    add_string(data, "result", result);
    add_int(data, "cur_count", curCount);
    if (cutSuccessRate >= 0.0f) {
        add_float(data, "cut_success_rate", cutSuccessRate);
    }
    add_int64(data, "calibration_duration", calibrationDuration);
    DataTrackingPut(533, "key533", data);
}

void DataTrackingKey534(const char *cxcloudUser, const char *calibrationType, const char *result, float vibrationBefore,
                        float vibrationAfter, int64_t calibrationDuration)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (calibrationType == NULL) {
        return;
    }
    add_string(data, "calibration_type", calibrationType);
    if (result == NULL) {
        return;
    }
    add_string(data, "result", result);
    add_float(data, "vibration_before", vibrationBefore);
    add_float(data, "vibration_after", vibrationAfter);
    add_int64(data, "calibration_duration", calibrationDuration);
    DataTrackingPut(534, "key534", data);
}

void DataTrackingKey535(const char *cxcloudUser, const char *result, float offsetX, float offsetY, float offsetZ,
                        int64_t calibrationDuration)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (result == NULL) {
        return;
    }
    add_string(data, "result", result);
    add_float(data, "offset_x", offsetX);
    add_float(data, "offset_y", offsetY);
    add_float(data, "offset_z", offsetZ);
    add_int64(data, "calibration_duration", calibrationDuration);
    DataTrackingPut(535, "key535", data);
}

void DataTrackingKey536(const char *cxcloudUser, const char *resetOption, const char *resetResult,
                        int64_t resetDuration)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (resetOption == NULL) {
        return;
    }
    add_string(data, "reset_option", resetOption);
    if (resetResult == NULL) {
        return;
    }
    add_string(data, "reset_result", resetResult);
    add_int64(data, "reset_duration", resetDuration);
    DataTrackingPut(536, "key536", data);
}

void DataTrackingKey537(const char *cxcloudUser, const char *tuningType, float targetTempNozzle, float targetTempBed,
                        const char *tuningResult, int64_t tuningDuration, const char *triggerSource, float kpValue,
                        float kiValue, float kdValue)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (tuningType == NULL) {
        return;
    }
    add_string(data, "tuning_type", tuningType);
    add_float(data, "target_temp_nozzle", targetTempNozzle);
    add_float(data, "target_temp_bed", targetTempBed);
    if (tuningResult == NULL) {
        return;
    }
    add_string(data, "tuning_result", tuningResult);
    add_int64(data, "tuning_duration", tuningDuration);
    if (triggerSource == NULL) {
        return;
    }
    add_string(data, "trigger_source", triggerSource);
    add_float(data, "kp_value", kpValue);
    add_float(data, "ki_value", kiValue);
    add_float(data, "kd_value", kdValue);
    DataTrackingPut(537, "key537", data);
}

void DataTrackingKey538(const char *cxcloudUser, const char *axis, const char *direction, float moveDistance,
                        const char *moveMode, const char *entrySource, float currentPositionX, float currentPositionY,
                        float currentPositionZ)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (axis == NULL) {
        return;
    }
    add_string(data, "axis", axis);
    if (direction == NULL) {
        return;
    }
    add_string(data, "direction", direction);
    add_float(data, "move_distance", moveDistance);
    if (moveMode == NULL) {
        return;
    }
    add_string(data, "move_mode", moveMode);
    if (entrySource == NULL) {
        return;
    }
    add_string(data, "entry_source", entrySource);
    add_float(data, "current_position_x", currentPositionX);
    add_float(data, "current_position_y", currentPositionY);
    add_float(data, "current_position_z", currentPositionZ);
    DataTrackingPut(538, "key538", data);
}

void DataTrackingKey539(const char *autoResult, const char *autoAction, int retryCount, int64_t handlingDuration)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (autoResult == NULL) {
        return;
    }
    add_string(data, "auto_result", autoResult);
    if (autoAction == NULL) {
        return;
    }
    add_string(data, "auto_action", autoAction);
    add_int(data, "retry_count", retryCount);
    add_int64(data, "handling_duration", handlingDuration);
    DataTrackingPut(539, "key539", data);
}

void DataTrackingKey540(const char *manualResult, const char *manualAction, int64_t handlingDuration,
                        const char *entrySource)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (manualResult == NULL) {
        return;
    }
    add_string(data, "manual_result", manualResult);
    if (manualAction == NULL) {
        return;
    }
    add_string(data, "manual_action", manualAction);
    add_int64(data, "handling_duration", handlingDuration);
    if (entrySource == NULL) {
        return;
    }
    add_string(data, "entry_source", entrySource);
    DataTrackingPut(540, "key540", data);
}

void DataTrackingKey541(const char *cxcloudUser, const char *faultType, const char *faultDescription,
                        bool hasScreenshot, bool hasLogAttached, const char *submitMethod, const char *submitResult)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (faultType == NULL) {
        return;
    }
    add_string(data, "fault_type", faultType);
    if (faultDescription == NULL) {
        return;
    }
    add_string(data, "fault_description", faultDescription);
    add_bool(data, "has_screenshot", hasScreenshot);
    add_bool(data, "has_log_attached", hasLogAttached);
    if (submitMethod == NULL) {
        return;
    }
    add_string(data, "submit_method", submitMethod);
    if (submitResult == NULL) {
        return;
    }
    add_string(data, "submit_result", submitResult);
    DataTrackingPut(541, "key541", data);
}

void DataTrackingKey542(const char *recoveryStatus, const char *recoverySource, int64_t recoveryDuration,
                        const char *confirmMethod, const char *deviceStatus)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (recoveryStatus == NULL) {
        return;
    }
    add_string(data, "recovery_status", recoveryStatus);
    if (recoverySource == NULL) {
        return;
    }
    add_string(data, "recovery_source", recoverySource);
    add_int64(data, "recovery_duration", recoveryDuration);
    if (confirmMethod == NULL) {
        return;
    }
    add_string(data, "confirm_method", confirmMethod);
    if (deviceStatus == NULL) {
        return;
    }
    add_string(data, "device_status", deviceStatus);
    DataTrackingPut(542, "key542", data);
}

void DataTrackingKey543(const char *cxcloudUser, const char *exportTarget, const char *logType,
                        const char *exportResult, const char *entrySource, int fileCount, float totalSizeMb,
                        int64_t exportDuration, int clearAfterExport)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (exportTarget == NULL) {
        return;
    }
    add_string(data, "export_target", exportTarget);
    if (logType == NULL) {
        return;
    }
    add_string(data, "log_type", logType);
    if (exportResult == NULL) {
        return;
    }
    add_string(data, "export_result", exportResult);
    if (entrySource == NULL) {
        return;
    }
    add_string(data, "entry_source", entrySource);
    if (fileCount >= 0) {
        add_int(data, "file_count", fileCount);
    }
    if (totalSizeMb >= 0.0f) {
        add_float(data, "total_size_mb", totalSizeMb);
    }
    if (exportDuration >= 0) {
        add_int64(data, "export_duration", exportDuration);
    }
    if (clearAfterExport >= 0) {
        add_flag(data, "clear_after_export", clearAfterExport);
    }
    DataTrackingPut(543, "key543", data);
}

void DataTrackingKey544(const char *cxcloudUser, const char *documentType, const char *documentId,
                        const char *entrySource, const char *documentTitle, int64_t viewingDuration,
                        const char *linkedFaultType)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (documentType == NULL) {
        return;
    }
    add_string(data, "document_type", documentType);
    if (documentId == NULL) {
        return;
    }
    add_string(data, "document_id", documentId);
    if (entrySource == NULL) {
        return;
    }
    add_string(data, "entry_source", entrySource);
    if (documentTitle != NULL) {
        add_string(data, "document_title", documentTitle);
    }
    if (viewingDuration >= 0) {
        add_int64(data, "viewing_duration", viewingDuration);
    }
    if (linkedFaultType != NULL) {
        add_string(data, "linked_fault_type", linkedFaultType);
    }
    DataTrackingPut(544, "key544", data);
}

void DataTrackingKey545(const char *cxcloudUser, const char *action, const char *entrySource, int64_t joinTimestamp,
                        const char *previousStatus)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (action == NULL) {
        return;
    }
    add_string(data, "action", action);
    if (entrySource == NULL) {
        return;
    }
    add_string(data, "entry_source", entrySource);
    add_int64(data, "join_timestamp", joinTimestamp);
    if (previousStatus == NULL) {
        return;
    }
    add_string(data, "previous_status", previousStatus);
    DataTrackingPut(545, "key545", data);
}

void DataTrackingKey546(const char *cxcloudUser, bool isEnabled, const char *toggleSource, const char *cameraId,
                        const char *cameraStatus, int chamberLightOn)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    add_bool(data, "is_enabled", isEnabled);
    if (toggleSource == NULL) {
        return;
    }
    add_string(data, "toggle_source", toggleSource);
    if (cameraId != NULL) {
        add_string(data, "camera_id", cameraId);
    }
    if (cameraStatus != NULL) {
        add_string(data, "camera_status", cameraStatus);
    }
    if (chamberLightOn >= 0) {
        add_flag(data, "chamber_light_on", chamberLightOn);
    }
    DataTrackingPut(546, "key546", data);
}

void DataTrackingKey547(const char *cxcloudUser, const char *sensitivityMode, const char *previousMode,
                        const char *changeSource)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cxcloudUser == NULL) {
        return;
    }
    add_string(data, "cxcloud_user", cxcloudUser);
    if (sensitivityMode == NULL) {
        return;
    }
    add_string(data, "sensitivity_mode", sensitivityMode);
    if (previousMode == NULL) {
        return;
    }
    add_string(data, "previous_mode", previousMode);
    if (changeSource == NULL) {
        return;
    }
    add_string(data, "change_source", changeSource);
    DataTrackingPut(547, "key547", data);
}

void DataTrackingKey548(const char *printId, const char *cameraId, const char *triggerSource, const char *detectionType,
                        const char *cameraResolution, int cameraFps, int chamberLightOn)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (printId == NULL) {
        return;
    }
    add_string(data, "print_id", printId);
    if (cameraId == NULL) {
        return;
    }
    add_string(data, "camera_id", cameraId);
    if (triggerSource == NULL) {
        return;
    }
    add_string(data, "trigger_source", triggerSource);
    if (detectionType == NULL) {
        return;
    }
    add_string(data, "detection_type", detectionType);
    if (cameraResolution != NULL) {
        add_string(data, "camera_resolution", cameraResolution);
    }
    if (cameraFps > 0) {
        add_int(data, "camera_fps", cameraFps);
    }
    if (chamberLightOn >= 0) {
        add_flag(data, "chamber_light_on", chamberLightOn);
    }
    DataTrackingPut(548, "key548", data);
}

void DataTrackingKey549(const char *printId, const char *detectionResult, const char *const *abnormalTypes,
                        int abnormalTypesCount, float confidenceScore, int detectionLayer, int64_t detectionDuration,
                        const char *cameraId, const char *snapshotId, int chamberLightOn)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (printId == NULL) {
        return;
    }
    add_string(data, "print_id", printId);
    if (detectionResult == NULL) {
        return;
    }
    add_string(data, "detection_result", detectionResult);
    if (abnormalTypes != NULL) {
        add_strings(data, "abnormal_types", abnormalTypes, abnormalTypesCount);
    }
    if (confidenceScore >= 0.0f) {
        add_float(data, "confidence_score", confidenceScore);
    }
    if (detectionLayer >= 0) {
        add_int(data, "detection_layer", detectionLayer);
    }
    if (detectionDuration >= 0) {
        add_int64(data, "detection_duration", detectionDuration);
    }
    if (cameraId != NULL) {
        add_string(data, "camera_id", cameraId);
    }
    if (snapshotId != NULL) {
        add_string(data, "snapshot_id", snapshotId);
    }
    if (chamberLightOn >= 0) {
        add_flag(data, "chamber_light_on", chamberLightOn);
    }
    DataTrackingPut(549, "key549", data);
}

void DataTrackingKey550(const char *printId, const char *abnormalType, const char *userAction, int64_t reactionDuration,
                        const char *actionSource, int chamberLightOn)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (printId == NULL) {
        return;
    }
    add_string(data, "print_id", printId);
    if (abnormalType == NULL) {
        return;
    }
    add_string(data, "abnormal_type", abnormalType);
    if (userAction == NULL) {
        return;
    }
    add_string(data, "user_action", userAction);
    add_int64(data, "reaction_duration", reactionDuration);
    if (actionSource == NULL) {
        return;
    }
    add_string(data, "action_source", actionSource);
    if (chamberLightOn >= 0) {
        add_flag(data, "chamber_light_on", chamberLightOn);
    }
    DataTrackingPut(550, "key550", data);
}

void DataTrackingKey551(const char *faultType, const char *cameraId, int64_t recoveryDuration,
                        const char *recoveryAction, int64_t recoveryTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (faultType == NULL) {
        return;
    }
    add_string(data, "fault_type", faultType);
    if (cameraId == NULL) {
        return;
    }
    add_string(data, "camera_id", cameraId);
    add_int64(data, "recovery_duration", recoveryDuration);
    if (recoveryAction == NULL) {
        return;
    }
    add_string(data, "recovery_action", recoveryAction);
    add_int64(data, "recovery_timestamp", recoveryTimestamp);
    DataTrackingPut(551, "key551", data);
}

void DataTrackingKey552(const char *currentVersion, const char *availableVersion, int64_t receivedTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (currentVersion == NULL) {
        return;
    }
    add_string(data, "current_version", currentVersion);
    if (availableVersion == NULL) {
        return;
    }
    add_string(data, "available_version", availableVersion);
    add_int64(data, "received_timestamp", receivedTimestamp);
    DataTrackingPut(552, "key552", data);
}

void DataTrackingKey553(const char *testResult, const char *currentVersion, const char *newVersion,
                        const char *updateMethod, int64_t updateDuration, int64_t startTimestamp,
                        int64_t completeTimestamp, bool isManual)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (testResult == NULL) {
        return;
    }
    add_string(data, "test_result", testResult);
    if (currentVersion == NULL) {
        return;
    }
    add_string(data, "current_version", currentVersion);
    if (newVersion == NULL) {
        return;
    }
    add_string(data, "new_version", newVersion);
    if (updateMethod == NULL) {
        return;
    }
    add_string(data, "update_method", updateMethod);
    add_int64(data, "update_duration", updateDuration);
    add_int64(data, "start_timestamp", startTimestamp);
    add_int64(data, "complete_timestamp", completeTimestamp);
    add_bool(data, "is_manual", isManual);
    DataTrackingPut(553, "key553", data);
}

void DataTrackingKey554(const char *currentVersion, const char *rollbackVersion, const char *testResult,
                        int64_t rollbackDuration, int64_t startTimestamp, int64_t completeTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (currentVersion == NULL) {
        return;
    }
    add_string(data, "current_version", currentVersion);
    if (rollbackVersion == NULL) {
        return;
    }
    add_string(data, "rollback_version", rollbackVersion);
    if (testResult == NULL) {
        return;
    }
    add_string(data, "test_result", testResult);
    add_int64(data, "rollback_duration", rollbackDuration);
    add_int64(data, "start_timestamp", startTimestamp);
    add_int64(data, "complete_timestamp", completeTimestamp);
    DataTrackingPut(554, "key554", data);
}

void DataTrackingKey555(int64_t sleepTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_int64(data, "sleep_timestamp", sleepTimestamp);
    DataTrackingPut(555, "key555", data);
}

void DataTrackingKey556(const char *wakeupReason, int64_t wakeupTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (wakeupReason == NULL) {
        return;
    }
    add_string(data, "wakeup_reason", wakeupReason);
    add_int64(data, "wakeup_timestamp", wakeupTimestamp);
    DataTrackingPut(556, "key556", data);
}

static const char *ConnectionText(TrackingConnection status)
{
    switch (status) {
    case TRACKING_CONNECTION_CONNECTING:
        return "connecting";
    case TRACKING_CONNECTION_SUCCESS:
        return "success";
    case TRACKING_CONNECTION_FAILED:
        return "failed";
    case TRACKING_CONNECTION_REMOVED:
        return "removed";
    }
    return NULL;
}

void DataTrackingKey557(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, const char *const *cfsFirmwareVersion, int cfsFirmwareVersionCount,
                        const char *dryingFirmwareVersion, TrackingConnection connectionStatus,
                        int64_t connectionDurationMs, int64_t installTimestamp, int64_t removeTimestamp,
                        int cascadePosition)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    if (cfsFirmwareVersion == NULL) {
        return;
    }
    add_strings(data, "cfs_firmware_version", cfsFirmwareVersion, cfsFirmwareVersionCount);
    if (dryingFirmwareVersion != NULL) {
        add_string(data, "drying_firmware_version", dryingFirmwareVersion);
    }
    const char *text = ConnectionText(connectionStatus);
    add_string(data, "connection_status", text);
    if (connectionDurationMs > 0) {
        add_int64(data, "connection_duration_ms", connectionDurationMs);
    }
    if (installTimestamp > 0) {
        add_int64(data, "install_timestamp", installTimestamp);
    }
    if (removeTimestamp > 0) {
        add_int64(data, "remove_timestamp", removeTimestamp);
    }
    if (cascadePosition > 0) {
        add_int(data, "cascade_position", cascadePosition);
    }
    DataTrackingPut(557, "key557", data);
}

/* 0x133610: nothing calls it */
const char *ActionText(TrackingAction action)
{
    switch (action) {
    case TRACKING_ACTION_LOAD:
        return "load";
    case TRACKING_ACTION_UNLOAD:
        return "unload";
    case TRACKING_ACTION_AUTO_FEED:
        return "auto_feed";
    }
    return NULL;
}

void DataTrackingKey558(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, int slotId, const char *actionType, TrackingResult testResult,
                        const char *filamentType, const char *filamentColor, const char *identificationMethod,
                        TrackingResult feedStatus, int64_t feedCompletedTime)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    if (slotId <= 0) {
        return;
    }
    add_int(data, "slot_id", slotId);
    if (actionType == NULL) {
        return;
    }
    add_string(data, "action_type", actionType);
    const char *testResultText = ResultText(testResult);
    if (testResultText == NULL) {
        return;
    }
    add_string(data, "test_result", testResultText);
    if (filamentType == NULL) {
        return;
    }
    add_string(data, "filament_type", filamentType);
    if (filamentColor == NULL) {
        return;
    }
    add_string(data, "filament_color", filamentColor);
    if (identificationMethod == NULL) {
        return;
    }
    add_string(data, "identification_method", identificationMethod);
    const char *feedStatusText = ResultText(feedStatus);
    if (feedStatusText != NULL) {
        add_string(data, "feed_status", feedStatusText);
    }
    if (feedCompletedTime > 0) {
        add_int64(data, "feed_completed_time", feedCompletedTime);
    }
    DataTrackingPut(558, "key558", data);
}

void DataTrackingKey559(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, int channelId, const char *triggerType, const char *printId,
                        const char *filamentId, const char *filamentBrand, const char *filamentName,
                        const char *filamentType, const char *filamentColor, float remainingWeight, float usedWeight,
                        float usedLengthMm, int usageCount, bool isRfid)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    add_int(data, "channel_id", channelId);
    if (triggerType == NULL) {
        return;
    }
    add_string(data, "trigger_type", triggerType);
    if (printId != NULL) {
        add_string(data, "print_id", printId);
    }
    if (filamentId == NULL) {
        return;
    }
    add_string(data, "filament_id", filamentId);
    if (filamentBrand == NULL) {
        return;
    }
    add_string(data, "filament_brand", filamentBrand);
    if (filamentName != NULL) {
        add_string(data, "filament_name", filamentName);
    }
    if (filamentType == NULL) {
        return;
    }
    add_string(data, "filament_type", filamentType);
    if (filamentColor == NULL) {
        return;
    }
    add_string(data, "filament_color", filamentColor);
    add_float(data, "remaining_weight", remainingWeight);
    add_float(data, "used_weight", usedWeight);
    if (usedLengthMm >= 0.0f) {
        add_float(data, "used_length_mm", usedLengthMm);
    }
    if (usageCount >= 0) {
        add_int(data, "usage_count", usageCount);
    }
    add_bool(data, "is_rfid", isRfid);
    DataTrackingPut(559, "key559", data);
}

void DataTrackingKey560(const char *const *cfsBoxSn, int cfsBoxSnCount, int channelId, int threshold,
                        int remainingPercent, float remainingWeightG, const char *filamentType,
                        const char *filamentColor, const char *latestPrintId)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    add_int(data, "channel_id", channelId);
    add_int(data, "threshold", threshold);
    add_int(data, "remaining_percent", remainingPercent);
    add_float(data, "remaining_weight_g", remainingWeightG);
    if (filamentType == NULL) {
        return;
    }
    add_string(data, "filament_type", filamentType);
    if (filamentColor == NULL) {
        return;
    }
    add_string(data, "filament_color", filamentColor);
    if (latestPrintId != NULL) {
        add_string(data, "latest_print_id", latestPrintId);
    }
    DataTrackingPut(560, "key560", data);
}

static const char *CompartmentText(TrackingCompartment compartment)
{
    switch (compartment) {
    case TRACKING_COMPARTMENT_LEFT:
        return "l";
    case TRACKING_COMPARTMENT_RIGHT:
        return "r";
    case TRACKING_COMPARTMENT_BOTH:
        return "both";
    }
    return NULL;
}

static const char *DryModeText(TrackingDryMode mode)
{
    switch (mode) {
    case TRACKING_DRY_MODE_WHILE_PRINTING:
        return "while_printing";
    case TRACKING_DRY_MODE_DEEP_DRY:
        return "deep_dry";
    case TRACKING_DRY_MODE_AUTO_DEHUMIDIFICATION:
        return "auto_dehumidification";
    case TRACKING_DRY_MODE_OFF:
        return "off";
    }
    return NULL;
}

static const char *DryPhaseText(TrackingDryPhase phase)
{
    switch (phase) {
    case TRACKING_DRY_PHASE_HEATING:
        return "heating";
    case TRACKING_DRY_PHASE_HOLDING:
        return "holding";
    case TRACKING_DRY_PHASE_COOLING:
        return "cooling";
    case TRACKING_DRY_PHASE_IDLE:
        return "idle";
    }
    return NULL;
}

void DataTrackingKey561(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, TrackingCompartment dryingCompartment, TrackingDryMode dryingMode,
                        int dryingTemperatureC, int targetHumidityPercent, int dryingDurationMin,
                        const char *desiccantStatus, int currentTempC, int currentHumidityPercent, int64_t setTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    const char *dryingCompartmentText = CompartmentText(dryingCompartment);
    if (dryingCompartmentText == NULL) {
        return;
    }
    add_string(data, "drying_compartment", dryingCompartmentText);
    const char *dryingModeText = DryModeText(dryingMode);
    if (dryingModeText == NULL) {
        return;
    }
    add_string(data, "drying_mode", dryingModeText);
    if (dryingTemperatureC > 0) {
        add_int(data, "drying_temperature_c", dryingTemperatureC);
    }
    if (targetHumidityPercent > 0) {
        add_int(data, "target_humidity_percent", targetHumidityPercent);
    }
    if (dryingDurationMin > 0) {
        add_int(data, "drying_duration_min", dryingDurationMin);
    }
    if (desiccantStatus == NULL) {
        return;
    }
    add_string(data, "desiccant_status", desiccantStatus);
    if (currentTempC > 0) {
        add_int(data, "current_temp_c", currentTempC);
    }
    if (currentHumidityPercent > 0) {
        add_int(data, "current_humidity_percent", currentHumidityPercent);
    }
    add_int64(data, "set_timestamp", setTimestamp);
    DataTrackingPut(561, "key561", data);
}

void DataTrackingKey562(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, TrackingCompartment dryingCompartment, TrackingDryMode dryingMode,
                        TrackingDryPhase dryingPhase, int currentTempC, int targetTempC, int targetHumidityPercent,
                        int currentHumidityPercent, int elapsedMin, int remainingMin, bool isHeaterActive,
                        int reportIntervalMin)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    const char *dryingCompartmentText = CompartmentText(dryingCompartment);
    if (dryingCompartmentText == NULL) {
        return;
    }
    add_string(data, "drying_compartment", dryingCompartmentText);
    const char *dryingModeText = DryModeText(dryingMode);
    if (dryingModeText == NULL) {
        return;
    }
    add_string(data, "drying_mode", dryingModeText);
    const char *dryingPhaseText = DryPhaseText(dryingPhase);
    if (dryingPhaseText == NULL) {
        return;
    }
    add_string(data, "drying_phase", dryingPhaseText);
    add_int(data, "current_temp_c", currentTempC);
    add_int(data, "target_temp_c", targetTempC);
    if (targetHumidityPercent > 0) {
        add_int(data, "target_humidity_percent", targetHumidityPercent);
    }
    if (currentHumidityPercent > 0) {
        add_int(data, "current_humidity_percent", currentHumidityPercent);
    }
    add_int(data, "elapsed_min", elapsedMin);
    if (remainingMin > 0) {
        add_int(data, "remaining_min", remainingMin);
    }
    add_bool(data, "is_heater_active", isHeaterActive);
    add_int(data, "report_interval_min", reportIntervalMin);
    DataTrackingPut(562, "key562", data);
}

void DataTrackingKey563(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, TrackingCompartment dryingCompartment, TrackingDryMode dryingMode,
                        TrackingResult testResult, int totalDurationMin, float avgTempC, float maxTempC,
                        int initialHumidityPercent, int finalHumidityPercent, int humidityReductionPercent,
                        int pauseCount, int totalPauseDurationMin, int powerConsumptionWh, int64_t completeTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    const char *dryingCompartmentText = CompartmentText(dryingCompartment);
    if (dryingCompartmentText == NULL) {
        return;
    }
    add_string(data, "drying_compartment", dryingCompartmentText);
    const char *dryingModeText = DryModeText(dryingMode);
    if (dryingModeText == NULL) {
        return;
    }
    add_string(data, "drying_mode", dryingModeText);
    const char *testResultText = ResultText(testResult);
    if (testResultText == NULL) {
        return;
    }
    add_string(data, "test_result", testResultText);
    add_int(data, "total_duration_min", totalDurationMin);
    if (avgTempC >= 0.0f) {
        add_float(data, "avg_temp_c", avgTempC);
    }
    if (maxTempC >= 0.0f) {
        add_float(data, "max_temp_c", maxTempC);
    }
    add_int(data, "initial_humidity_percent", initialHumidityPercent);
    add_int(data, "final_humidity_percent", finalHumidityPercent);
    if (humidityReductionPercent >= 0) {
        add_int(data, "humidity_reduction_percent", humidityReductionPercent);
    }
    if (pauseCount >= 0) {
        add_int(data, "pause_count", pauseCount);
    }
    if (totalPauseDurationMin >= 0) {
        add_int(data, "total_pause_duration_min", totalPauseDurationMin);
    }
    if (powerConsumptionWh >= 0) {
        add_int(data, "power_consumption_wh", powerConsumptionWh);
    }
    add_int64(data, "complete_timestamp", completeTimestamp);
    DataTrackingPut(563, "key563", data);
}

void DataTrackingKey564(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, bool isAutoRefillEnabled, const char *refillPriority, int64_t setTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    add_bool(data, "is_auto_refill_enabled", isAutoRefillEnabled);
    if (refillPriority == NULL) {
        return;
    }
    add_string(data, "refill_priority", refillPriority);
    add_int64(data, "set_timestamp", setTimestamp);
    DataTrackingPut(564, "key564", data);
}

void DataTrackingKey565(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, int sourceChannelId, int targetChannelId, const char *filamentType,
                        const char *filamentColor, const char *testResult, const char *failReason, int refillDurationMs,
                        const char *printId, int64_t triggerTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    add_int(data, "source_channel_id", sourceChannelId);
    add_int(data, "target_channel_id", targetChannelId);
    if (filamentType == NULL) {
        return;
    }
    add_string(data, "filament_type", filamentType);
    if (filamentColor == NULL) {
        return;
    }
    add_string(data, "filament_color", filamentColor);
    if (testResult == NULL) {
        return;
    }
    add_string(data, "test_result", testResult);
    if (failReason == NULL) {
        return;
    }
    add_string(data, "fail_reason", failReason);
    if (refillDurationMs >= 0) {
        add_int(data, "refill_duration_ms", refillDurationMs);
    }
    if (printId == NULL) {
        return;
    }
    add_string(data, "print_id", printId);
    add_int64(data, "trigger_timestamp", triggerTimestamp);
    DataTrackingPut(565, "key565", data);
}

void DataTrackingKey566(const char *const *cfsBoxSn, int cfsBoxSnCount, const char *const *cfsBoxType,
                        int cfsBoxTypeCount, const char *dryingCompartment, const char *dryingMode,
                        const char *dryingPhase, const char *action, int currentTempC, int currentHumidityPercent,
                        int elapsedMin, int pauseCount, int64_t actionTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (cfsBoxSn == NULL) {
        return;
    }
    add_strings(data, "cfs_box_sn", cfsBoxSn, cfsBoxSnCount);
    if (cfsBoxType == NULL) {
        return;
    }
    add_strings(data, "cfs_box_type", cfsBoxType, cfsBoxTypeCount);
    if (dryingCompartment == NULL) {
        return;
    }
    add_string(data, "drying_compartment", dryingCompartment);
    if (dryingMode == NULL) {
        return;
    }
    add_string(data, "drying_mode", dryingMode);
    if (dryingPhase == NULL) {
        return;
    }
    add_string(data, "drying_phase", dryingPhase);
    if (action == NULL) {
        return;
    }
    add_string(data, "action", action);
    if (currentTempC > 0) {
        add_int(data, "current_temp_c", currentTempC);
    }
    if (currentHumidityPercent > 0) {
        add_int(data, "current_humidity_percent", currentHumidityPercent);
    }
    if (elapsedMin > 0) {
        add_int(data, "elapsed_min", elapsedMin);
    }
    add_int(data, "pause_count", pauseCount);
    add_int64(data, "action_timestamp", actionTimestamp);
    DataTrackingPut(566, "key566", data);
}

void DataTrackingKey581(const char *action, int64_t actionTimestamp, const char *dialogSource)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (action == NULL) {
        return;
    }
    add_string(data, "action", action);
    add_int64(data, "action_timestamp", actionTimestamp);
    if (dialogSource == NULL) {
        return;
    }
    add_string(data, "dialog_source", dialogSource);
    DataTrackingPut(581, "key581", data);
}

void DataTrackingKey582(const char *result, int64_t formatDurationMs, const char *errorCode, const char *errorMessage,
                        int lastFormatIntervalMinutes, int64_t formatTimestamp)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    if (result == NULL) {
        return;
    }
    add_string(data, "result", result);
    add_int64(data, "format_duration_ms", formatDurationMs);
    if (errorCode != NULL) {
        add_string(data, "error_code", errorCode);
    }
    if (errorMessage != NULL) {
        add_string(data, "error_message", errorMessage);
    }
    if (lastFormatIntervalMinutes >= 0) {
        add_int(data, "last_format_interval_minutes", lastFormatIntervalMinutes);
    }
    add_int64(data, "format_timestamp", formatTimestamp);
    DataTrackingPut(582, "key582", data);
}

void DataTrackingKey583(int64_t viewTimestamp, bool cardPresent, const char *pageEntry, const char *sessionId)
{
    struct json_object *data = json_object_new_object();
    if (data == NULL) {
        return;
    }
    add_int64(data, "view_timestamp", viewTimestamp);
    add_bool(data, "card_present", cardPresent);
    if (pageEntry == NULL) {
        return;
    }
    add_string(data, "page_entry", pageEntry);
    if (sessionId != NULL) {
        add_string(data, "session_id", sessionId);
    }
    DataTrackingPut(583, "key583", data);
}
