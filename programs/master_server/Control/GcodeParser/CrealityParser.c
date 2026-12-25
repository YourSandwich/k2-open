/* What Creality Print writes into a gcode file's comments, and the readers all slicers share. GPLv3. */
#include <stdlib.h>
#include <string.h>

#include "AiMode.h"
#include "GcodeParser.h"
#include "SystemCmd.h"

/* The first of the names that line holds. */
char *GcodeFindName(char *line, char **names, int count)
{
    char *name = NULL;
    for (int i = 0; i < count; i++) {
        if (strstr(line, names[i]) != NULL) {
            name = names[i];
            break;
        }
    }
    return name;
}

void GcodeCutLineEnd(char *text)
{
    char *end = strstr(text, "\r\n");
    if (end != NULL) {
        *end = 0;
        return;
    }
    char *newline = strchr(text, '\n');
    if (newline != NULL) {
        *newline = 0;
        return;
    }
    char *carriageReturn = strchr(text, '\r');
    if (carriageReturn != NULL) {
        *carriageReturn = 0;
        return;
    }
}

static char *names[] = {"Creality_Cloud", "Creality"};

char *CrealityMatch(char *line)
{
    return GcodeFindName(line, names, 2);
}

int CrealityIsSmallThumbnailBegin(char *line)
{
    if (strstr(line, "png begin 48*48") != NULL || strstr(line, "png begin 96*96") != NULL ||
        strstr(line, "thumbnail begin 96x96") != NULL) {
        return 1;
    }
    return 0;
}

int CrealityIsLargeThumbnailBegin(char *line)
{
    if (strstr(line, "png begin 300*300") != NULL || strstr(line, "thumbnail begin 300x300") != NULL) {
        return 1;
    }
    return 0;
}

int CrealityIsThumbnailEnd(char *line)
{
    if (strstr(line, "png end") != NULL || strstr(line, "thumbnail end") != NULL) {
        return 1;
    }
    return 0;
}

char *CrealityThumbnailData(char *line)
{
    char *data = line + 2;
    GcodeCutLineEnd(data);
    return data;
}

int CrealityLayerHeight(char *line, double *mm)
{
    if (strstr(line, "Layer height:") != NULL) {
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

int CrealityPrintTime(char *line, unsigned int *seconds)
{
    if (strstr(line, "TIME:") != NULL) {
        char *pattern = "[0-9]{1,10}";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        unsigned int numbers[5] = {0};
        for (int i = 0; i < count; i++) {
            COPY_MATCH(text, line, matches[i]);
            numbers[i] = atoll(text);
        }
        *seconds = numbers[0];
        return 1;
    }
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
    if (strstr(line, "total estimated time:") != NULL) {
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

int CrealityFilamentLengths(char *line, double *mm)
{
    if (strstr(line, "Filament used:") != NULL) {
        char *pattern = "[0-9]+(.[0-9]+)?|[0-9]+(.[0-9]+)?";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        if (count <= 0) {
            return 1;
        }
        COPY_MATCH(text, line, matches[0]);
        *mm = atof(text) * 1000.0 + 0.5;
        return 1;
    }
    if (strstr(line, "filament used [mm]") != NULL) {
        char *pattern = "[0-9]+(\\.[0-9]+)?(,\\s*[0-9]+(\\.[0-9]+)?)*";
        SystemCmdMatch matches[5] = {0};
        int count = SystemCmdRegexMatch(line, pattern, matches, 5);
        if (count <= 0) {
            return 1;
        }
        COPY_MATCH(text, line, matches[0]);
        char *number = strtok(text, ", ");
        double *next = mm;
        int filaments = 0;
        while (number != NULL) {
            double length = atof(number);
            *next = length;
            next++;
            filaments++;
            if (filaments >= 16) {
                break;
            }
            number = strtok(NULL, ", ");
        }
        if (filaments < 16) {
            *next = -1.0;
        }
        return 1;
    }
    return 0;
}

static void ReadNumberBehind(char *line, char *key, double *number)
{
    char *text = strstr(line, key) + strlen(key);
    *number = atof(text);
}

int CrealityMinX(char *line, double *mm)
{
    if (strstr(line, "; MINX = ") != NULL) {
        ReadNumberBehind(line, "; MINX = ", mm);
        return 1;
    }
    return 0;
}

int CrealityMinY(char *line, double *mm)
{
    if (strstr(line, "; MINY = ") != NULL) {
        ReadNumberBehind(line, "; MINY = ", mm);
        return 1;
    }
    return 0;
}

int CrealityMinZ(char *line, double *mm)
{
    if (strstr(line, "; MINZ = ") != NULL) {
        ReadNumberBehind(line, "; MINZ = ", mm);
        return 1;
    }
    return 0;
}

int CrealityMaxX(char *line, double *mm)
{
    if (strstr(line, "; MAXX = ") != NULL) {
        ReadNumberBehind(line, "; MAXX = ", mm);
        return 1;
    }
    return 0;
}

int CrealityMaxY(char *line, double *mm)
{
    if (strstr(line, "; MAXY = ") != NULL) {
        ReadNumberBehind(line, "; MAXY = ", mm);
        return 1;
    }
    return 0;
}

int CrealityMaxZ(char *line, double *mm)
{
    if (strstr(line, "; MAXZ = ") != NULL) {
        ReadNumberBehind(line, "; MAXZ = ", mm);
        return 1;
    }
    return 0;
}

char *CrealityMaterial(char *line)
{
    char *material = NULL;
    if (strstr(line, "Material Type:") != NULL) {
        material = strstr(line, "Material Type:") + 14;
        GcodeCutLineEnd(material);
    } else if (strstr(line, "filament_type = ") != NULL) {
        material = strstr(line, "filament_type = ") + 16;
        GcodeCutLineEnd(material);
    } else if (strstr(line, "Material Name:") != NULL) {
        material = strstr(line, "Material Name:") + 14;
        GcodeCutLineEnd(material);
    } else if (strstr(line, "Material name:") != NULL) {
        material = strstr(line, "Material name:") + 14;
        GcodeCutLineEnd(material);
    }
    return material;
}

char *CrealityColours(char *line)
{
    char *text = NULL;
    if (line == NULL) {
        return NULL;
    }
    if (strstr(line, "default_filament_colour = ") != NULL) {
        text = strstr(line, "default_filament_colour = ") + 26;
        GcodeCutLineEnd(text);
    }
    return text;
}

char *CrealityFilamentIds(char *line)
{
    char *text = NULL;
    if (line == NULL) {
        return NULL;
    }
    if (strstr(line, "filament_ids = ") != NULL) {
        text = strstr(line, "filament_ids = ") + 15;
        GcodeCutLineEnd(text);
    }
    return text;
}

char *CrealityFilamentWeights(char *line)
{
    char *text = NULL;
    if (line == NULL) {
        return NULL;
    }
    if (strstr(line, "; filament used [g] = ") != NULL) {
        text = strstr(line, "; filament used [g] = ") + 22;
        GcodeCutLineEnd(text);
    }
    return text;
}

int CrealityMaxPrintTemps(char *line, double *bed, double *extruder)
{
    if (strstr(line, "max_print_temp = ") == NULL) {
        return 0;
    }
    char *text = strstr(line, "max_print_temp = ") + 17;
    char *pattern = "([0-9]+(\\.[0-9]+)?),([0-9]+(\\.[0-9]+)?)";
    SystemCmdMatch matches[5] = {0};
    int count = SystemCmdRegexMatch(text, pattern, matches, 5);
    if (count <= 0) {
        return 0;
    }
    int bedLength = matches[1].end - matches[1].start;
    char bedText[32];
    memset(bedText, 0, sizeof(bedText));
    memcpy(bedText, text + matches[1].start, bedLength);
    *bed = atof(bedText);
    int extruderLength = matches[3].end - matches[3].start;
    char extruderText[32];
    memset(extruderText, 0, sizeof(extruderText));
    memcpy(extruderText, text + matches[3].start, extruderLength);
    *extruder = atof(extruderText);
    return 1;
}

char *CrealityPrinterModel(char *line)
{
    if (strstr(line, "printer_model = ") == NULL) {
        return NULL;
    }
    char *model = strstr(line, "printer_model = ") + 16;
    GcodeCutLineEnd(model);
    return model;
}

int CrealityNozzleDiameter(char *line, double *mm)
{
    if (strstr(line, "nozzle_diameter = ") == NULL) {
        return 0;
    }
    char *text = strstr(line, "nozzle_diameter = ") + 18;
    char *pattern = "([0-9]+(\\.[0-9]+)?)";
    SystemCmdMatch matches[3] = {0};
    int count = SystemCmdRegexMatch(text, pattern, matches, 3);
    if (count <= 0) {
        return 0;
    }
    int length = matches[1].end - matches[1].start;
    char number[32];
    memset(number, 0, sizeof(number));
    memcpy(number, text + matches[1].start, length);
    *mm = atof(number);
    return 1;
}

int CrealityPrintableHeight(char *line, double *mm)
{
    char *text = NULL;
    if (strstr(line, "printable_height = ") != NULL) {
        text = strstr(line, "printable_height = ") + 19;
    } else if (strstr(line, "max_z_height: ") != NULL) {
        text = strstr(line, "max_z_height: ") + 14;
    } else {
        return 0;
    }
    char *pattern = "([0-9]+(\\.[0-9]+)?)";
    SystemCmdMatch matches[3] = {0};
    int count = SystemCmdRegexMatch(text, pattern, matches, 3);
    if (count <= 0) {
        return 0;
    }
    int length = matches[1].end - matches[1].start;
    char number[32];
    memset(number, 0, sizeof(number));
    memcpy(number, text + matches[1].start, length);
    *mm = atof(number);
    return 1;
}

char *CrealitySoftware(char *line)
{
    char *text = NULL;
    if (strstr(line, "generated by ") != NULL) {
        text = strstr(line, "generated by ") + 13;
    } else if (strstr(line, "Generated by ") != NULL) {
        text = strstr(line, "Generated by ") + 13;
    } else {
        return NULL;
    }
    GcodeCutLineEnd(text);
    char *version = strstr(text, " V");
    if (version != NULL) {
        *version = 0;
    }
    int length = strlen(text);
    char *software = malloc(length + 1);
    if (software != NULL) {
        strcpy(software, text);
    }
    return software;
}
