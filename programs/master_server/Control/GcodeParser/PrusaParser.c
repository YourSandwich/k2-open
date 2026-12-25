/* What PrusaSlicer and its relatives, OrcaSlicer and BambuStudio among them, write into a gcode file's comments.
 * GPLv3. */
#include <stdlib.h>
#include <string.h>

#include "AiMode.h"
#include "GcodeParser.h"
#include "SystemCmd.h"

static char *names[] = {"PrusaSlicer", "OrcaSlicer", "SuperSlicer", "SliCR-3D", "BambuStudio", "A3dp-Slicer"};

char *PrusaMatch(char *line)
{
    return GcodeFindName(line, names, 6);
}

int PrusaPrintTime(char *line, unsigned int *seconds)
{
    if (strstr(line, "estimated printing time (normal mode)") != NULL) {
        char *pattern = "[0-9]{1,3}";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        int numbers[5] = {0};
        for (int i = 0; i < count; i++) {
            COPY_MATCH(text, line, matches[i]);
            numbers[i] = atoi(text);
        }
        switch (count) {
        case 1:
            *seconds = numbers[0];
            break;
        case 2:
            *seconds = numbers[0] * 60 + numbers[1];
            break;
        case 3:
            *seconds = (numbers[0] * 60 + numbers[1]) * 60 + numbers[2];
            break;
        case 4:
            *seconds = ((numbers[0] * 24 + numbers[1]) * 60 + numbers[2]) * 60 + numbers[3];
            break;
        }
        return 1;
    }
    return 0;
}

int PrusaFilamentLength(char *line, double *mm)
{
    if (strstr(line, "filament used [mm]") != NULL) {
        char *pattern = "[0-9]+(\\.[0-9]+)?(,\\s*[0-9]+(\\.[0-9]+)?)*";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        if (count <= 0) {
            return 1;
        }
        COPY_MATCH(text, line, matches[0]);
        char *number = strtok(text, ", ");
        double sum = 0.0;
        while (number != NULL) {
            double length = atof(number);
            sum += length;
            number = strtok(NULL, ", ");
        }
        *mm = sum;
        return 1;
    }
    return 0;
}

char *PrusaMaterial(char *line)
{
    char *text = NULL;
    if (strstr(line, "filament_type = ") != NULL) {
        text = strstr(line, "filament_type = ") + 16;
        GcodeCutLineEnd(text);
    }
    return text;
}

int PrusaLayerHeight(char *line, double *mm)
{
    if (strstr(line, "; layer_height") != NULL) {
        char *pattern = "[0-9]+(.[0-9]+)?|[0-9]+(.[0-9]+)?";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        if (count <= 0) {
            return 1;
        }
        COPY_MATCH(text, line, matches[0]);
        *mm = atof(text);
        return 1;
    }
    return 0;
}

int PrusaIsSmallThumbnailBegin(char *line)
{
    if (strstr(line, "thumbnail begin") != NULL) {
        char *pattern = "[0-9]{1,10}";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        if (count <= 0) {
            return 1;
        }
        COPY_MATCH(text, line, matches[0]);
        int width = atoi(text);
        if (width < 300) {
            return 1;
        }
    }
    return 0;
}

int PrusaIsLargeThumbnailBegin(char *line)
{
    if (strstr(line, "thumbnail begin") != NULL) {
        char *pattern = "[0-9]{1,10}";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        if (count <= 0) {
            return 1;
        }
        COPY_MATCH(text, line, matches[0]);
        int width = atoi(text);
        if (width >= 300) {
            return 1;
        }
    }
    return 0;
}

int PrusaIsThumbnailEnd(char *line)
{
    if (strstr(line, "thumbnail end") != NULL) {
        return 1;
    }
    return 0;
}

char *PrusaColours(char *line)
{
    char *text = NULL;
    if (line == NULL) {
        return NULL;
    }
    if (strstr(line, "filament_colour = ") != NULL) {
        text = strstr(line, "filament_colour = ") + 18;
        GcodeCutLineEnd(text);
    }
    return text;
}
