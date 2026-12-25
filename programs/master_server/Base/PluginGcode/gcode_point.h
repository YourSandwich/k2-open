/* First-layer points of a gcode file and the model's x/y range (master-server 0x29260-0x2a6f0). A point is 0x38
 * bytes: its data (copied whole from the previous move) and the list link at +0x30. */
#ifndef GCODE_POINT_H
#define GCODE_POINT_H

#include <stdbool.h>
#include <stddef.h>

#include "ring.h"

typedef struct GcodePointData {
    float x;
    float y;
    float z;
    float e;
    float f;
    float g;
    double opaque18[2];
    unsigned char extrude;
    unsigned char opaque29[0x30 - 0x29];
} GcodePointData;

typedef struct GcodePoint {
    GcodePointData data;
    struct ring_link list;
} GcodePoint;

_Static_assert(offsetof(GcodePointData, extrude) == 0x28, "stock offset");
_Static_assert(sizeof(GcodePointData) == 0x30, "stock copies 0x30 bytes");
_Static_assert(offsetof(GcodePoint, list) == 0x30, "stock offset");
_Static_assert(sizeof(GcodePoint) == 0x38, "stock size");

GcodePoint *GcodePointAlloc(void);
void GcodePointListFree(struct ring_link *head);
void GcodePointListPrint(struct ring_link *head);
GcodePoint *GcodePointParse(char *line, GcodePointData *previous);
int GcodePointIsMove(char *line);
int GcodePointInterpolate(struct ring_link *points, int size, float segmentLen, struct ring_link *out);
struct ring_link *GcodePointReadFirstLayer(char *fileName, float segmentLen);
double GcodePointMax(double a, double b);
double GcodePointMin(double a, double b);
void GcodePointRange(float *points, int count);
int GcodePointGetRange(float *maxX, float *maxY, float *minX, float *minY);
int GcodePointRangeValid(void);
void GcodePointSetMoveOffset(float x, float y, float z);
bool GcodePointCheckMoveOffset(void);
int GcodePointGetFirstLayer(char *fileName, float segmentLen);

#endif
