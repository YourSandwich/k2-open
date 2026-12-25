/* What Simplify3D writes into a gcode file's comments. GPLv3. */
#include <stdlib.h>
#include <string.h>

#include "AiMode.h"
#include "GcodeParser.h"
#include "SystemCmd.h"

static char *names[] = {"Simplify"};

char *SimplifyMatch(char *line)
{
    return GcodeFindName(line, names, 1);
}

int SimplifyLayerHeight(char *line, double *mm)
{
    if (strstr(line, "layerHeight") != NULL) {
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

int SimplifyPrintTime(char *line, unsigned int *seconds)
{
    if (strstr(line, "Build time:") != NULL) {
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
            *seconds = numbers[0] * 60;
            break;
        case 2:
            *seconds = (numbers[0] * 60 + numbers[1]) * 60;
            break;
        }
        return 1;
    }
    return 0;
}

int SimplifyFilamentLength(char *line, double *mm)
{
    if (strstr(line, "Filament length:") != NULL) {
        char *pattern = "[0-9]+(.[0-9]+)?|[0-9]+(.[0-9]+)?";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        if (count <= 0) {
            return 1;
        }
        COPY_MATCH(text, line, matches[1]);
        *mm = atof(text) * 1000.0 + 0.5;
        return 1;
    }
    return 0;
}

char *SimplifyMaterial(char *line)
{
    char *text = NULL;
    if (strstr(line, "printMaterial,") != NULL) {
        text = strstr(line, "printMaterial,") + 14;
        GcodeCutLineEnd(text);
    }
    return text;
}

char *SimplifyColours(char *line)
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
