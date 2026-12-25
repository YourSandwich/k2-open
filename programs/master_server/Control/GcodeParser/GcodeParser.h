/* The readers of gcode comments: one object per slicer, each reader gets one line of the file and says whether that line
 * is the one it knows (GcodeParser.c picks the object, CrealityParser.c holds what all slicers share). */
#ifndef GCODEPARSER_H
#define GCODEPARSER_H

#include <stddef.h>

typedef struct GcodeParser {
    char *name;                                                      /* of the slicer, set when a line names it */
    char *(*match)(char *line);                                      /* +0x04 */
    int (*isSmallThumbnailBegin)(char *line);                        /* +0x08 */
    int (*isLargeThumbnailBegin)(char *line);                        /* +0x0c */
    int (*isThumbnailEnd)(char *line);                               /* +0x10 */
    char *(*thumbnailData)(char *line);                              /* +0x14 */
    int (*layerHeight)(char *line, double *mm);                      /* +0x18 */
    int (*printTime)(char *line, unsigned int *seconds);                      /* +0x1c */
    int (*filamentLengths)(char *line, double *mm);                  /* +0x20: of 16 filaments, -1 behind the last */
    int (*minX)(char *line, double *mm);                             /* +0x24 */
    int (*minY)(char *line, double *mm);                             /* +0x28 */
    int (*minZ)(char *line, double *mm);                             /* +0x2c */
    int (*maxX)(char *line, double *mm);                             /* +0x30 */
    int (*maxY)(char *line, double *mm);                             /* +0x34 */
    int (*maxZ)(char *line, double *mm);                             /* +0x38 */
    char *(*material)(char *line);                                   /* +0x3c */
    char *(*colours)(char *line);                                    /* +0x40 */
    char *(*filamentIds)(char *line);                                /* +0x44 */
    char *(*filamentWeights)(char *line);                            /* +0x48 */
    int (*maxPrintTemps)(char *line, double *bed, double *extruder); /* +0x4c */
    char *(*printerModel)(char *line);                               /* +0x50 */
    int (*nozzleDiameter)(char *line, double *mm);                   /* +0x54 */
    int (*printableHeight)(char *line, double *mm);                  /* +0x58 */
    char *(*software)(char *line);                                   /* +0x5c: in memory of its own */
} GcodeParser;

_Static_assert(offsetof(GcodeParser, match) == 0x04, "stock offset");
_Static_assert(sizeof(GcodeParser) == 0x60, "stock objects are 0x60 bytes apart");

/* text: what one match of a regular expression found in line, on the stack. */
#define COPY_MATCH(text, line, match) \
    int text##Length = (match).end - (match).start; \
    char text[text##Length + 1]; \
    memset(text, 0, text##Length + 1); \
    memcpy(text, &line[(match).start], text##Length); \
    text[text##Length] = 0

extern GcodeParser crealityParser; /* 0x23f4a4 */
extern GcodeParser prusaParser;
extern GcodeParser curaParser;
extern GcodeParser simplifyParser;
extern GcodeParser *gcodeParsers[4];

GcodeParser *GcodeParserGetByGrep(char *fileName);
GcodeParser *GcodeParserGetByName(char *fileName);
GcodeParser *GcodeParserGetByLine(char *line);

/* CrealityParser.c */
char *GcodeFindName(char *line, char **names, int count);             /* 0x101fe4 */
void GcodeCutLineEnd(char *text);                                     /* 0x102084 */
char *CrealityMatch(char *line);                                      /* 0x102124 */
int CrealityIsSmallThumbnailBegin(char *line);                        /* 0x102158 */
int CrealityIsLargeThumbnailBegin(char *line);                        /* 0x1021d4 */
int CrealityIsThumbnailEnd(char *line);                               /* 0x102234 */
char *CrealityThumbnailData(char *line);                              /* 0x102294 */
int CrealityLayerHeight(char *line, double *mm);                      /* 0x1022c8 */
int CrealityPrintTime(char *line, unsigned int *seconds);                      /* 0x10253c */
int CrealityFilamentLengths(char *line, double *mm);                  /* 0x102bb0 */
int CrealityMinX(char *line, double *mm);                             /* 0x102f34 */
int CrealityMinY(char *line, double *mm);                             /* 0x102f90 */
int CrealityMinZ(char *line, double *mm);                             /* 0x102fec */
int CrealityMaxX(char *line, double *mm);                             /* 0x103048 */
int CrealityMaxY(char *line, double *mm);                             /* 0x1030a4 */
int CrealityMaxZ(char *line, double *mm);                             /* 0x103100 */
char *CrealityMaterial(char *line);                                   /* 0x10315c */
char *CrealityColours(char *line);                                    /* 0x103290 */
char *CrealityFilamentIds(char *line);                                /* 0x10330c */
char *CrealityFilamentWeights(char *line);                            /* 0x103388 */
int CrealityMaxPrintTemps(char *line, double *bed, double *extruder); /* 0x103404 */
char *CrealityPrinterModel(char *line);                               /* 0x10357c */
int CrealityNozzleDiameter(char *line, double *mm);                   /* 0x1035e4 */
int CrealityPrintableHeight(char *line, double *mm);                  /* 0x1036ec */
char *CrealitySoftware(char *line);                                   /* 0x10383c */

/* PrusaParser.c */
char *PrusaMatch(char *line);                    /* 0x1009d0 */
int PrusaPrintTime(char *line, unsigned int *seconds);    /* 0x100a04 */
int PrusaFilamentLength(char *line, double *mm); /* 0x100c84 */
char *PrusaMaterial(char *line);                 /* 0x100e28 */
int PrusaLayerHeight(char *line, double *mm);    /* 0x100e90 */
int PrusaIsSmallThumbnailBegin(char *line);      /* 0x100fdc */
int PrusaIsLargeThumbnailBegin(char *line);      /* 0x101134 */
int PrusaIsThumbnailEnd(char *line);             /* 0x10128c */
char *PrusaColours(char *line);                  /* 0x1012d0 */

/* SimplifyParser.c */
char *SimplifyMatch(char *line);                    /* 0x10157c */
int SimplifyLayerHeight(char *line, double *mm);    /* 0x1015b0 */
int SimplifyPrintTime(char *line, unsigned int *seconds);    /* 0x1016fc */
int SimplifyFilamentLength(char *line, double *mm); /* 0x10190c */
char *SimplifyMaterial(char *line);                 /* 0x101a70 */
char *SimplifyColours(char *line);                  /* 0x101ad8 */

/* CuraParser.c */
char *CuraMatch(char *line); /* 0x101d80 */

#endif
