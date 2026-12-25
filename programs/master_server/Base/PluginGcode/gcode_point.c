/* The first layer of a gcode file as points for the first-layer check (master-server 0x29260-0x2a6f0): its
 * extruding moves cut into segments, written as a JSON array of [x, y, z] in microns, and the model's x/y range
 * checked against the move offsets. Names are ours: stock is stripped. */
#include <ctype.h>
#include <malloc.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <json-c/json.h>

#include "FileManager.h"
#include "ShareState.h"
#include "gcode_point.h"
#include "logc.h"

static float modelMaxX;
static float modelMaxY;
static float modelMinX;
static float modelMinY;
static float moveXOffset;
static float moveYOffset;
static float moveZOffset;

static int list_count(struct ring_link *head)
{
    GcodePoint *pos;
    int count = 0;

    if (head == NULL)
        return -1;
    RING_EACH(pos, head, list)
        count++;
    return count;
}

GcodePoint *GcodePointAlloc(void)
{
    GcodePoint *point = malloc(sizeof(GcodePoint));

    if (point == NULL) {
        logcImpl(2, "Base/PluginGcode/gcode_point.c:62", "Unable to allocate memory\n");
        return NULL;
    }
    bzero(point, sizeof(GcodePoint));
    point->list.next = NULL;
    point->list.prev = NULL;
    return point;
}

void GcodePointListFree(struct ring_link *head)
{
    GcodePoint *pos, *n;

    if (head == NULL)
        return;
    RING_EACH_TAKING(pos, n, head, list) {
        ring_take(&pos->list);
        free(pos);
    }
}

void GcodePointListPrint(struct ring_link *head)
{
    GcodePoint *pos;

    if (head == NULL)
        return;
    logcImpl(1, "Base/PluginGcode/gcode_point.c:93", "print_list\n");
    RING_EACH(pos, head, list)
        logcImpl(1, "Base/PluginGcode/gcode_point.c:99", "x=%f, y=%f, z=%f e=%f f=%f\n", pos->data.x, pos->data.y,
                 pos->data.z, pos->data.e, pos->data.f);
}

GcodePoint *GcodePointParse(char *line, GcodePointData *previous)
{
    GcodePoint *point = GcodePointAlloc();
    double value;
    bool extrude;
    char *token;
    char c;

    if (point == NULL)
        return NULL;
    bzero(point, sizeof(GcodePoint));
    memcpy(&point->data, previous, sizeof(GcodePointData));
    extrude = false;
    token = strtok(line, " ");
    while (token != NULL) {
        if (*token != '\0') {
            c = tolower(*token);
            value = atof(token + 1);
            if (c == ';')
                break;
            if (c == 'e' && value > 0)
                extrude = true;
            if (c == 'g') {
                token = strtok(NULL, " ");
                continue;
            }
            if (c == 'e')
                point->data.e = value;
            else if (c == 'x')
                point->data.x = value;
            else if (c == 'y')
                point->data.y = value;
            else if (c == 'z')
                point->data.z = value;
            else if (c == 'f')
                point->data.f = value;
            else if (c == 'g')
                point->data.g = value;
        }
        token = strtok(NULL, " ");
    }
    if (extrude)
        point->data.extrude = 1;
    else
        point->data.extrude = 0;
    return point;
}

int GcodePointIsMove(char *line)
{
    if (strncmp(line, "G0", 2) == 0 || strncmp(line, "G1", 2) == 0)
        return 1;
    return 0;
}

int GcodePointInterpolate(struct ring_link *points, int size, float segmentLen, struct ring_link *out)
{
    GcodePoint *pos, *n;
    double maxX, minX, maxY, minY;
    int i;
    GcodePoint *headEntry, *firstEntry, *prev, *start, *point, *end;
    struct ring_link *head;
    float distance, len, x, y;
    int count;

    /* As stock: extremes no result uses, seeded from the list head read as a point (0x30 bytes before its block) and
     * updated per point. */
    headEntry = RING_RECORD(points, GcodePoint, list);
    maxX = headEntry->data.x;
    minX = headEntry->data.x;
    firstEntry = RING_RECORD(headEntry->list.next, GcodePoint, list);
    maxY = firstEntry->data.y;
    minY = firstEntry->data.y;
    head = points;
    logcImpl(1, "Base/PluginGcode/gcode_point.c:188", "size=%d\n", size);
    RING_EACH_TAKING(pos, n, head, list) {
        maxX = maxX > pos->data.x ? maxX : pos->data.x;
        minX = minX < pos->data.x ? minX : pos->data.x;
        maxY = maxY > pos->data.y ? maxY : pos->data.y;
        minY = minY < pos->data.y ? minY : pos->data.y;
        if (pos->data.extrude == 1) {
            prev = RING_RECORD(pos->list.prev, GcodePoint, list);
            if (&prev->list == head)
                continue;
            distance = sqrt(pow(pos->data.x - prev->data.x, 2) + pow(pos->data.y - prev->data.y, 2));
            len = segmentLen;
            count = ceil(distance / len);
            start = GcodePointAlloc();
            if (start == NULL) {
                logcImpl(2, "Base/PluginGcode/gcode_point.c:214", "Unable to allocate memory\n");
                return -1;
            }
            start->data.x = prev->data.x;
            start->data.y = prev->data.y;
            start->data.z = prev->data.z;
            ring_put_last(&start->list, out);
            for (i = 1; i < count; i++) {
                x = prev->data.x + i * (pos->data.x - prev->data.x) / count;
                y = prev->data.y + i * (pos->data.y - prev->data.y) / count;
                point = GcodePointAlloc();
                point->data.x = x;
                point->data.y = y;
                point->data.z = prev->data.z;
                ring_put_last(&point->list, out);
            }
            end = GcodePointAlloc();
            end->data.x = pos->data.x;
            end->data.y = pos->data.y;
            end->data.z = pos->data.z;
            ring_put_last(&end->list, out);
        }
    }
    return 0;
}

struct ring_link *GcodePointReadFirstLayer(char *fileName, float segmentLen)
{
    if (fileName == NULL)
        return NULL;
    FILE *fp = fopen(fileName, "r");
    if (fp == NULL) {
        logcImpl(2, "Base/PluginGcode/gcode_point.c:254", "open file: %s fail\n", fileName);
        return NULL;
    }
    GcodePointData previous = {0};
    bool started = false;
    struct ring_link *points = malloc(sizeof(struct ring_link));
    struct ring_link *layer = malloc(sizeof(struct ring_link));
    ring_clear(points);
    ring_clear(layer);
    float lastLayerHight = 0;
    char line[1024] = {0};
    while (fgets(line, sizeof(line), fp) != NULL) {
        char cmd[1024] = {0};
        memcpy(cmd, line, sizeof(cmd));
        if (GcodePointIsMove(cmd) && started) {
            GcodePoint *point = GcodePointParse(line, &previous);
            if (point == NULL) {
                fclose(fp);
                return NULL;
            }
            bool isHigher = lastLayerHight < point->data.z;
            if (point->data.extrude && isHigher) {
                int size = list_count(points);
                logcImpl(1, "Base/PluginGcode/gcode_point.c:294",
                         "size = %d, point->data.z = %f lastLayerHight = %f\n", size, point->data.z, lastLayerHight);
                if (size < 20 || lastLayerHight <= 0.0001) {
                    lastLayerHight = point->data.z;
                    GcodePointListFree(points);
                    memcpy(&previous, &point->data, sizeof(previous));
                    ring_put_last(&point->list, points);
                    continue;
                }
                logcImpl(1, "Base/PluginGcode/gcode_point.c:306", "isNewLayer\n");
                free(point);
                GcodePointInterpolate(points, size, segmentLen, layer);
                GcodePointListFree(points);
                break;
            } else {
                memcpy(&previous, &point->data, sizeof(previous));
                ring_put_last(&point->list, points);
            }
        } else if (strncmp(cmd, "M104", 4) == 0 && !started) {
            logcImpl(1, "Base/PluginGcode/gcode_point.c:323", "M104\n");
            started = true;
        } else if (strncmp(cmd, "G92", 3) == 0 && started) {
            logcImpl(1, "Base/PluginGcode/gcode_point.c:328", "G92\n");
        } else if (strncmp(cmd, ";End", 4) == 0) {
            bool isLow = previous.z < 0.5;
            int count = list_count(points);
            logcImpl(1, "Base/PluginGcode/gcode_point.c:334", "previous.z = %f size = %d\n", previous.z, count);
            if (isLow || count > 20) {
                logcImpl(1, "Base/PluginGcode/gcode_point.c:338", "isNewLayer\n");
                GcodePointInterpolate(points, count, segmentLen, layer);
            }
            GcodePointListFree(points);
            logcImpl(1, "Base/PluginGcode/gcode_point.c:345", "END\n");
            break;
        }
    }
    if (fp != NULL)
        fclose(fp);
    GcodePointListFree(points);
    free(points);
    int listCount = list_count(layer);
    logcImpl(1, "Base/PluginGcode/gcode_point.c:358", "list_count=%d\n", listCount);
    return layer;
}

double GcodePointMax(double a, double b)
{
    return a > b ? a : b;
}

double GcodePointMin(double a, double b)
{
    return a < b ? a : b;
}

void GcodePointRange(float *points, int count)
{
    float maxX = points[0];
    float maxY = points[1];
    float minX = points[0];
    float minY = points[1];
    int i;

    for (i = 0; i < count; i++) {
        maxX = GcodePointMax(maxX, points[i * 3]);
        minX = GcodePointMin(minX, points[i * 3]);
        maxY = GcodePointMax(maxY, points[i * 3 + 1]);
        minY = GcodePointMin(minY, points[i * 3 + 1]);
    }
    logcImpl(1, "Base/PluginGcode/gcode_point.c:385", "max_x=%f\n", maxX);
    logcImpl(1, "Base/PluginGcode/gcode_point.c:386", "min_x=%f\n", minX);
    logcImpl(1, "Base/PluginGcode/gcode_point.c:387", "max_y=%f\n", maxY);
    logcImpl(1, "Base/PluginGcode/gcode_point.c:388", "min_y=%f\n", minY);
    modelMaxX = maxX;
    modelMaxY = maxY;
    modelMinX = minX;
    modelMinY = minY;
}

int GcodePointGetRange(float *maxX, float *maxY, float *minX, float *minY)
{
    *maxX = modelMaxX;
    *maxY = modelMaxY;
    *minX = modelMinX;
    *minY = modelMinY;
    return 0;
}

int GcodePointRangeValid(void)
{
    if (modelMaxX < 0.0001 || modelMaxY < 0.0001 || modelMinX < 0.0001 || modelMinY < 0.0001)
        return 0;
    return 1;
}

void GcodePointSetMoveOffset(float x, float y, float z)
{
    moveXOffset = x;
    moveYOffset = y;
    moveZOffset = z;
}

bool GcodePointCheckMoveOffset(void)
{
    logcImpl(1, "Base/PluginGcode/gcode_point.c:422",
             "model_max_x=%f move_x_offset=%f devMaxSize.x=%d model_max_y=%f move_y_offset=%f devMaxSize.y=%d",
             modelMaxX, moveXOffset, ShareStateGetUpdataPara().stepperXMax / 100, modelMaxY, moveYOffset,
             ShareStateGetUpdataPara().stepperYMax / 100);
    if (modelMaxX - moveXOffset >= ShareStateGetUpdataPara().stepperXMax / 100 ||
        modelMaxY - moveYOffset >= ShareStateGetUpdataPara().stepperYMax / 100) {
        logcImpl(2, "Base/PluginGcode/gcode_point.c:426", "move offset causes position to exceed X or Y range limit");
        return true;
    }
    return false;
}

int GcodePointGetFirstLayer(char *fileName, float segmentLen)
{
    struct ring_link *layer;
    GcodePoint *pos, *n;
    int i = 0;

    logcImpl(1, "Base/PluginGcode/gcode_point.c:440", "start!!!\n");
    logcImpl(1, "Base/PluginGcode/gcode_point.c:441", "segmentLen = %f\n", segmentLen);
    modelMaxX = 0;
    modelMaxY = 0;
    modelMinX = 0;
    modelMinY = 0;
    layer = GcodePointReadFirstLayer(fileName, segmentLen);
    if (layer != NULL) {
        struct ring_link *head = layer;
        int count = list_count(layer) - 1;

        if (count < 1) {
            logcImpl(1, "Base/PluginGcode/gcode_point.c:452", "points less than 0\n");
            return -1;
        }
        json_object *array = json_object_new_array();
        float points[count * 3];

        logcImpl(1, "Base/PluginGcode/gcode_point.c:459", "points num=%d\n", count);
        /* As stock: the walk starts at the first point's link, so its rows are points 2 to n and then the list head
         * read as a point, whose row is stored one past the array (notes/issues/master_server.md, gcode_point.c). */
        RING_EACH_TAKING(pos, n, head->next, list) {
            json_object *row = json_object_new_array();

            json_object_array_add(row, json_object_new_int((int)(pos->data.x * 1000.0f)));
            json_object_array_add(row, json_object_new_int((int)(pos->data.y * 1000.0f)));
            json_object_array_add(row, json_object_new_int((int)(pos->data.z * 1000.0f)));
            json_object_array_add(array, row);
            points[i * 3] = pos->data.x;
            points[i * 3 + 1] = pos->data.y;
            points[i * 3 + 2] = pos->data.z;
            i++;
        }
        logcImpl(1, "Base/PluginGcode/gcode_point.c:475", "get layer range");
        GcodePointRange(points, count);
        GcodePointListFree(layer);
        free(layer);
        json_object_to_file_ext(FileManagerGetPointCloudGcodeReductionPointPath(), array, JSON_C_TO_STRING_PRETTY);
        json_object_put(array);
        malloc_trim(0);
    }
    return 0;
}
