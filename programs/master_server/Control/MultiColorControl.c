/* Stock never runs this: an older colour match beside colorMatch.cpp, which finds the CFS slot nearest to each colour of
 * a gcode file by CIEDE2000. Only MultiColorControlRequestMatch is called, by GcodeCmdResAnl.c, and all it does is set
 * a flag. GPLv3. */
#define _GNU_SOURCE
#include "MultiColorControl.h"

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <json-c/json.h>

#include "AiMode.h"
#include "FileManager.h"
#include "GcodeCmdResAnl.h"
#include "OrderedMap.h"
#include "PrintControl.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "logc.h"

#define MAX_COLORS 16
#define LIST_FORMAT (JSON_C_TO_STRING_PRETTY | JSON_C_TO_STRING_NOZERO | JSON_C_TO_STRING_NOSLASHESCAPE)

/* One colour of the file and the slot found for it. */
typedef struct MatchInfo {
    bool isUsed;
    unsigned char slot; /* 4 for each box, then the slot; 0xff without a match */
    int unused04;
    unsigned int color;
    char type[16];
    double distance;
} MatchInfo;

typedef struct SlotKey {
    int box;
    int slot;
} SlotKey;

typedef struct DistanceKey {
    int index; /* of the file's colour */
    double distance;
} DistanceKey;

typedef struct DistanceMap {
    OrderedMap *slots;     /* SlotKey to the DistanceKey that got it */
    OrderedMap *distances; /* DistanceKey to its SlotKey, the nearest first */
    unsigned char used[32]; /* by the file's colour */
    int count;
} DistanceMap;

typedef struct FoundEntry {
    MapEntry *entry; /* NULL when the map has none */
} FoundEntry;

typedef struct Rgb {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
} Rgb;

static char *(*matchFile)(char *colors, char *types);
static pthread_mutex_t listLock;
static MatchInfo matchInfo[MAX_COLORS];
static bool isRequested;
static char matchText[256];

static MatchInfo *GetMatchInfo(void)
{
    return matchInfo;
}

static double ToLinear(double value)
{
    return value > 0.04045 ? pow((value + 0.055) / 1.055, 2.4) : value / 12.92;
}

static double LabCurve(double value)
{
    return value > 0.008856 ? pow(value, 1.0 / 3.0) : value * 7.787 + 16.0 / 116.0;
}

void XyzToLabValues(double x, double y, double z, double *l, double *a, double *b)
{
    *l = LabCurve(y) * 116.0 - 16.0;
    *a = (LabCurve(x) - LabCurve(y)) * 500.0;
    *b = (LabCurve(y) - LabCurve(z)) * 200.0;
}

static void RgbToXyz(double red, double green, double blue, double *xyz)
{
    double r = ToLinear(red);
    double g = ToLinear(green);
    double b = ToLinear(blue);
    double whiteX = 0.95047;
    double whiteY = 1.0;
    double whiteZ = 1.08883;
    xyz[0] = r * 0.412453 + g * 0.35758 + b * 0.180423;
    xyz[1] = r * 0.212671 + g * 0.71516 + b * 0.072169;
    xyz[2] = r * 0.019334 + g * 0.119193 + b * 0.950227;
    xyz[0] = xyz[0] / whiteX;
    xyz[1] = xyz[1] / whiteY;
    xyz[2] = xyz[2] / whiteZ;
}

static void XyzToLab(double x, double y, double z, double *lab)
{
    lab[0] = LabCurve(y) * 116.0 - 16.0;
    lab[1] = (LabCurve(x) - LabCurve(y)) * 500.0;
    lab[2] = (LabCurve(y) - LabCurve(z)) * 200.0;
}

double LabDistance(double *lab1, double *lab2)
{
    double l = lab1[0] - lab2[0];
    double a = lab1[1] - lab2[1];
    double b = lab1[2] - lab2[2];
    return sqrt(l * l + a * a + b * b);
}

static double Ciede2000(double *lab1, double *lab2, double kl, double kc, double kh)
{
    double l1 = lab1[0];
    double a1 = lab1[1];
    double b1 = lab1[2];
    double l2 = lab2[0];
    double a2 = lab2[1];
    double b2 = lab2[2];
    double meanL = (l1 + l2) * 0.5;
    double square = (meanL - 50.0) * (meanL - 50.0);
    double deltaL = l2 - l1;
    double sl = square * 0.015 / sqrt(square + 20.0) + 1.0;
    double partL = deltaL / (sl * kl);
    double c1 = sqrt(a1 * a1 + b1 * b1);
    double c2 = sqrt(a2 * a2 + b2 * b2);
    double meanC = (c1 + c2) * 0.5;
    double power = pow(meanC, 7.0);
    double power25 = 6103515625.0;
    double g = (1.0 - sqrt(power / (power + power25))) * 0.5;
    double a2Prime = a2 * (g + 1.0);
    double a1Prime = a1 * (g + 1.0);
    double c2Prime = sqrt(a2Prime * a2Prime + b2 * b2);
    double c1Prime = sqrt(a1Prime * a1Prime + b1 * b1);
    double meanCPrime = (c2Prime + c1Prime) * 0.5;
    double sc = meanCPrime * 0.045 + 1.0;
    double deltaC = c2Prime - c1Prime;
    double partC = deltaC / (sc * kc);
    double h1 = c1Prime > 0.0001 ? atan2(b1, a1Prime) * 57.29577951308232 : 270.0;
    double h2 = c2Prime > 0.0001 ? atan2(b2, a2Prime) * 57.29577951308232 : 270.0;
    if (h1 < 0.0) {
        h1 += 360.0;
    }
    if (h2 < 0.0) {
        h2 += 360.0;
    }
    double meanH = (h1 + h2) * 0.5;
    double deltaH = h2 - h1;
    if (abs((int)deltaH) > 180) {
        meanH += meanH < 180.0 ? 180.0 : -180.0;
        deltaH += h1 >= h2 ? 360.0 : -360.0;
    }
    double difference = 2.0 * sqrt(c1Prime * c2Prime) * sin(deltaH * 0.5 * M_PI / 180.0);
    double t = 1.0 - cosf((meanH - 30.0) * M_PI / 180.0) * 0.17 + cosf(meanH * 2.0 * M_PI / 180.0) * 0.24 +
               cosf((meanH * 3.0 + 6.0) * M_PI / 180.0) * 0.32 - cosf((meanH * 4.0 - 63.0) * M_PI / 180.0) * 0.2;
    double sh = meanCPrime * 0.015 * t + 1.0;
    double partH = difference / (sh * kh);
    double theta = exp(-(meanH - 275.0) * (meanH - 275.0) / 625.0) * 30.0;
    double powerPrime = pow(meanCPrime, 7.0);
    double rc = 2.0 * sqrt(powerPrime / (powerPrime + power25));
    double rt = -rc * sin(2.0 * theta * M_PI / 180.0);
    double distance = sqrt(partL * partL + partC * partC + partH * partH + rt * partC * partH);
    return distance;
}

static double RgbDistance(Rgb *a, Rgb *b)
{
    double red1 = a->red;
    double green1 = a->green;
    double blue1 = a->blue;
    double red2 = b->red;
    double green2 = b->green;
    double blue2 = b->blue;
    double xyz1[3];
    RgbToXyz(red1 / 255.0, green1 / 255.0, blue1 / 255.0, xyz1);
    double xyz2[3];
    RgbToXyz(red2 / 255.0, green2 / 255.0, blue2 / 255.0, xyz2);
    double lab1[3];
    XyzToLab(xyz1[0], xyz1[1], xyz1[2], lab1);
    double lab2[3];
    XyzToLab(xyz2[0], xyz2[1], xyz2[2], lab2);
    return Ciede2000(lab1, lab2, 0.8, 0.6, 0.8);
}

double RedMeanDistance(Rgb a, Rgb b)
{
    int mean = (a.red + b.red) / 2;
    int red = a.red - b.red;
    int green = a.green - b.green;
    int blue = a.blue - b.blue;
    return sqrt((((mean + 512) * red * red) >> 8) + 4 * green * green + (((767 - mean) * blue * blue) >> 8));
}

static void ColorToRgb(unsigned int color, Rgb *rgb)
{
    rgb->red = color >> 16;
    rgb->green = color >> 8;
    rgb->blue = color;
}

static double ColorDistance(unsigned int a, unsigned int b)
{
    Rgb rgbA;
    ColorToRgb(a, &rgbA);
    Rgb rgbB;
    ColorToRgb(b, &rgbB);
    return RgbDistance(&rgbA, &rgbB);
}

static char *SlotName(unsigned char index)
{
    static char *slotNames[24] = {"T1A", "T1B", "T1C", "T1D", "T2A", "T2B", "T2C", "T2D",
                                  "T3A", "T3B", "T3C", "T3D", "T4A", "T4B", "T4C", "T4D"};

    if (index >= sizeof(slotNames) / sizeof(slotNames[0])) {
        return NULL;
    }
    return slotNames[index];
}

static int CountColors(char *colors)
{
    int count = 0;
    if (*colors != 0) {
        count = SystemCmdCountText(colors, ";") + 1;
    }
    return count;
}

/* "#FF0000;;#00FF00" names the first and the third filament: used is 1, 0, 1. */
static int FindUsed(char *colors, unsigned char *used, int size)
{
    int i = 0;
    int filament = 0;
    int count = 0;
    if (colors == NULL || used == NULL || *colors == 0) {
        return count;
    }
    if (colors[i] == ';') {
        if (filament < MAX_COLORS) {
            used[filament++] = 0;
        }
    } else {
        if (filament < MAX_COLORS) {
            used[filament++] = 1;
        }
        count++;
    }
    while (colors[i] != 0 && filament < size) {
        if (colors[i] == ';') {
            if (colors[i + 1] != ';' && colors[i + 1] != 0) {
                if (filament < MAX_COLORS) {
                    used[filament++] = 1;
                }
                count++;
            } else if (filament < MAX_COLORS) {
                used[filament++] = 0;
            }
            i++;
            continue;
        }
        i++;
    }
    return count >= MAX_COLORS ? MAX_COLORS : count;
}

static void NameUsed(char *colors, int count, unsigned char *used, char **names)
{
    (void)colors;
    int next = 0;
    int length = count >= MAX_COLORS ? MAX_COLORS : count;
    for (int i = 0; i < length; i++) {
        if (used[i] == 1) {
            names[next] = SlotName(i);
            next++;
        }
    }
}

static int ParseUseColorByIndex(char *colors, MatchInfo *info)
{
    char *color = NULL;
    int count = 0;
    if (colors == NULL || info == NULL) {
        return -1;
    }
    color = strtok(colors, ";");
    while (color != NULL) {
        if (count >= MAX_COLORS) {
            logcImpl(2, "Control/MultiColorControl.c:421", "ParseUseColorByIndex overflow count:%d", count);
            break;
        }
        color++;
        char *end;
        info->color = strtol(color, &end, 16);
        info->isUsed = true;
        color = strtok(NULL, ";");
        info++;
        count++;
    }
    return 0;
}

static int ParseUseTypeByIndex(char *types, unsigned char *index, MatchInfo *info)
{
    char *type = NULL;
    int length = 0;
    int size = sizeof(info->type) - 2;
    int i = 0;
    if (types == NULL || index == NULL || info == NULL) {
        logcImpl(2, "Control/MultiColorControl.c:446",
                 "ParseUseTypeByIndex invalid input, types:%p index:%p matchInfo:%p", types, index, info);
        return -1;
    }
    logcImpl(1, "Control/MultiColorControl.c:450", "parse use type by index types : %s", types);
    type = strtok(types, ";");
    while (type != NULL) {
        if (i >= MAX_COLORS) {
            logcImpl(2, "Control/MultiColorControl.c:455", "ParseUseTypeByIndex index overflow i:%d", i);
            break;
        }
        logcImpl(1, "Control/MultiColorControl.c:458", "parse use type by index ptmp : %s, index[%d] = '%c' (0x%02X)",
                 type, i, index[i] != 0 ? index[i] : '0', index[i]);
        if (index[i] != 0) {
            length = strlen(type) < (size_t)size ? strlen(type) : (size_t)size - 1;
            logcImpl(1, "Control/MultiColorControl.c:462", "memcpy(matchInfo->type, ptmp, len) : %s, len : %d", type,
                     length);
            memset(info->type, 0, sizeof(info->type));
            memcpy(info->type, type, length);
            info->type[length] = 0;
            logcImpl(1, "Control/MultiColorControl.c:466", "matchInfo->type after memcpy : %s", info->type);
            info++;
        }
        i++;
        type = strtok(NULL, ";");
    }
    return 0;
}

static int CompareSlots(void *a, void *b)
{
    SlotKey *slotA = a;
    SlotKey *slotB = b;
    int orderA = ((slotA->box << 16) & 0xff0000) | (slotA->slot & 0xff);
    int orderB = ((slotB->box << 16) & 0xff0000) | (slotB->slot & 0xff);
    if (orderA < orderB) {
        return -1;
    }
    if (orderA > orderB) {
        return 1;
    }
    return 0;
}

static int CompareDistances(void *a, void *b)
{
    DistanceKey *distanceA = a;
    DistanceKey *distanceB = b;
    if (distanceA->distance < distanceB->distance) {
        return -1;
    }
    if (distanceA->distance > distanceB->distance) {
        return 1;
    }
    if (distanceA->index < distanceB->index) {
        return -1;
    }
    if (distanceA->index > distanceB->index) {
        return 1;
    }
    return 0;
}

static DistanceMap *InitColorDistanceMap(void)
{
    DistanceMap *map = malloc(sizeof(DistanceMap));
    if (map == NULL) {
        logcImpl(1, "Control/MultiColorControl.c:541", "InitColorDistanceMap malloc 失败");
        return NULL;
    }
    memset(map, 0, sizeof(DistanceMap));
    map->slots = OrderedMapCreate(CompareSlots);
    if (map->slots == NULL) {
        goto freeMap;
    }
    map->distances = OrderedMapCreate(CompareDistances);
    if (map->distances == NULL) {
        goto freeSlots;
    }
    memset(map->used, 0, sizeof(map->used));
    map->count = 0;
    return map;
freeSlots:
    OrderedMapDestroy(map->slots);
freeMap:
    free(map);
    return NULL;
}

static void FreeColorDistanceMap(DistanceMap *map)
{
    if (map != NULL) {
        MapIterator iterator = OrderedMapBegin(map->slots);
        while (iterator.node != NULL) {
            free(OrderedMapEntryOf(&iterator)->key);
            OrderedMapNext(&iterator);
        }
        iterator = OrderedMapBegin(map->distances);
        while (iterator.node != NULL) {
            free(OrderedMapEntryOf(&iterator)->key);
            OrderedMapNext(&iterator);
        }
        OrderedMapDestroy(map->slots);
        OrderedMapDestroy(map->distances);
        free(map);
    }
}

static int AddDistance(DistanceMap *map, int box, int slot, int index, double distance)
{
    DistanceKey *distanceKey;
    SlotKey *slotKey;
    int result = -1;
    FoundEntry oldSlot;
    FoundEntry oldDistance;
    oldDistance.entry = NULL;
    oldSlot.entry = NULL;
    if (map == NULL) {
        goto fail;
    }
    distanceKey = malloc(sizeof(DistanceKey));
    if (distanceKey == NULL) {
        goto fail;
    }
    distanceKey->distance = distance;
    distanceKey->index = index;
    oldDistance.entry = OrderedMapFind(map->distances, distanceKey);
    if (oldDistance.entry != NULL) {
        free(distanceKey);
        distanceKey = oldDistance.entry->key;
    }
    slotKey = malloc(sizeof(SlotKey));
    if (slotKey == NULL) {
        goto freeDistance;
    }
    slotKey->box = box;
    slotKey->slot = slot;
    oldSlot.entry = OrderedMapFind(map->slots, slotKey);
    if (oldSlot.entry == NULL) {
        OrderedMapInsert(map->slots, slotKey, NULL);
    } else {
        free(slotKey);
        slotKey = oldSlot.entry->key;
    }
    result = OrderedMapInsert(map->distances, distanceKey, slotKey);
    if (result == 0) {
        return 0;
    }
    if (distanceKey != NULL && oldDistance.entry == NULL) {
        OrderedMapErase(map->distances, distanceKey);
        free(distanceKey);
    }
    if (slotKey != NULL && oldSlot.entry == NULL) {
        OrderedMapErase(map->slots, slotKey);
        free(slotKey);
    }
    return result;
freeDistance:
    if (distanceKey == NULL || oldDistance.entry != NULL) {
        goto fail;
    }
    free(distanceKey);
fail:
    return -1;
}

/* The nearest pairs first: each slot and each colour once. */
static int AssignSlots(DistanceMap *map)
{
    SlotKey *slot = NULL;
    DistanceKey *distance = NULL;
    DistanceKey *owner = NULL;
    int isTaken = 0;
    MapEntry *entry = NULL;
    if (map == NULL) {
        return -1;
    }
    map->count = 0;
    MapIterator iterator = OrderedMapBegin(map->distances);
    while (iterator.node != NULL) {
        distance = OrderedMapEntryOf(&iterator)->key;
        slot = OrderedMapEntryOf(&iterator)->value;
        entry = OrderedMapFind(map->slots, slot);
        if (entry == NULL) {
            return -1;
        }
        if ((unsigned int)distance->index > sizeof(map->used)) {
            return -1;
        }
        isTaken = map->used[distance->index];
        owner = entry->value;
        if (owner == NULL && isTaken == 0) {
            entry->value = distance;
            map->used[distance->index] = 1;
            owner = NULL;
            map->count++;
        }
        OrderedMapNext(&iterator);
    }
    return 0;
}

static int CountAssigned(DistanceMap *map)
{
    if (map == NULL) {
        return -1;
    }
    return map->count;
}

static int GetAssigned(DistanceMap *map, int index, SlotKey **slot, DistanceKey **distance)
{
    if (map == NULL) {
        return -1;
    }
    SlotKey *key = NULL;
    DistanceKey *owner = NULL;
    int isFound = 0;
    if (index < 0 || index >= map->count) {
        return -1;
    }
    MapIterator iterator;
    for (iterator = OrderedMapBegin(map->slots); iterator.node != NULL; OrderedMapNext(&iterator)) {
        key = OrderedMapEntryOf(&iterator)->key;
        owner = OrderedMapEntryOf(&iterator)->value;
        if (key == NULL || owner == NULL) {
            continue;
        }
        if (index > 0) {
            index--;
            continue;
        }
        if (index == 0 && key != NULL && owner != NULL) {
            isFound = 1;
            break;
        }
    }
    if (isFound) {
        *slot = key;
        *distance = owner;
        return 0;
    }
    return -1;
}

static int MatchSlots(ShareMaterialBox *boxes)
{
    double distance = 0.0;
    int i = 0;
    int j = 0;
    int k = 0;
    int result = 0;
    MatchInfo *info = GetMatchInfo();
    DistanceMap *map = NULL;
    map = InitColorDistanceMap();
    if (map == NULL) {
        return -1;
    }
    char *end;
    for (i = 0; i < 4; i++) {
        if (strcmp(boxes[i].state, "connect") != 0) {
            continue;
        }
        for (j = 0; j < 4; j++) {
            if (boxes[i].material[j].rfidFlag == 0) {
                continue;
            }
            if (boxes[i].material[j].rfidFlag != 2 && boxes[i].material[j].editStatus != 1) {
                continue;
            }
            if (boxes[i].material[j].isMatched != 0) {
                continue;
            }
            info = GetMatchInfo();
            distance = 0.0;
            for (k = 0; k < MAX_COLORS; k++) {
                if (strcmp(info->type, boxes[i].material[j].materialType) == 0 && info->isUsed) {
                    int length = strlen(boxes[i].material[j].color);
                    if (length != 8) {
                        continue;
                    }
                    char color[9] = {0};
                    strncpy(color, boxes[i].material[j].color, length);
                    char *text = &color[length - 6];
                    distance = ColorDistance(info->color, strtol(text, &end, 16));
                    AddDistance(map, i, j, k, distance);
                }
                info++;
            }
        }
    }
    AssignSlots(map);
    info = GetMatchInfo();
    SlotKey *slot = NULL;
    DistanceKey *owner = NULL;
    for (i = 0; i < CountAssigned(map); i++) {
        result = GetAssigned(map, i, &slot, &owner);
        if (result < 0) {
            break;
        }
        info[owner->index].slot = (slot->box + 1) * 4 + slot->slot - 4;
        info[owner->index].distance = owner->distance;
        boxes[slot->box].material[slot->slot].isMatched = 1;
    }
    FreeColorDistanceMap(map);
    return result;
}

static void ClearMatchInfo(void)
{
    __builtin_memset(matchInfo, 0, sizeof(matchInfo));
    for (int i = 0; i < MAX_COLORS; i++) {
        matchInfo[i].slot = 0xff;
        matchInfo[i].distance = 4294967295.0;
    }
}

void SetSlotMatched(ShareMaterialBox *boxes, int index, int isMatched)
{
    int box = index < MAX_COLORS ? index / 4 : 0;
    int slot = index % 4;
    boxes[box].material[slot].isMatched = isMatched;
}

static void ClearSlotsMatched(ShareMaterialBox *boxes)
{
    int i = 0;
    int j = 0;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            boxes[i].material[j].isMatched = 0;
        }
    }
}

/* "T1A=T2C T1B=  ": the file's filaments and the slots found for them. */
static char *buildMatchInfo(char *colors, char *types)
{
    char *slotName = NULL;
    unsigned char used[MAX_COLORS] = {0};
    char *names[MAX_COLORS] = {0};
    char usedText[100] = {0};
    int total = 0;
    int count = 0;
    if (colors == NULL || types == NULL) {
        return NULL;
    }
    logcImpl(1, "Control/MultiColorControl.c:955", "types : %s", types);
    logcImpl(1, "Control/MultiColorControl.c:956", "colors : %s", colors);
    UpdataPara para = ShareStateGetUpdataPara();
    MatchInfo *info = GetMatchInfo();
    ClearMatchInfo();
    ClearSlotsMatched(para.materialBox);
    total = CountColors(colors);
    logcImpl(1, "Control/MultiColorControl.c:964", "colorTotalNum : %d", total);
    count = FindUsed(colors, used, sizeof(used));
    logcImpl(1, "Control/MultiColorControl.c:966", "colorUseNum : %d", count);
    NameUsed(colors, total, used, names);
    ParseUseColorByIndex(colors, info);
    ParseUseTypeByIndex(types, used, info);
    MatchSlots(para.materialBox);
    for (int i = 0; i < (total >= MAX_COLORS ? MAX_COLORS : total); i++) {
        snprintf(&usedText[strlen(usedText)], sizeof(usedText) - 1 - strlen(usedText), "%d ", used[i]);
    }
    logcImpl(1, "Control/MultiColorControl.c:976", "colorUseNum : %d, colorTotalNum : %d, colIndex : %s", count, total,
             usedText);
    __builtin_memset(matchText, 0, sizeof(matchText));
    MatchInfo *next = GetMatchInfo();
    for (int i = 0; i < MAX_COLORS; i++) {
        if (!next->isUsed) {
            break;
        }
        slotName = SlotName(next->slot);
        if (names[i] != NULL) {
            int length = strlen(matchText);
            if (slotName != NULL) {
                sprintf(&matchText[length], "%s=%s ", names[i], slotName);
            } else {
                sprintf(&matchText[length], "%s=  ", names[i]);
            }
        }
        next++;
    }
    logcImpl(1, "Control/MultiColorControl.c:997", "the multicolor match info is (%s)", matchText);
    return matchText;
}

static void MatchFiles(struct json_object *files, int *count)
{
    char colors[256] = {0};
    char types[256] = {0};
    char *text = NULL;
    char match[256] = {0};
    int length = json_object_array_length(files);
    for (int i = 0; i < length; i++) {
        struct json_object *item = json_object_array_get_idx(files, i);
        struct json_object *type = json_object_object_get(item, "type");
        if (json_object_get_int(type) == 4) {
            struct json_object *file = json_object_object_get(item, "file");
            MatchFiles(file, count);
        } else {
            struct json_object *path = json_object_object_get(item, "path");
            if (strstr(json_object_get_string(path), FileManagerGetMntSDCARDPath()) == NULL &&
                ShareStateGetDeviceState().udiskMounted[0] == 0) {
                logcImpl(2, "Control/MultiColorControl.c:1031", "U disk connection interrupted\n");
                break;
            }
            struct json_object *name = json_object_object_get(item, "name");
            if (name != NULL) {
                logcImpl(1, "Control/MultiColorControl.c:1037", "===Parse file path:%s", json_object_get_string(name));
            }
            struct json_object *materialColors = SystemCmdJsonGet(item, "materialColors", json_type_string);
            if (materialColors != NULL) {
                const char *value = json_object_get_string(materialColors);
                __builtin_memset(colors, 0, sizeof(colors));
                memcpy(colors, value, strlen(value) < sizeof(colors) ? strlen(value) : sizeof(colors) - 1);
            }
            struct json_object *material = SystemCmdJsonGet(item, "material", json_type_string);
            if (material != NULL) {
                const char *value = json_object_get_string(material);
                __builtin_memset(types, 0, sizeof(types));
                memcpy(types, value, strlen(value) < sizeof(types) ? strlen(value) : sizeof(types) - 1);
            }
            text = matchFile(colors, types);
            __builtin_memset(match, 0, sizeof(match));
            memcpy(match, text, strlen(text) < sizeof(match) ? strlen(text) : sizeof(match) - 1);
            json_object_object_add(item, "match", json_object_new_string_len(match, strlen(match)));
            if (count != NULL) {
                (*count)++;
            }
        }
    }
}

static void MatchFileList(char *folder, int *count)
{
    char *path = NULL;
    if (strstr(folder, FileManagerGetLocalGcodePath()) != NULL) {
        path = FileManagerGetLocalGcodeFileInfoPath();
        logcImpl(1, "Control/MultiColorControl.c:1078", "get user local gcode info dir ptah");
    } else {
        path = FileManagerGetUdiskGcodeFileInfoPath();
        logcImpl(1, "Control/MultiColorControl.c:1082", "get user udisk gcode info dir ptah");
    }
    pthread_mutex_lock(&listLock);
    matchFile = buildMatchInfo;
    struct json_object *list = json_object_from_file(path);
    if (list != NULL) {
        MatchFiles(list, count);
        json_object_to_file_ext(path, list, LIST_FORMAT);
        json_object_put(list);
    }
    pthread_mutex_unlock(&listLock);
}

void MultiColorControlSelectRack(int isSelected)
{
    UpdataPara para = ShareStateGetUpdataPara();
    logcImpl(1, "Control/MultiColorControl.c:1106", "updata rackMaterial selected %d:%d", para.rackMaterial.selected,
             isSelected);
    if (isSelected != para.rackMaterial.selected) {
        para.rackMaterial.selected = isSelected;
        ShareStateSetUpdataPara(para);
        GcodeCmdResAnlParseRackMaterial(NULL);
    }
}

void MultiColorControlModifyMaterial(char *text)
{
    struct json_object *root = json_tokener_parse(text);
    if (root == NULL) {
        logcImpl(1, "Control/MultiColorControl.c:1125", "material data parse fail.");
        return;
    }
    logcImpl(1, "Control/MultiColorControl.c:1128", "updata modify materialData %s", text);
    struct json_object *rack = SystemCmdJsonGet(root, "rackMaterial", json_type_object);
    if (rack != NULL) {
        BoxMaterial material = {0};
        char gcode[256] = {0};
        SaveFileParseBoxMaterial(&material, rack);
        material.rfidFlag = 1;
        if (strlen(material.brand) == 0 && strlen(material.name) == 0 && strlen(material.materialType) == 0) {
            material.editStatus = 2;
            strcat(gcode, "FILAMENT_RACK_MODIFY");
        } else {
            material.editStatus = 1;
            snprintf(gcode, sizeof(gcode), "FILAMENT_RACK_MODIFY COLOR_VALUE=%s MATERIAL_TYPE=%s", &material.color[1],
                     material.filamentId);
        }
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2034, 0);
        logcImpl(1, "Control/MultiColorControl.c:1151", "rack setCmd : %s\n", gcode);
        UpdataPara newPara = ShareStateGetUpdataPara();
        newPara.rackMaterial.info = material;
        ShareStateSetUpdataPara(newPara);
        GcodeCmdResAnlParseRackMaterial(NULL);
    }
    struct json_object *slot = SystemCmdJsonGet(root, "Material", json_type_object);
    if (slot != NULL) {
        int box = 0;
        int index = 0;
        char boxId[6] = {0};
        struct json_object *boxObj = SystemCmdJsonGet(slot, "boxID", json_type_string);
        if (boxObj == NULL) {
            return;
        }
        if (strlen(json_object_get_string(boxObj)) != 2) {
            return;
        }
        memcpy(boxId, json_object_get_string(boxObj), json_object_get_string_len(boxObj));
        logcImpl(1, "Control/MultiColorControl.c:1173", "boxIdStr : %s", boxId);
        if (boxId[1] < '1' || boxId[1] > '4') {
            return;
        }
        box = atoi(&boxId[1]);
        char materialId[6] = {0};
        struct json_object *materialObj = SystemCmdJsonGet(slot, "materialId", json_type_string);
        if (materialObj == NULL) {
            logcImpl(2, "Control/MultiColorControl.c:1180", "get material materialId fail !!\n");
        } else {
            memcpy(materialId, json_object_get_string(materialObj), json_object_get_string_len(materialObj));
        }
        logcImpl(1, "Control/MultiColorControl.c:1182", "updata modify materialData materialID %s", materialId);
        if (materialId[0] < 'A' || materialId[0] > 'D') {
            return;
        }
        index = materialId[0] - 'A';
        BoxMaterial material = ShareStateGetUpdataPara().materialBox[box - 1].material[index];
        SaveFileParseBoxMaterial(&material, slot);
        material.rfidFlag = 1;
        if (strlen(material.brand) == 0 && strlen(material.name) == 0 && strlen(material.materialType) == 0) {
            material.editStatus = 2;
        } else {
            material.editStatus = 1;
            __builtin_memset(material.remainLen, 0, sizeof(material.remainLen));
            strcat(material.remainLen, "100");
        }
        UpdataPara newPara = ShareStateGetUpdataPara();
        newPara.materialBox[box - 1].material[index] = material;
        ShareStateSetUpdataPara(newPara);
        logcImpl(1, "Control/MultiColorControl.c:1205", "updata modify materialData boxId : %d, mId : %d", box, index);
        char gcode[256] = {0};
        snprintf(gcode, sizeof(gcode), "BOX_MODIFY_TN_DATA ADDR=%d NUM=%s PART=color_value DATA=%s\n", box, materialId,
                 &material.color[1]);
        snprintf(&gcode[strlen(gcode)], sizeof(gcode) - strlen(gcode),
                 "BOX_MODIFY_TN_DATA ADDR=%d NUM=%s PART=material_type DATA=%s", box, materialId, material.filamentId);
        strcat(gcode, "\nBOX_UPDATE_SAME_MATERIAL_LIST");
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "script", json_object_new_string(gcode));
        PrintControlQueueRequest("gcode/script", params, 2034, 0);
        logcImpl(1, "Control/MultiColorControl.c:1216", "box setCmd : %s\n", gcode);
        GcodeCmdResAnlParseMaterial();
        MultiColorControlRequestMatch();
    }
    json_object_put(root);
}

void MultiColorControlRequestMatch(void)
{
    isRequested = true;
}

void MultiColorControlRun(void)
{
    if (!isRequested) {
        return;
    }
    if (access(FileManagerGetLocalGcodeFileInfoPath(), F_OK) == 0) {
        MatchFileList(FileManagerGetLocalGcodeFileInfoPath(), NULL);
    }
    if (access(FileManagerGetUdiskGcodeFileInfoPath(), F_OK) == 0) {
        MatchFileList(FileManagerGetUdiskGcodeFileInfoPath(), NULL);
    }
    isRequested = false;
}
