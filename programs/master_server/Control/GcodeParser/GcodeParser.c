/* Picks the slicer parser of a gcode file from the text that names its generator (master-server
 * 0x103b84, 0x103d88, 0x103e8c). Without a match the first parser is returned; NULL only when the file cannot be opened. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AiMode.h"
#include "GcodeParser.h"
#include "SystemCmd.h"
#include "logc.h"

GcodeParser crealityParser = {
    .match = CrealityMatch,
    .isSmallThumbnailBegin = CrealityIsSmallThumbnailBegin,
    .isLargeThumbnailBegin = CrealityIsLargeThumbnailBegin,
    .isThumbnailEnd = CrealityIsThumbnailEnd,
    .thumbnailData = CrealityThumbnailData,
    .layerHeight = CrealityLayerHeight,
    .printTime = CrealityPrintTime,
    .filamentLengths = CrealityFilamentLengths,
    .minX = CrealityMinX,
    .minY = CrealityMinY,
    .minZ = CrealityMinZ,
    .maxX = CrealityMaxX,
    .maxY = CrealityMaxY,
    .maxZ = CrealityMaxZ,
    .material = CrealityMaterial,
    .colours = CrealityColours,
    .filamentIds = CrealityFilamentIds,
    .filamentWeights = CrealityFilamentWeights,
    .maxPrintTemps = CrealityMaxPrintTemps,
    .printerModel = CrealityPrinterModel,
    .nozzleDiameter = CrealityNozzleDiameter,
    .printableHeight = CrealityPrintableHeight,
    .software = CrealitySoftware,
};
GcodeParser prusaParser = {
    .match = PrusaMatch,
    .isSmallThumbnailBegin = PrusaIsSmallThumbnailBegin,
    .isLargeThumbnailBegin = PrusaIsLargeThumbnailBegin,
    .isThumbnailEnd = PrusaIsThumbnailEnd,
    .thumbnailData = CrealityThumbnailData,
    .layerHeight = PrusaLayerHeight,
    .printTime = PrusaPrintTime,
    .filamentLengths = PrusaFilamentLength,
    .minX = CrealityMinX,
    .minY = CrealityMinY,
    .minZ = CrealityMinZ,
    .maxX = CrealityMaxX,
    .maxY = CrealityMaxY,
    .maxZ = CrealityMaxZ,
    .material = PrusaMaterial,
    .colours = PrusaColours,
    .filamentIds = CrealityFilamentIds,
    .filamentWeights = CrealityFilamentWeights,
    .maxPrintTemps = CrealityMaxPrintTemps,
    .printerModel = CrealityPrinterModel,
    .nozzleDiameter = CrealityNozzleDiameter,
    .printableHeight = CrealityPrintableHeight,
    .software = CrealitySoftware,
};
GcodeParser curaParser = {
    .match = CuraMatch,
    .isSmallThumbnailBegin = CrealityIsSmallThumbnailBegin,
    .isLargeThumbnailBegin = CrealityIsLargeThumbnailBegin,
    .isThumbnailEnd = CrealityIsThumbnailEnd,
    .thumbnailData = CrealityThumbnailData,
    .layerHeight = CrealityLayerHeight,
    .printTime = CrealityPrintTime,
    .filamentLengths = CrealityFilamentLengths,
    .minX = CrealityMinX,
    .minY = CrealityMinY,
    .minZ = CrealityMinZ,
    .maxX = CrealityMaxX,
    .maxY = CrealityMaxY,
    .maxZ = CrealityMaxZ,
    .material = CrealityMaterial,
    .colours = PrusaColours,
    .filamentIds = CrealityFilamentIds,
    .filamentWeights = CrealityFilamentWeights,
    .maxPrintTemps = CrealityMaxPrintTemps,
    .printerModel = CrealityPrinterModel,
    .nozzleDiameter = CrealityNozzleDiameter,
    .printableHeight = CrealityPrintableHeight,
    .software = CrealitySoftware,
};
GcodeParser simplifyParser = {
    .match = SimplifyMatch,
    .isSmallThumbnailBegin = CrealityIsSmallThumbnailBegin,
    .isLargeThumbnailBegin = CrealityIsLargeThumbnailBegin,
    .isThumbnailEnd = CrealityIsThumbnailEnd,
    .thumbnailData = CrealityThumbnailData,
    .layerHeight = SimplifyLayerHeight,
    .printTime = SimplifyPrintTime,
    .filamentLengths = SimplifyFilamentLength,
    .minX = CrealityMinX,
    .minY = CrealityMinY,
    .minZ = CrealityMinZ,
    .maxX = CrealityMaxX,
    .maxY = CrealityMaxY,
    .maxZ = CrealityMaxZ,
    .material = SimplifyMaterial,
    .colours = SimplifyColours,
    .filamentIds = CrealityFilamentIds,
    .filamentWeights = CrealityFilamentWeights,
    .maxPrintTemps = CrealityMaxPrintTemps,
    .printerModel = CrealityPrinterModel,
    .nozzleDiameter = CrealityNozzleDiameter,
    .printableHeight = CrealityPrintableHeight,
    .software = CrealitySoftware,
};
GcodeParser *gcodeParsers[4] = {&crealityParser, &prusaParser, &curaParser, &simplifyParser};

GcodeParser *GcodeParserGetByGrep(char *fileName)
{
    if (fileName == NULL)
        return gcodeParsers[0];
    int size = strlen(fileName) + 100;
    char *cmd = malloc(size);
    if (cmd == NULL)
        return gcodeParsers[0];
    memset(cmd, 0, size);
    strcpy(cmd, "grep -i generated '");
    strcat(cmd, fileName);
    strcat(cmd, "'");
    char out[1024] = {0};
    if (!SystemCmdGetOutput(cmd, out, sizeof(out))) {
        free(cmd);
        return gcodeParsers[0];
    }
    free(cmd);
    if (strlen(out) == 0)
        return gcodeParsers[0];
    for (unsigned int i = 0; i < 4; i++) {
        if (gcodeParsers[i]->match(out) != NULL)
            return gcodeParsers[i];
    }
    return gcodeParsers[0];
}

GcodeParser *GcodeParserGetByName(char *fileName)
{
    GcodeParser *parser = NULL;
    FILE *fp = fopen(fileName, "r");

    if (fp == NULL) {
        logcImpl(2, "Control/GcodeParser/GcodeParser.c:167", "gcode file open failed = %s\n", fileName);
        return NULL;
    }
    char line[2048] = {0};
    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strstr(line, "enerated") != NULL)
            break;
    }
    parser = GcodeParserGetByLine(line);
    fclose(fp);
    return parser;
}

GcodeParser *GcodeParserGetByLine(char *line)
{
    unsigned int i;

    for (i = 0; i < 4; i++) {
        gcodeParsers[i]->name = gcodeParsers[i]->match(line);
        if (gcodeParsers[i]->name != NULL)
            return gcodeParsers[i];
    }
    return gcodeParsers[0];
}
