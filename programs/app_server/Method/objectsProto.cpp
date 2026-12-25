/* Method/objectsProto.cpp of stock 1.1.8.0's app-server, 0x6fa58-0x70b30: the objects of a print as a protobuf message in base64, cut
 * to what one answer to the cloud may hold. GPLv3. */
#include "objectsProto.h"

#include <stdlib.h>
#include <string.h>

#include "JsonInter.h"
#include "app.pb-c.h"
#include "base64.h"
#include "logc.h"

#define UNITS_PER_MM 10

void LogPackedObjects(std::string &data)
{
    logcImpl(1, "Method/objectsProto.cpp:14", "##################\n");
    ExclusionObjectData *objects = exclusion_object_data__unpack(NULL, data.size(), (const uint8_t *)data.c_str());
    if (objects == NULL) {
        logcImpl(1, "Method/objectsProto.cpp:17", "unpack failed\n");
        return;
    }
    if (objects->has_current) {
        logcImpl(1, "Method/objectsProto.cpp:21", "current: %.*s\n", objects->current.len, objects->current.data);
    }
    if (objects->n_excluded) {
        logcImpl(1, "Method/objectsProto.cpp:24", "excluded:\n");
        for (size_t i = 0; i < objects->n_excluded; i++) {
            logcImpl(1, "Method/objectsProto.cpp:26", "  %.*s\n", objects->excluded[i].len, objects->excluded[i].data);
        }
    }
    if (objects->n_objects) {
        logcImpl(1, "Method/objectsProto.cpp:30", "objects:\n");
        for (size_t i = 0; i < objects->n_objects; i++) {
            ExclusionObject *object = objects->objects[i];
            logcImpl(1, "Method/objectsProto.cpp:33", "  name: %.*s\n", object->name.len, object->name.data);
            logcImpl(1, "Method/objectsProto.cpp:34", "  center: %x\n", object->center);
            if (object->n_polygon) {
                logcImpl(1, "Method/objectsProto.cpp:36", "  polygon:\n");
                for (size_t j = 0; j < object->n_polygon; j++) {
                    logcImpl(1, "Method/objectsProto.cpp:38", " 0x%x", object->polygon[j]);
                }
                logcImpl(1, "Method/objectsProto.cpp:40", "\n  polygon: end\n");
            }
        }
    }
    exclusion_object_data__free_unpacked(objects, NULL);
    logcImpl(1, "Method/objectsProto.cpp:45", "##################\n");
}

static void FreeObject(ExclusionObject *object)
{
    if (object) {
        if (object->name.data) {
            free(object->name.data);
        }
        if (object->polygon) {
            free(object->polygon);
        }
    }
}

static void FreeObjects(ExclusionObjectData *data)
{
    if (data) {
        if (data->current.data) {
            free(data->current.data);
        }
        if (data->excluded) {
            for (size_t i = 0; i < data->n_excluded; i++) {
                free(data->excluded[i].data);
            }
            free(data->excluded);
        }
        if (data->objects) {
            for (size_t i = 0; i < data->n_objects; i++) {
                FreeObject(data->objects[i]);
                if (data->objects[i]) {
                    free(data->objects[i]);
                }
            }
            free(data->objects);
        }
    }
}

static int FillObject(json_object *entry, bool withPolygon, ExclusionObject *object)
{
    std::string name = JsonInter::getstring(entry, "name");
    object->name.data = (uint8_t *)strdup(name.c_str());
    object->name.len = name.size();
    json_object *center = JsonInter::getarray(entry, "center");
    if (center && json_object_array_length(center) == 2) {
        unsigned int x = json_object_get_double(json_object_array_get_idx(center, 0)) * UNITS_PER_MM;
        unsigned int y = json_object_get_double(json_object_array_get_idx(center, 1)) * UNITS_PER_MM;
        object->center = x << 16 | y;
    }
    if (withPolygon) {
        json_object *polygon = JsonInter::getarray(entry, "polygon");
        if (polygon && json_object_array_length(polygon)) {
            int count = json_object_array_length(polygon);
            int32_t *points = (int32_t *)malloc(count * sizeof(int32_t));
            object->n_polygon = count;
            object->polygon = points;
            for (int i = 0; i < count; i++) {
                json_object *point = json_object_array_get_idx(polygon, i);
                if (point && json_object_array_length(point) == 2) {
                    unsigned int x = json_object_get_double(json_object_array_get_idx(point, 0)) * UNITS_PER_MM;
                    unsigned int y = json_object_get_double(json_object_array_get_idx(point, 1)) * UNITS_PER_MM;
                    points[i] = x << 16 | y;
                }
            }
        }
    }
    int length = exclusion_object__get_packed_size(object);
    return length;
}

static void FillHead(ExclusionObjectData *data, std::string &current, json_object *excluded)
{
    data->has_current = 1;
    data->current.data = (uint8_t *)strdup(current.c_str());
    data->current.len = current.size();
    if (!excluded || json_object_array_length(excluded) == 0) {
        return;
    }
    int count = json_object_array_length(excluded);
    ProtobufCBinaryData *names = (ProtobufCBinaryData *)malloc(count * sizeof(ProtobufCBinaryData));
    data->n_excluded = count;
    data->excluded = names;
    for (int i = 0; i < count; i++) {
        json_object *entry = json_object_array_get_idx(excluded, i);
        std::string name = JsonInter::tostring(entry);
        names[i].data = (uint8_t *)strdup(name.c_str());
        names[i].len = name.size();
    }
}

std::string PackPrintObjects(std::string &text, int number, int maxLength)
{
    std::string result;
    json_object *root = json_tokener_parse(text.c_str());
    if (root == NULL) {
        return "";
    }
    json_object *objects = JsonInter::getarray(root, "objects");
    json_object *excluded = JsonInter::getarray(root, "excluded_objects");
    std::string current = JsonInter::getstring(root, "current_object");
    ExclusionObjectData data = EXCLUSION_OBJECT_DATA__INIT;
    if (number == 1) {
        FillHead(&data, current, excluded);
    }
    if (objects && json_object_array_length(objects)) {
        int count = json_object_array_length(objects);
        ExclusionObject **list = (ExclusionObject **)malloc(count * sizeof(ExclusionObject *));
        data.n_objects = 0;
        data.objects = list;
        logcImpl(1, "Method/objectsProto.cpp:170", "total_num = %d,cur = %d\n", count, number);
        int length = 0;
        for (int i = number - 1; i < count; i++) {
            ExclusionObject *object = (ExclusionObject *)malloc(sizeof(ExclusionObject));
            *object = EXCLUSION_OBJECT__INIT;
            list[data.n_objects] = object;
            if (number == 1) {
                data.n_objects++;
                json_object *entry = json_object_array_get_idx(objects, i);
                FillObject(entry, i == 0, object);
            } else {
                json_object *entry = json_object_array_get_idx(objects, i);
                length += FillObject(entry, true, object) + 3;
                data.n_objects++;
                logcImpl(1, "Method/objectsProto.cpp:186", "curLen = %d,index = %d\n", length, i);
                if (length < maxLength) {
                    continue;
                }
                FreeObject(object);
                free(object);
                data.n_objects--;
                break;
            }
        }
    }
    int length = exclusion_object_data__get_packed_size(&data);
    logcImpl(1, "Method/objectsProto.cpp:198", "ReportPrintObjects num:%d len:%d\n", data.n_objects, length);
    uint8_t packed[length + 1] = {0};
    exclusion_object_data__pack(&data, packed);
    int encodedLength = Base64_encodeLength(packed, length);
    logcImpl(1, "Method/objectsProto.cpp:203", "blen = %d ,retlen = %d\n", encodedLength, length);
    char encoded[encodedLength + 1] = {0};
    Base64_encode(encoded, encodedLength + 1, packed, length);
    FreeObjects(&data);
    json_object_put(root);
    json_object *answer = json_object_new_object();
    json_object_object_add(answer, "objects", json_object_new_string(encoded));
    result = json_object_to_json_string(answer);
    json_object_put(answer);
    return result;
}
