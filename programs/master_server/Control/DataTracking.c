/* Print data tracking records (key608, key610, key701, key703, key705-key707, key709, key710, key713, key714):
 * master-server 1.1.8.0's Control/DataTracking.c (0xe1528-0xe5bf8), 1:1 reference in stock's function order. GPLv3. */
#define _GNU_SOURCE
#include "DataTracking.h"

#include <ctype.h>
#include <json-c/json.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "DataTrackingPrintControl.h"
#include "DataTrackingUtils.h"
#include "FileManager.h"
#include "MaterialDetect.h"
#include "PrintControl.h"
#include "SaveFile.h"
#include "common.h"
#include "logc.h"

/* 0xafa34 [0xad010]: a new record {reqId, code, dn, data}; takes data's reference. Stock's callers see no declaration,
 * so an integer (DataTrackingUtils.c). */
intptr_t DataTrackingNewRecord(struct json_object *data, const char *code);

static pthread_mutex_t dataTrackingMutex = PTHREAD_MUTEX_INITIALIZER;
static json_object *key701Job;
static json_object *errorCodes;
static json_object *tnnMap;
static json_object *uuidMap;
static json_object *modifyData;
static pthread_mutex_t captureMutex = PTHREAD_MUTEX_INITIALIZER;
static bool captureRunning;
static int lastCaptureTime;
static int printLayer;
static unsigned int printNumber;
static uint64_t lastEnvTime;

static void DataTrackingKey705(void);

static void DataTrackingStrToLower(const char *src, char *dst, size_t size)
{
    size_t i;

    if (dst == NULL || size == 0)
        return;
    dst[0] = '\0';
    if (src == NULL || *src == '\0')
        return;
    for (i = 0; src[i] != '\0' && i + 1 < size; i++)
        dst[i] = tolower((unsigned char)src[i]);
    dst[i] = '\0';
}

static void ClearMotorMergeCache(void)
{
    logcImpl(1, "Control/DataTracking.c:48", "DataTracking: ClearMotorMergeCache");
    if (uuidMap != NULL) {
        json_object_put(uuidMap);
        uuidMap = NULL;
    }
    if (modifyData != NULL) {
        json_object_put(modifyData);
        modifyData = NULL;
    }
}

static void BuildUuidHexFromIntArray(json_object *array, char *out, size_t size, bool upper)
{
    size_t pos;
    int i;
    int len;
    json_object *item;
    int value;
    int n;

    if (out == NULL || size == 0)
        return;
    out[0] = '\0';
    if (array == NULL || !json_object_is_type(array, json_type_array))
        return;
    len = json_object_array_length(array);
    logcImpl(1, "Control/DataTracking.c:67", "DataTracking: BuildUuidHexFromIntArray len=%d", len);
    pos = 0;
    for (i = 0; i < len; i++) {
        item = json_object_array_get_idx(array, i);
        if (item == NULL || !json_object_is_type(item, json_type_int))
            continue;
        if (pos + 2 >= size)
            return;
        value = json_object_get_int(item);
        n = snprintf(out + pos, size - pos, upper ? "%02X" : "%02x", value & 0xff);
        if (n <= 0)
            return;
        pos += n;
        if (pos + 1 >= size)
            return;
    }
}

static void MergeMotorDataAndUpload(void)
{
    json_object *merged;
    json_object *uuid;
    const char *uuidText;
    json_object *param;
    json_object *item;
    json_object *stepperValue;
    json_object *data;
    json_object *record;

    logcImpl(1, "Control/DataTracking.c:89", "DataTracking: MergeMotorDataAndUpload enter (uuidMap=%s, modifyData=%s)",
             uuidMap != NULL ? "Y" : "N", modifyData != NULL ? "Y" : "N");
    if (uuidMap == NULL || modifyData == NULL)
        return;
    if (!json_object_is_type(uuidMap, json_type_object))
        return;
    if (!json_object_is_type(modifyData, json_type_object))
        return;
    merged = json_object_new_array();
    json_object_object_foreach(modifyData, stepper, params) {
        int i;
        int count;

        if (params == NULL || !json_object_is_type(params, json_type_array))
            continue;
        uuid = json_object_object_get(uuidMap, stepper);
        if (uuid == NULL || !json_object_is_type(uuid, json_type_string))
            continue;
        uuidText = json_object_get_string(uuid);
        if (uuidText == NULL || *uuidText == '\0')
            continue;
        count = json_object_array_length(params);
        for (i = 0; i < count; i++) {
            param = json_object_array_get_idx(params, i);
            if (param == NULL || !json_object_is_type(param, json_type_object))
                continue;
            item = json_object_new_object();
            json_object_object_add(item, "motor_uuid", json_object_new_string(uuidText));
            json_object_object_foreach(param, key, value) {
                if (key == NULL || *key == '\0')
                    continue;
                if (value == NULL)
                    continue;
                json_object_object_add(item, key, json_object_get(value));
            }
            stepperValue = json_object_object_get(item, "stepper");
            if (stepperValue == NULL || !json_object_is_type(stepperValue, json_type_string))
                json_object_object_add(item, "stepper", json_object_new_string(stepper));
            json_object_array_add(merged, item);
        }
    }
    if (json_object_array_length(merged) == 0) {
        logcImpl(1, "Control/DataTracking.c:139", "DataTracking: MergeMotorDataAndUpload no merged items, skip upload");
        json_object_put(merged);
        return;
    }
    logcImpl(1, "Control/DataTracking.c:144", "DataTracking: MergeMotorDataAndUpload mergedCount=%d",
             json_object_array_length(merged));
    data = json_object_new_object();
    json_object_object_add(data, "motor_param", merged);
    record = (json_object *)DataTrackingNewRecord(data, "key713");
    if (record != NULL) {
        logcImpl(1, "Control/DataTracking.c:149", "dataTracking tofile:%s\n", json_object_to_json_string(record));
        DataTrackingPutFile(record, "pipe");
        json_object_put(record);
    }
    ClearMotorMergeCache();
}

/* Stock returns nothing for a kind above 6, so r0 keeps the kind; mirrored by leaving the return out. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
static const char *DataTrackingCapturePrefix(int kind)
{
    switch (kind) {
    case 0:
    case 1:
    case 2:
    case 6:
        return "samplePhoto";
    case 3:
    case 4:
        return "userActionPhoto";
    case 5:
        return "key610_errorPhoto";
    }
}
#pragma GCC diagnostic pop

static void DataTrackingUpdateLayer(void)
{
    unsigned int number = ShareStateGetPrintInfo()->startTime;
    int layer;

    if (number != printNumber) {
        printNumber = number;
        printLayer = 0;
        lastCaptureTime = 0;
    }
    layer = ShareStateGetDeviceState().currentLayer;
    if (layer > 0)
        printLayer = layer;
}

static int DataTrackingCaptureLayer(int kind)
{
    int layer;

    DataTrackingUpdateLayer();
    layer = ShareStateGetDeviceState().currentLayer;
    if (layer > 0)
        return layer;
    if ((kind == 6 || kind == 4 || kind == 3) && printLayer > 0)
        return printLayer;
    return layer;
}

static int DataTrackingCaptureStage(int kind)
{
    DataTrackingUpdateLayer();
    switch (kind) {
    case 0:
        return 3;
    case 6:
        return 4;
    case 1:
        if (printLayer > 0)
            return 2;
        return 1;
    case 2:
    case 3:
    case 4:
    case 5:
        return 2;
    default:
        return 0;
    }
}

static json_object *DataTrackingKey610Data(int kind, const char *fileName)
{
    json_object *data = json_object_new_object();
    PrintInfoJob *job;

    switch (kind) {
    case 0:
        json_object_object_add(data, "callback_type", json_object_new_string("normal"));
        json_object_object_add(data, "trigger_reason", json_object_new_int(0));
        break;
    case 2:
        json_object_object_add(data, "callback_type", json_object_new_string("normal"));
        json_object_object_add(data, "trigger_reason", json_object_new_int(1));
        break;
    case 1:
        json_object_object_add(data, "callback_type", json_object_new_string("normal"));
        json_object_object_add(data, "trigger_reason", json_object_new_int(2));
        break;
    case 3:
        json_object_object_add(data, "callback_type", json_object_new_string("manual"));
        json_object_object_add(data, "operation_type", json_object_new_string("pause"));
        break;
    case 4:
        json_object_object_add(data, "callback_type", json_object_new_string("manual"));
        json_object_object_add(data, "operation_type", json_object_new_string("stop"));
        break;
    case 6:
        json_object_object_add(data, "callback_type", json_object_new_string("ending"));
        break;
    default:
        break;
    }
    json_object_object_add(data, "error_code", json_object_new_string(""));
    json_object_object_add(data, "detection_result", json_object_new_int(0));
    json_object_object_add(data, "confidence", json_object_new_double(0));
    SystemConfig config = SaveFileGetSystemConfig();
    job = (PrintInfoJob *)((char *)ShareStateGetPrintInfo() + 0x298);
    char printId[128];
    memset(printId, 0, sizeof(printId));
    snprintf(printId, sizeof(printId), "%s_%d", config.dn, job->startTime);
    json_object_object_add(data, "print_id", json_object_new_string(printId));
    json_object_object_add(data, "file_name", json_object_new_string(fileName));
    if (job->cloudPrintTaskId[0] != '\0' && (job->startWay == 3 || job->startWay == 4))
        json_object_object_add(data, "cloud_print_task_id", json_object_new_string(job->cloudPrintTaskId));
    if (job->gcodePrintId[0] != '\0')
        json_object_object_add(data, "gcode_print_id", json_object_new_string(job->gcodePrintId));
    json_object_object_add(data, "current_layer_height", json_object_new_int(DataTrackingCaptureLayer(kind)));
    json_object_object_add(data, "print_stage", json_object_new_int(DataTrackingCaptureStage(kind)));
    return data;
}

static void *DataTrackingCaptureThread(void *arg)
{
    int kind = (int)arg;
    char *fileName;

    logcImpl(1, "Control/DataTracking.c:313", "dataTracking capture type = %d\n", kind);
    pthread_setname_np(pthread_self(), "CaptureDataTracking");
    fileName = CommonCameraCapture(0, "key610_capture", DataTrackingCapturePrefix(kind), FileManagerGetGuiConfigPath());
    if (fileName == NULL) {
        pthread_mutex_lock(&captureMutex);
        captureRunning = false;
        pthread_mutex_unlock(&captureMutex);
        return NULL;
    }
    DataTrackingPut(610, "key610", DataTrackingKey610Data(kind, fileName));
    pthread_detach(pthread_self());
    pthread_mutex_lock(&captureMutex);
    captureRunning = false;
    pthread_mutex_unlock(&captureMutex);
    return NULL;
}

static double getUsed(const char *colorId, json_object *used)
{
    unsigned int index;
    size_t len;
    json_object *item;

    if (colorId == NULL || used == NULL)
        return 0;
    index = (colorId[1] - '1') * 4 + colorId[2] - 'A';
    logcImpl(1, "Control/DataTracking.c:340", "getUsed colorId:%s ,use:%s\n", colorId,
             json_object_to_json_string(used));
    if (json_object_is_type(used, json_type_array)) {
        len = json_object_array_length(used);
        if (index < len) {
            item = json_object_array_get_idx(used, index);
            if (json_object_is_type(item, json_type_string)) {
                logcImpl(1, "Control/DataTracking.c:346", "getUsed ret:%s ", json_object_get_string(item));
                return atof(json_object_get_string(item));
            }
        }
    }
    return 0;
}

static bool getColorId(const char *boxId, const char *materialId, json_object *map, json_object *used, double *total)
{
    bool found;
    const char *value;

    if (map == NULL || !json_object_is_type(map, json_type_object))
        return false;
    found = false;
    if (strlen(boxId) == 2 && strlen(materialId) == 1) {
        char colorId[4] = {0};
        snprintf(colorId, sizeof(colorId), "%s%s", boxId, materialId);
        json_object_object_foreach(map, key, val) {
            if (json_object_is_type(val, json_type_string)) {
                value = json_object_get_string(val);
                if (strcmp(value, colorId) == 0) {
                    *total += getUsed(key, used);
                    printf("colorId :%s\n", key);
                    found = true;
                }
            }
        }
    }
    return found;
}

static json_object *DataTrackingBoxMaterials(json_object *info, json_object *map, json_object *used)
{
    unsigned int i;
    unsigned int j;
    int times;
    int rfid;
    json_object *materials = NULL;
    int count;
    json_object *box;
    json_object *state;
    json_object *boxIdObject;
    const char *stateText;
    const char *boxId;
    json_object *list;
    json_object *slot;
    json_object *timesObject;
    json_object *materialIdObject;
    const char *materialId;
    json_object *item;
    json_object *rfidObject;
    double usedTotal;
    char usedText[20];

    if (info == NULL || !json_object_is_type(info, json_type_array))
        return materials;
    count = json_object_array_length(info);
    materials = json_object_new_array();
    for (i = 0; i < (unsigned int)count; i++) {
        box = json_object_array_get_idx(info, i);
        state = json_object_object_get(box, "state");
        boxIdObject = json_object_object_get(box, "boxID");
        if (state != NULL && json_object_is_type(state, json_type_string) && boxIdObject != NULL &&
            json_object_is_type(boxIdObject, json_type_string)) {
            stateText = json_object_get_string(state);
            boxId = json_object_get_string(boxIdObject);
            if (strcmp(stateText, "connect") == 0 && (list = json_object_object_get(box, "list")) != NULL &&
                json_object_is_type(list, json_type_array)) {
                for (j = 0; j < json_object_array_length(list); j++) {
                    slot = json_object_array_get_idx(list, j);
                    timesObject = json_object_object_get(slot, "times");
                    materialIdObject = json_object_object_get(slot, "materialId");
                    if (materialIdObject == NULL || !json_object_is_type(materialIdObject, json_type_string))
                        continue;
                    materialId = json_object_get_string(materialIdObject);
                    times = -1;
                    if (timesObject != NULL && json_object_is_type(timesObject, json_type_int))
                        times = json_object_get_int(timesObject);
                    usedTotal = 0;
                    if (getColorId(boxId, materialId, map, used, &usedTotal)) {
                        logcImpl(1, "Control/DataTracking.c:410", "getColorId boxId :%s,matId:%s,colorId:%lf\n",
                                 boxId, materialId, usedTotal);
                        item = json_object_new_object();
                        if (times >= 0)
                            json_object_object_add(item, "times", json_object_new_int(times));
                        json_object_object_add(item, "filamentId", DataTrackingFieldOrEmpty(slot, "filamentId"));
                        json_object_object_add(item, "brand", DataTrackingFieldOrEmpty(slot, "brand"));
                        json_object_object_add(item, "name", DataTrackingFieldOrEmpty(slot, "name"));
                        json_object_object_add(item, "materialType", DataTrackingFieldOrEmpty(slot, "materialType"));
                        json_object_object_add(item, "color", DataTrackingFieldOrEmpty(slot, "color"));
                        snprintf(usedText, sizeof(usedText), "%.2f", usedTotal);
                        json_object_object_add(item, "used", json_object_new_string(usedText));
                        json_object_array_add(materials, item);
                        rfidObject = json_object_object_get(slot, "rfid");
                        if (rfidObject != NULL && json_object_is_type(rfidObject, json_type_int)) {
                            rfid = json_object_get_int(rfidObject);
                            if (rfid == 2)
                                rfid = 1;
                            else
                                rfid = 0;
                            json_object_object_add(item, "rfid", json_object_new_int(rfid));
                        }
                    }
                }
            }
        }
    }
    return materials;
}

static json_object *DataTrackingRackMaterials(json_object *rack)
{
    json_object *materials;
    json_object *item;

    if (rack == NULL)
        return NULL;
    materials = json_object_new_array();
    item = json_object_new_object();
    json_object_object_add(item, "filamentId", DataTrackingFieldOrEmpty(rack, "filamentId"));
    json_object_object_add(item, "brand", DataTrackingFieldOrEmpty(rack, "brand"));
    json_object_object_add(item, "name", DataTrackingFieldOrEmpty(rack, "name"));
    json_object_object_add(item, "materialType", DataTrackingFieldOrEmpty(rack, "materialType"));
    json_object_object_add(item, "color", DataTrackingFieldOrEmpty(rack, "color"));
    json_object_array_add(materials, item);
    return materials;
}

static void getTnnMap(void)
{
    json_object *root;
    json_object *material;

    if (tnnMap != NULL) {
        json_object_put(tnnMap);
        tnnMap = NULL;
    }
    root = json_object_from_file(FileManagerGetMaterialBoxInfoPath());
    if (root == NULL)
        return;
    material = json_object_object_get(root, "Material");
    if (material != NULL) {
        tnnMap = json_object_object_get(material, "tnn_map");
        if (tnnMap != NULL)
            tnnMap = json_object_get(tnnMap);
    }
    if (tnnMap != NULL)
        logcImpl(1, "Control/DataTracking.c:473", "getTnnMap:%s", json_object_to_json_string(tnnMap));
    json_object_put(root);
}

static json_object *DataTrackingMaterials(json_object *used, unsigned int *printType)
{
    json_object *materials = NULL;
    const char *state;
    int enable;
    json_object *root;
    json_object *material;
    json_object *stateObject;
    json_object *enableObject;
    json_object *info;
    json_object *rack;

    root = json_object_from_file(FileManagerGetMaterialBoxInfoPath());
    if (root == NULL)
        return materials;
    material = json_object_object_get(root, "Material");
    if (material != NULL) {
        state = NULL;
        stateObject = json_object_object_get(material, "state");
        if (stateObject != NULL && json_object_is_type(stateObject, json_type_string))
            state = json_object_get_string(stateObject);
        enable = 0;
        enableObject = json_object_object_get(material, "enable");
        if (enableObject != NULL && json_object_is_type(enableObject, json_type_int))
            enable = json_object_get_int(enableObject);
        if (enable == 1) {
            if (state != NULL && strcmp(state, "connect") == 0) {
                info = json_object_object_get(material, "info");
                materials = DataTrackingBoxMaterials(info, tnnMap, used);
            }
        } else {
            rack = json_object_object_get(root, "rackMaterial");
            materials = DataTrackingRackMaterials(rack);
        }
        *printType = enable;
    }
    json_object_put(root);
    return materials;
}

static void DataTrackingStartWay(json_object *data)
{
    switch (ShareStateGetPrintInfo()->startWay) {
    case 1:
    case 2:
        json_object_object_add(data, "startWay", json_object_new_string("ui"));
        break;
    case 3:
    case 4:
        json_object_object_add(data, "startWay", json_object_new_string("app"));
        break;
    case 5:
    case 6:
        json_object_object_add(data, "startWay", json_object_new_string("web"));
        break;
    case 7:
        json_object_object_add(data, "startWay", json_object_new_string("fluidd"));
        break;
    default:
        break;
    }
}

static json_object *DataTrackingKey608Data(void)
{
    json_object *data = json_object_new_object();
    SystemConfig config = SaveFileGetSystemConfig();
    char printId[128];

    memset(printId, 0, sizeof(printId));
    snprintf(printId, sizeof(printId), "%s_%d", config.dn, ShareStateGetPrintInfo()->startTime);
    json_object_object_add(data, "print_id", json_object_new_string(printId));
    return data;
}

static json_object *DataTrackingKey701Data(json_object *job)
{
    json_object *data = json_object_new_object();
    SystemConfig config = SaveFileGetSystemConfig();
    json_object *metadata;
    json_object *modelInfo;
    json_object *used;
    unsigned int printType;
    json_object *materials;
    char printId[128];

    json_object_object_add(data, "dn", json_object_new_string(config.dn));
    json_object_object_add(data, "end_time", (json_object *)DataTrackingFieldOrZero(job, "end_time"));
    json_object_object_add(data, "filament_used", (json_object *)DataTrackingFieldOrZero(job, "filament_used"));
    json_object_object_add(data, "filename", DataTrackingFieldOrEmpty(job, "filename"));
    json_object_object_add(data, "print_duration", (json_object *)DataTrackingFieldOrZero(job, "print_duration"));
    json_object_object_add(data, "start_time", (json_object *)DataTrackingFieldOrZero(job, "start_time"));
    json_object_object_add(data, "status", DataTrackingFieldOrEmpty(job, "status"));
    json_object_object_add(data, "error_msg", DataTrackingFieldOrEmpty(job, "error_msg"));
    json_object_object_add(data, "total_duration", (json_object *)DataTrackingFieldOrZero(job, "total_duration"));
    metadata = json_object_object_get(job, "metadata");
    json_object_object_add(data, "estimated_time", (json_object *)DataTrackingFieldOrZero(metadata, "estimated_time"));
    json_object_object_add(data, "filament_total", (json_object *)DataTrackingFieldOrZero(metadata, "filament_total"));
    json_object_object_add(data, "filament_weight_total",
                           (json_object *)DataTrackingFieldOrZero(metadata, "filament_weight_total"));
    json_object_object_add(data, "first_layer_bed_temp",
                           (json_object *)DataTrackingFieldOrZero(metadata, "first_layer_bed_temp"));
    json_object_object_add(data, "first_layer_extr_temp",
                           (json_object *)DataTrackingFieldOrZero(metadata, "first_layer_extr_temp"));
    json_object_object_add(data, "first_layer_height",
                           (json_object *)DataTrackingFieldOrZero(metadata, "first_layer_height"));
    json_object_object_add(data, "gcode_end_byte", (json_object *)DataTrackingFieldOrZero(metadata, "gcode_end_byte"));
    json_object_object_add(data, "gcode_start_byte",
                           (json_object *)DataTrackingFieldOrZero(metadata, "gcode_start_byte"));
    json_object_object_add(data, "layer_count", (json_object *)DataTrackingFieldOrZero(metadata, "layer_count"));
    json_object_object_add(data, "layer_height", (json_object *)DataTrackingFieldOrZero(metadata, "layer_height"));
    json_object_object_add(data, "modified", (json_object *)DataTrackingFieldOrZero(metadata, "modified"));
    json_object_object_add(data, "object_height", (json_object *)DataTrackingFieldOrZero(metadata, "object_height"));
    json_object_object_add(data, "size", (json_object *)DataTrackingFieldOrZero(metadata, "size"));
    json_object_object_add(data, "slicer", DataTrackingFieldOrEmpty(metadata, "slicer"));
    json_object_object_add(data, "slicer_version", DataTrackingFieldOrEmpty(metadata, "slicer_version"));
    json_object_object_add(data, "uuid", DataTrackingFieldOrEmpty(metadata, "uuid"));
    modelInfo = json_object_object_get(metadata, "model_info");
    json_object_object_add(data, "MaterialType", DataTrackingFieldOrEmpty(modelInfo, "MaterialType"));
    json_object_object_add(data, "MaterialName", DataTrackingFieldOrEmpty(modelInfo, "MaterialName"));
    json_object_object_add(data, "MAXX", (json_object *)DataTrackingFieldOrZero(modelInfo, "MAXX"));
    json_object_object_add(data, "MAXY", (json_object *)DataTrackingFieldOrZero(modelInfo, "MAXY"));
    json_object_object_add(data, "MAXZ", (json_object *)DataTrackingFieldOrZero(modelInfo, "MAXZ"));
    json_object_object_add(data, "MINX", (json_object *)DataTrackingFieldOrZero(modelInfo, "MINX"));
    json_object_object_add(data, "MINY", (json_object *)DataTrackingFieldOrZero(modelInfo, "MINY"));
    json_object_object_add(data, "MINZ", (json_object *)DataTrackingFieldOrZero(modelInfo, "MINZ"));
    used = json_object_object_get(metadata, "filament_used_g");
    printType = 0;
    materials = DataTrackingMaterials(used, &printType);
    json_object_object_add(data, "print_type", json_object_new_int(printType));
    if (materials != NULL)
        json_object_object_add(data, "materials", materials);
    if (errorCodes != NULL)
        json_object_object_add(data, "errorCode", json_object_get(errorCodes));
    DataTrackingStartWay(data);
    memset(printId, 0, sizeof(printId));
    snprintf(printId, sizeof(printId), "%s_%d", config.dn, ShareStateGetPrintInfo()->startTime);
    json_object_object_add(data, "print_id", json_object_new_string(printId));
    return data;
}

static json_object *DataTrackingBoxEnv(json_object *box)
{
    json_object *env = json_object_new_object();

    json_object_object_add(env, "temp", DataTrackingFieldOrEmpty(box, "temperature"));
    json_object_object_add(env, "hum", DataTrackingFieldOrEmpty(box, "dry_and_humidity"));
    return env;
}

static json_object *DataTrackingPercent(float value)
{
    return json_object_new_double(value / 100.0f);
}

static json_object *DataTrackingKey706Data(void)
{
    unsigned int i;
    json_object *data;
    json_object *root;
    json_object *material;
    json_object *info;
    int count;
    json_object *box;
    json_object *boxIdObject;
    const char *boxIdText;
    json_object *xyz;
    json_object *para;
    json_object *matrix;

    data = json_object_new_object();
    root = json_object_from_file(FileManagerGetMaterialBoxInfoPath());
    if (root != NULL) {
        material = json_object_object_get(root, "Material");
        if (material != NULL) {
            info = json_object_object_get(material, "info");
            if (info != NULL && json_object_is_type(info, json_type_array)) {
                count = json_object_array_length(info);
                for (i = 0; i < (unsigned int)count; i++) {
                    box = json_object_array_get_idx(info, i);
                    boxIdObject = json_object_object_get(box, "boxID");
                    if (boxIdObject != NULL && json_object_is_type(boxIdObject, json_type_string)) {
                        boxIdText = json_object_get_string(boxIdObject);
                        char boxId[64] = {0};
                        DataTrackingStrToLower(boxIdText, boxId, sizeof(boxId));
                        if (boxId[0] == '\0')
                            continue;
                        json_object_object_add(data, boxId, DataTrackingBoxEnv(box));
                    }
                }
            }
        }
        json_object_put(root);
    }
    json_object_object_add(data, "chamber_temp",
                           json_object_new_int(ShareStateGetDeviceState().chamberHeaterTemp[0] / 100));
    json_object_object_add(data, "hot_end_temp", json_object_new_int(ShareStateGetDeviceState().nozzleTemp[0] / 100));
    json_object_object_add(data, "hot_bed_temp", json_object_new_int(ShareStateGetDeviceState().bedTemp[0] / 100));
    json_object_object_add(data, "error_code", json_object_new_int(ShareStateGetDeviceState().fault.code));
    json_object_object_add(data, "case_fan", DataTrackingPercent(ShareStateGetDeviceState().fanPercentage[1]));
    json_object_object_add(data, "mainborad_fan", DataTrackingPercent(ShareStateGetDeviceState().fanPercentage[4]));
    json_object_object_add(data, "hotend_fan", DataTrackingPercent(ShareStateGetDeviceState().fanPercentage[3]));
    json_object_object_add(data, "side_fan", DataTrackingPercent(ShareStateGetDeviceState().fanPercentage[2]));
    json_object_object_add(data, "model_fan", DataTrackingPercent(ShareStateGetDeviceState().fanPercentage[0]));
    json_object_object_add(data, "cutoff", json_object_new_int(ShareStateGetDeviceState().materialDetect));
    xyz = json_object_new_array();
    json_object_array_add(xyz, json_object_new_int(ShareStateGetDeviceState().livePosition.x));
    json_object_array_add(xyz, json_object_new_int(ShareStateGetDeviceState().livePosition.y));
    json_object_array_add(xyz, json_object_new_int(ShareStateGetDeviceState().livePosition.z));
    json_object_object_add(data, "xyz", xyz);
    json_object_object_add(data, "flow", DataTrackingPercent(ShareStateGetDeviceState().bestFlowPercentage / 100));
    UpdataPara updataPara = ShareStateGetUpdataPara();
    para = json_tokener_parse(updataPara.bedMesh);
    if (para != NULL) {
        matrix = json_object_object_get(para, "probed_matrix");
        if (matrix != NULL && json_object_is_type(matrix, json_type_array))
            json_object_object_add(data, "leveling", json_object_get(matrix));
        json_object_put(para);
    }
    json_object_object_add(data, "layers", json_object_new_int(ShareStateGetDeviceState().currentLayer));
    json_object_object_add(data, "progress", DataTrackingPercent(ShareStateGetDeviceState().printProgress / 100));
    return data;
}

static json_object *DataTrackingKey705Data(void)
{
    json_object *data = json_object_new_object();
    SystemConfig config = SaveFileGetSystemConfig();
    char printId[128];

    memset(printId, 0, sizeof(printId));
    snprintf(printId, sizeof(printId), "%s_%d", config.dn, ShareStateGetPrintInfo()->startTime);
    json_object_object_add(data, "print_id", json_object_new_string(printId));
    json_object_object_add(data, "type", json_object_new_int(MaterialDetectGetBoxEnable()));
    return data;
}

static json_object *DataTrackingKey703Data(DeviceStateFault fault, int errorType)
{
    json_object *data = json_object_new_object();

    if (data == NULL)
        return NULL;
    SystemConfig config = SaveFileGetSystemConfig();
    char printId[128];
    memset(printId, 0, sizeof(printId));
    snprintf(printId, sizeof(printId), "%s_%d", config.dn, ShareStateGetPrintInfo()->startTime);
    json_object_object_add(data, "error_type", json_object_new_int(errorType));
    json_object_object_add(data, "print_id", json_object_new_string(printId));
    json_object_object_add(data, "msg", json_object_new_string(fault.msg));
    return data;
}

static int DataTrackingBoxStatus(json_object *info, json_object *out)
{
    unsigned int i;
    unsigned int j;
    int editable;
    int enable;
    int ret = 0;
    int count;
    json_object *box;
    json_object *state;
    json_object *boxIdObject;
    const char *stateText;
    const char *boxId;
    json_object *item;
    json_object *slots;
    json_object *list;
    json_object *slot;
    json_object *source;
    json_object *materialId;
    const char *materialIdText __attribute__((unused)); /* stock stores it and never reads it */
    json_object *rfid;

    if (info == NULL || !json_object_is_type(info, json_type_array))
        return ret;
    count = json_object_array_length(info);
    for (i = 0; i < (unsigned int)count; i++) {
        box = json_object_array_get_idx(info, i);
        state = json_object_object_get(box, "state");
        boxIdObject = json_object_object_get(box, "boxID");
        if (state != NULL && json_object_is_type(state, json_type_string) && boxIdObject != NULL &&
            json_object_is_type(boxIdObject, json_type_string)) {
            stateText = json_object_get_string(state);
            boxId = json_object_get_string(boxIdObject);
            item = json_object_new_object();
            if (strcmp(stateText, "connect") == 0) {
                json_object_object_add(item, "is_connected", json_object_new_int(1));
                json_object_object_add(item, "sn", DataTrackingFieldOrEmpty(box, "sn"));
                json_object_object_add(item, "filament", DataTrackingFieldOrEmpty(box, "filament"));
                json_object_object_add(item, "type", DataTrackingFieldOrEmpty(box, "type"));
                slots = json_object_new_array();
                json_object_object_add(item, "list", slots);
                list = json_object_object_get(box, "list");
                if (list != NULL && json_object_is_type(list, json_type_array)) {
                    for (j = 0; j < json_object_array_length(list); j++) {
                        slot = json_object_new_object();
                        json_object_array_add(slots, slot);
                        source = json_object_array_get_idx(list, j);
                        materialId = json_object_object_get(source, "materialId");
                        if (materialId == NULL || !json_object_is_type(materialId, json_type_string))
                            continue;
                        materialIdText = json_object_get_string(materialId);
                        json_object_object_add(slot, "brand", DataTrackingFieldOrEmpty(source, "brand"));
                        json_object_object_add(slot, "type", DataTrackingFieldOrEmpty(source, "materialType"));
                        json_object_object_add(slot, "material_id", DataTrackingFieldOrEmpty(source, "filamentId"));
                        json_object_object_add(slot, "name", DataTrackingFieldOrEmpty(source, "name"));
                        json_object_object_add(slot, "color", DataTrackingFieldOrEmpty(source, "color"));
                        rfid = (json_object *)DataTrackingFieldOrZero(source, "rfid");
                        editable = 1;
                        enable = 1;
                        if (rfid != NULL && json_object_get_int(rfid) == 2)
                            editable = 0;
                        if (rfid != NULL && json_object_get_int(rfid) == 0)
                            enable = 0;
                        json_object_object_add(slot, "editable", json_object_new_int(editable));
                        json_object_object_add(slot, "enable", json_object_new_int(enable));
                    }
                }
            } else {
                json_object_object_add(item, "is_connected", json_object_new_int(0));
            }
            json_object_object_add(out, boxId, item);
        }
    }
    return ret;
}

static json_object *DataTrackingKey707Data(void)
{
    json_object *data = NULL;
    const char *state;
    int enable;
    json_object *root;
    json_object *material;
    json_object *stateObject;
    json_object *enableObject;
    json_object *info;

    root = json_object_from_file(FileManagerGetMaterialBoxInfoPath());
    if (root == NULL)
        return NULL;
    material = json_object_object_get(root, "Material");
    if (material != NULL) {
        state = NULL;
        stateObject = json_object_object_get(material, "state");
        if (stateObject != NULL && json_object_is_type(stateObject, json_type_string))
            state = json_object_get_string(stateObject);
        enable = 0;
        enableObject = json_object_object_get(material, "enable");
        if (enableObject != NULL && json_object_is_type(enableObject, json_type_int))
            enable = json_object_get_int(enableObject);
        if (enable == 1 && state != NULL && strcmp(state, "connect") == 0) {
            data = json_object_new_object();
            info = json_object_object_get(material, "info");
            DataTrackingBoxStatus(info, data);
        }
    }
    json_object_put(root);
    if (data == NULL)
        return NULL;
    SystemConfig config = SaveFileGetSystemConfig();
    char printId[128];
    memset(printId, 0, sizeof(printId));
    snprintf(printId, sizeof(printId), "%s_%d", config.dn, ShareStateGetPrintInfo()->startTime);
    json_object_object_add(data, "print_id", json_object_new_string(printId));
    return data;
}

static json_object *DataTrackingTakeKey701Job(void)
{
    json_object *job = NULL;

    pthread_mutex_lock(&dataTrackingMutex);
    if (key701Job != NULL) {
        job = key701Job;
        key701Job = NULL;
    }
    pthread_mutex_unlock(&dataTrackingMutex);
    return job;
}

void DataTrackingKey608(void)
{
    const char *path = "/tmp/camera_main";
    json_object *record;

    if (access(path, F_OK) != 0)
        return;
    record = (json_object *)DataTrackingNewRecord(DataTrackingKey608Data(), "key608");
    if (record != NULL) {
        logcImpl(1, "Control/DataTracking.c:819", "Key608 dataTracking tofile:%s\n",
                 json_object_to_json_string(record));
        DataTrackingPutFile(record, "pipe");
        json_object_put(record);
    }
}

void DataTrackingKey701Proc(json_object *job)
{
    logcImpl(1, "Control/DataTracking.c:828", "DataTrackingKey701Proc");
    if (job == NULL)
        return;
    pthread_mutex_lock(&dataTrackingMutex);
    if (key701Job != NULL)
        json_object_put(key701Job);
    key701Job = json_object_get(job);
    pthread_mutex_unlock(&dataTrackingMutex);
}

void DataTrackingPrintEnd(void)
{
    json_object *job = DataTrackingTakeKey701Job();
    json_object *record;

    if (job != NULL) {
        record = (json_object *)DataTrackingNewRecord(DataTrackingKey701Data(job), "key701");
        if (record != NULL) {
            logcImpl(1, "Control/DataTracking.c:845", "dataTracking tofile:%s\n", json_object_to_json_string(record));
            DataTrackingPutFile(record, "print_list");
            json_object_put(record);
        }
        json_object_put(job);
    }
    DataTrackingEnvSnapshot(0);
}

void DataTrackingSetErrorCode(DeviceStateFault fault)
{
    int i;

    logcImpl(1, "Control/DataTracking.c:858", "DataTrackingSetErrorCode code:%d", fault.code);
    if (errorCodes != NULL) {
        for (i = 0; json_object_array_length(errorCodes) > (size_t)i; i++) {
            if (json_object_get_int(json_object_array_get_idx(errorCodes, i)) == fault.code)
                return;
        }
        json_object_array_add(errorCodes, json_object_new_int(fault.code));
    }
    if (fault.code != 0)
        DataTrackingEnvSnapshot(0);
}

void DataTrackingPrintStart(void)
{
    if (errorCodes != NULL)
        json_object_put(errorCodes);
    errorCodes = json_object_new_array();
    getTnnMap();
    printLayer = 0;
    lastCaptureTime = 0;
    printNumber = ShareStateGetPrintInfo()->startTime;
    DataTrackingKey705();
    DataTrackingPrintControlStart();
}

void DataTrackingEnvSnapshot(int interval)
{
    json_object *record;

    if (lastEnvTime == 0 || time(NULL) - lastEnvTime > 60000) {
        lastEnvTime = time(NULL);
        return;
    }
    if (time(NULL) - lastEnvTime < (uint64_t)interval)
        return;
    lastEnvTime = time(NULL);
    logcImpl(1, "Control/DataTracking.c:895", "dataTracking time:%lld,interval:%d\n", lastEnvTime, interval);
    record = (json_object *)DataTrackingNewRecord(DataTrackingKey706Data(), "key706");
    if (record != NULL) {
        logcImpl(1, "Control/DataTracking.c:899", "dataTracking tofile:%s\n", json_object_to_json_string(record));
        DataTrackingPutFile(record, "pipe");
        json_object_put(record);
    }
}

static void DataTrackingKey705(void)
{
    json_object *record = (json_object *)DataTrackingNewRecord(DataTrackingKey705Data(), "key705");

    if (record != NULL) {
        logcImpl(1, "Control/DataTracking.c:909", "dataTracking tofile:%s\n", json_object_to_json_string(record));
        DataTrackingPutFile(record, "pipe");
        json_object_put(record);
    }
}

void DataTrackingKey709(json_object *data)
{
    json_object *record;

    if (data == NULL)
        return;
    record = (json_object *)DataTrackingNewRecord(json_object_get(data), "key709");
    if (record != NULL) {
        logcImpl(1, "Control/DataTracking.c:921", "dataTracking tofile:%s\n", json_object_to_json_string(record));
        DataTrackingPutFile(record, "pipe");
        json_object_put(record);
    }
}

void DataTrackingKey710(json_object *data)
{
    json_object *own;
    json_object *unpacked;
    json_object *record;
    char uuid[256];

    if (data == NULL)
        return;
    own = json_object_get(data);
    unpacked = json_object_object_get(own, "unpacked");
    memset(uuid, 0, sizeof(uuid));
    if (unpacked != NULL && json_object_is_type(unpacked, json_type_array)) {
        BuildUuidHexFromIntArray(unpacked, uuid, sizeof(uuid), false);
        json_object_object_del(own, "unpacked");
    }
    json_object_object_add(own, "uuid", json_object_new_string(uuid));
    record = (json_object *)DataTrackingNewRecord(own, "key710");
    if (record != NULL) {
        logcImpl(1, "Control/DataTracking.c:941", "dataTracking tofile:%s\n", json_object_to_json_string(record));
        DataTrackingPutFile(record, "pipe");
        json_object_put(record);
    }
}

void DataTrackingMotorError(int code, char *msg, const char *value, char *method)
{
    int num;
    json_object *list;
    json_object *first;
    const char *name;
    json_object *params;

    (void)msg;
    logcImpl(1, "Control/DataTracking.c:950", "dataTracking moto error:%d", code);
    num = 0;
    if (value != NULL) {
        logcImpl(1, "Control/DataTracking.c:953", "dataTracking moto value:%s", value);
        list = json_tokener_parse(value);
        if (list != NULL && json_object_is_type(list, json_type_array) && json_object_array_length(list) != 0) {
            first = json_object_array_get_idx(list, 0);
            if (first != NULL && json_object_is_type(first, json_type_string)) {
                name = json_object_get_string(first);
                if (strcmp(name, "x") == 0)
                    num = 1;
                else if (strcmp(name, "y") == 0)
                    num = 2;
                else if (strcmp(name, "z") == 0)
                    num = 3;
                else if (strcmp(name, "z1") == 0)
                    num = 4;
                else if (strcmp(name, "e") == 0)
                    num = 5;
            }
        }
        if (list != NULL)
            json_object_put(list);
    }
    params = json_object_new_object();
    json_object_object_add(params, "code", json_object_new_int(code));
    json_object_object_add(params, "num", json_object_new_int(num));
    logcImpl(1, "Control/DataTracking.c:979", "dataTracking moto params, code:%d num:%d", code, num);
    PrintControlQueueRequest(method, params, 0x7f8, 0);
}

void DataTrackingClearMotorCache(void)
{
    pthread_mutex_lock(&dataTrackingMutex);
    ClearMotorMergeCache();
    pthread_mutex_unlock(&dataTrackingMutex);
}

void DataTrackingRequestMotorParam(void)
{
    json_object *params;

    logcImpl(1, "Control/DataTracking.c:992", "dataTracking motor_param_modifi_data");
    params = json_object_new_object();
    PrintControlQueueRequest("motor_param_modifi_data", params, 0x7f9, 0);
}

void DataTrackingRequestMotorUuid(void)
{
    json_object *params;

    logcImpl(1, "Control/DataTracking.c:999", "dataTracking motor_dev_uuid");
    params = json_object_new_object();
    PrintControlQueueRequest("motor_dev_uuid", params, 0x7fa, 0);
}

void DataTrackingUpdataKey713(json_object *data)
{
    json_object *map;
    json_object *devUuid;
    char uuid[256];

    logcImpl(1, "Control/DataTracking.c:1007", "DataTrackingUpdataKey713 enter, data=%s",
             data != NULL ? json_object_to_json_string(data) : "NULL");
    if (data == NULL)
        return;
    if (!json_object_is_type(data, json_type_object))
        return;
    pthread_mutex_lock(&dataTrackingMutex);
    devUuid = json_object_object_get(data, "dev_uuid");
    if (devUuid != NULL && json_object_is_type(devUuid, json_type_object)) {
        logcImpl(1, "Control/DataTracking.c:1016", "DataTrackingUpdataKey713 got dev_uuid, start build uuid map");
        map = json_object_new_object();
        json_object_object_foreach(devUuid, stepper, bytes) {
            if (bytes == NULL || !json_object_is_type(bytes, json_type_array))
                continue;
            if (json_object_array_length(bytes) == 0)
                continue;
            memset(uuid, 0, sizeof(uuid));
            BuildUuidHexFromIntArray(bytes, uuid, sizeof(uuid), true);
            if (uuid[0] == '\0')
                continue;
            json_object_object_add(map, stepper, json_object_new_string(uuid));
            logcImpl(1, "Control/DataTracking.c:1029", "DataTrackingUpdataKey713 stepper=%s uuid=%s", stepper, uuid);
        }
        if (uuidMap != NULL)
            json_object_put(uuidMap);
        uuidMap = map;
        logcImpl(1, "Control/DataTracking.c:1034", "DataTrackingUpdataKey713 uuidMap ready, try merge+upload");
        MergeMotorDataAndUpload();
        pthread_mutex_unlock(&dataTrackingMutex);
        return;
    }
    logcImpl(1, "Control/DataTracking.c:1040", "DataTrackingUpdataKey713 got motor_param_modifi_data, try cache+merge");
    if (modifyData != NULL)
        json_object_put(modifyData);
    modifyData = json_object_get(data);
    MergeMotorDataAndUpload();
    pthread_mutex_unlock(&dataTrackingMutex);
}

void DataTrackingUpdataKey703(DeviceStateFault fault, int errorType)
{
    json_object *data;
    json_object *record;

    logcImpl(1, "Control/DataTracking.c:1050", "DataTrackingUpdataKey703 code:%d,error_type:%d", fault.code, errorType);
    char code[16] = {0};
    snprintf(code, sizeof(code), "%d", fault.code);
    data = DataTrackingKey703Data(fault, errorType);
    if (data == NULL)
        return;
    record = (json_object *)DataTrackingNewRecord(data, code);
    if (record != NULL) {
        logcImpl(1, "Control/DataTracking.c:1058", "dataTracking tofile:%s\n", json_object_to_json_string(record));
        DataTrackingPutFile(record, "statistic");
        json_object_put(record);
    }
}

void DataTrackingPrintFinish(void)
{
    json_object *data = DataTrackingKey707Data();
    json_object *record;

    if (data == NULL)
        return;
    record = (json_object *)DataTrackingNewRecord(data, "key707");
    if (record != NULL) {
        logcImpl(1, "Control/DataTracking.c:1071", "dataTracking tofile:%s\n", json_object_to_json_string(record));
        DataTrackingPutFile(record, "pipe");
        json_object_put(record);
    }
}

void DataTrackingCapture(int kind)
{
    int last;
    time_t now;
    pthread_t thread;

    DataTrackingUpdateLayer();
    if (kind == 2) {
        now = time(NULL);
        last = lastCaptureTime;
        if (last == 0)
            last = ShareStateGetPrintInfo()->startTime;
        if (last == 0 || now - last < 300)
            return;
    }
    pthread_mutex_lock(&captureMutex);
    if (captureRunning) {
        logcImpl(2, "Control/DataTracking.c:1095", "capture DataTracking runing\n");
        pthread_mutex_unlock(&captureMutex);
        return;
    }
    captureRunning = true;
    if (kind == 2 || kind == 0)
        lastCaptureTime = time(NULL);
    pthread_mutex_unlock(&captureMutex);
    thread = -1;
    if (pthread_create(&thread, NULL, DataTrackingCaptureThread, (void *)kind) != 0) {
        logcImpl(3, "Control/DataTracking.c:1107", "capture DataTracking pthread_create fail\n");
        pthread_mutex_lock(&captureMutex);
        captureRunning = false;
        pthread_mutex_unlock(&captureMutex);
    }
}

void DataTrackingFromTestFile(void)
{
    json_object *root = json_object_from_file("/mnt/UDISK/creality/userdata/config/testn.json");
    json_object *data = json_object_object_get(root, "data");
    json_object *jobs = json_object_object_get(data, "jobs");
    json_object *job = json_object_array_get_idx(jobs, 0);

    if (job != NULL)
        DataTrackingKey701Proc(job);
    if (root != NULL)
        json_object_put(root);
    DataTrackingPrintEnd();
}

void DataTrackingFromFile(void)
{
    json_object *root;

    logcImpl(1, "Control/DataTracking.c:1132", "DataTrackingFromFile");
    root = json_object_from_file(FileManagerGetConfigPrinterInfoPath());
    if (root != NULL) {
        DataTrackingKey701Proc(root);
        json_object_put(root);
        DataTrackingPrintEnd();
    }
}

static json_object *DataTrackingKey714Data(unsigned int stage, unsigned int event, int status)
{
    json_object *data = json_object_new_object();

    if (data == NULL)
        return NULL;
    json_object_object_add(data, "print_id", json_object_new_string(DataTrackingPrintId()));
    json_object_object_add(data, "print_stage", json_object_new_int(stage));
    json_object_object_add(data, "print_event", json_object_new_int(event));
    json_object_object_add(data, "status", json_object_new_int(status != 0));
    return data;
}

void DataTrackingSendKey714(unsigned int stage, unsigned int event, int status)
{
    DataTrackingPut(714, "key714", DataTrackingKey714Data(stage, event, status));
}
