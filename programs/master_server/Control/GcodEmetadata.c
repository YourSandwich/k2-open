/* What a gcode file says about its print: times, temperatures, filaments and pictures, read from its comments into the
 * print's record, and whether the file fits this printer. GPLv3. */
#define _GNU_SOURCE
#include "GcodEmetadata.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "AiMode.h"
#include "FileManager.h"
#include "GcodeManager.h"
#include "GcodeParser/GcodeParser.h"
#include "SaveFile.h"
#include "SystemCmd.h"
#include "base64.h"
#include "logc.h"

#define TAIL_SIZE 0x80000

static int ValidateGcodeCompatibilityIndependent(PrintInfoJob *job);

static int ReadTaskId(char *line, char *id, size_t size)
{
    if (line == NULL || id == NULL || size == 0) {
        return 0;
    }
    char *text = strstr(line, "creality_task_id");
    if (text == NULL) {
        return 0;
    }
    text += strlen("creality_task_id");
    while (*text == ' ' || *text == '\t' || *text == ':' || *text == '=') {
        text++;
    }
    size_t i = 0;
    while (text[i] != 0 && size > i + 1) {
        if (text[i] == '\r' || text[i] == '\n' || text[i] == ' ' || text[i] == '\t') {
            break;
        }
        id[i] = text[i];
        i++;
    }
    id[i] = 0;
    return i != 0;
}

static char *materials[] = {"PLA", "PETG", "PET", "TPU", "PA", "ABS", "ASA", "PC", "PLA-CF", "PA-CF", "PET-CF"};

/* These four readers are older than the parsers and nothing calls them. */
int GcodEmetadataPrintTime(char *line, unsigned int *seconds)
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
        }
        return 1;
    }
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

int GcodEmetadataFilamentLength(char *line, double *mm)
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

int GcodEmetadataLayerHeight(char *line, double *mm)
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

int GcodEmetadataMaterial(char *line, char *material)
{
    char *text = NULL;
    if (strstr(line, "Material Type:") != NULL) {
        text = strstr(line, "Material Type:") + 14;
    } else if (strstr(line, "filament_type = ") != NULL) {
        text = strstr(line, "filament_type = ") + 16;
    } else if (strstr(line, "Material Name:") != NULL) {
        text = strstr(line, "Material Name:") + 14;
    } else if (strstr(line, "Material name:") != NULL) {
        text = strstr(line, "Material name:") + 14;
    } else {
        return 0;
    }
    char *end = strstr(text, "\r\n");
    char *newline = strchr(text, '\n');
    char *carriageReturn = strchr(text, '\r');
    if (end != NULL) {
        *end = 0;
    } else if (newline != NULL) {
        *newline = 0;
    } else if (carriageReturn != NULL) {
        *carriageReturn = 0;
    }
    int count = sizeof(materials) / sizeof(materials[0]);
    for (int i = 0; i < count; i++) {
        if (strcmp(text, materials[i]) == 0) {
            strcat(material, text);
            return 1;
        }
    }
    return 0;
}

/* The byte of the first move. */
static void FindGcodeStart(FILE *file, int *start)
{
    char head[TAIL_SIZE] = {0};
    fseek(file, 0, SEEK_SET);
    fread(head, 1, sizeof(head), file);
    char *pattern = "\n[G][0-1]+[ \f\n\r\t\v].*\n";
    SystemCmdMatch matches[5] = {0};
    int count = SystemCmdRegexMatch(head, pattern, matches, 5);
    if (count > 0) {
        logcImpl(1, "Control/GcodEmetadata.c:314", "gcode start byte = %d", matches[0].start);
        *start = matches[0].start;
    }
}

/* The byte of the last command, found in the file read backwards. */
static void FindGcodeEnd(FILE *file, int *end)
{
    fseek(file, 0, SEEK_END);
    int size = ftell(file);
    char tail[TAIL_SIZE] = {0};
    if (size < TAIL_SIZE) {
        fseek(file, 0, SEEK_SET);
        fread(tail, 1, sizeof(tail), file);
    } else {
        fseek(file, -TAIL_SIZE, SEEK_END);
        fread(tail, 1, sizeof(tail), file);
    }
    SystemCmdReverseText(tail);
    char *pattern = "\n.*[ \f\n\r\t\v][0-9]+[MG]\n";
    SystemCmdMatch matches[5] = {0};
    int count = SystemCmdRegexMatch(tail, pattern, matches, 5);
    if (count > 0) {
        int byte = size - matches[0].start;
        logcImpl(1, "Control/GcodEmetadata.c:353", "gcode end byte = %d", byte);
        *end = byte;
    }
}

/* "#RRGGBBAA;..." loses the opacity of each colour. */
static void CutOpacity(char *colours)
{
    if (colours == NULL) {
        return;
    }
    char *from = colours;
    char *to = colours;
    while (*from != 0) {
        char *colour = from;
        int length = 0;
        int hasOpacity = 0;
        while (colour[length] != 0 && colour[length] != ';') {
            length++;
        }
        if (length == 9 && colour[0] == '#') {
            hasOpacity = 1;
        }
        if (hasOpacity) {
            memmove(to, colour, 7);
            to += 7;
        } else if (length > 0) {
            if (to != colour) {
                memmove(to, colour, length);
            }
            to += length;
        }
        from = colour + length;
        if (*from == ';') {
            *to++ = ';';
            from++;
        }
    }
    *to = 0;
}

#define COPY_COMMENT(field, comment)                                                                                   \
    __builtin_memset(field, 0, sizeof(field));                                                                         \
    memcpy(field, comment, strlen(comment) < sizeof(field) ? strlen(comment) : sizeof(field) - 1)

int GcodEmetadataReadFile(char *path, PrintInfoJob *job)
{
    if (path == NULL) {
        logcImpl(2, "Control/GcodEmetadata.c:410", "path is empty !!\n");
        return 0;
    }
    for (int i = 0; i < 16; i++) {
        job->filamentLengths[i] = -1.0;
    }
    logcImpl(1, "Control/GcodEmetadata.c:418", "get gcode para from gcode gile");
    if (job->thumbnailPath != NULL) {
        char *slash = strrchr(job->thumbnailPath, '/');
        if (slash != NULL) {
            char dir[256] = {0};
            memcpy(dir, job->thumbnailPath, slash - job->thumbnailPath);
            if (access(dir, F_OK) != 0) {
                char cmd[300] = {0};
                snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", dir);
                char output[1024] = {0};
                if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                    logcImpl(2, "Control/GcodEmetadata.c:433", "system fail! res = %s\n", output);
                }
            }
        }
    }
    struct stat info;
    int error = lstat(path, &info);
    if (error == 0) {
        job->fileSize = info.st_size;
        job->fileTime = info.st_ctime;
    } else {
        logcImpl(2, "Control/GcodEmetadata.c:445", "%s get info error !", path);
    }
    GcodeParser *parser = GcodeParserGetByName(path);
    if (parser == NULL) {
        logcImpl(2, "Control/GcodEmetadata.c:449", "Gcode Parser Get By Name fail\n");
        return 0;
    }
    if (parser->name != NULL) {
        int length = strlen(parser->name);
        memcpy(job->software, parser->name,
               (size_t)length < sizeof(job->software) - 1 ? (size_t)length : sizeof(job->software) - 1);
    }
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/GcodEmetadata.c:461", "gcode file open failed = %s\n", path);
        return 0;
    }
    int fd = -1;
    logcImpl(1, "Control/GcodEmetadata.c:469", "start read gcode file image");
    unsigned int printTime = 0;
    double filament __attribute__((unused)) = 0.0;
    double layerHeight = 0.0;
    char *material = NULL;
    char *text = NULL;
    job->printerModel[0] = 0;
    job->nozzleDiameter = 0.0;
    job->printableHeight = 0.0;
    job->maxPrintTemp = 0;
    double minX = 0.0;
    double minY = 0.0;
    double minZ = 0.0;
    double maxX = 0.0;
    double maxY = 0.0;
    double maxZ = 0.0;
    bool isPicture = false;
    bool hasPicture = false;
    bool isTail = false;
    bool hasTime = false;
    char line[2048] = {0};
    int encodedLength = 0;
    char encoded[4096] = {0};
    while (fgets(line, sizeof(line), file) != NULL) {
        double bedTemp, extruderTemp;
        double nozzle;
        double height;
        if (job->gcodePrintId[0] == 0 && ReadTaskId(line, job->gcodePrintId, sizeof(job->gcodePrintId)) != 0) {
            logcImpl(1, "Control/GcodEmetadata.c:496", "Found creality_task_id = %s", job->gcodePrintId);
        }
        if (!isTail && (strncmp(line, "G0 X", 4) == 0 || strncmp(line, "G1 X", 4) == 0)) {
            if (hasTime) {
                break;
            }
            isTail = true;
            int position = ftell(file);
            fseek(file, 0, SEEK_END);
            int left = ftell(file) - position;
            if (left > TAIL_SIZE) {
                fseek(file, -TAIL_SIZE, SEEK_END);
            } else {
                fseek(file, -left, SEEK_END);
            }
        } else if (parser->printTime(line, &printTime) != 0) {
            job->printTime = printTime;
            hasTime = true;
        } else if (parser->filamentLengths(line, job->filamentLengths) != 0) {
            for (int i = 0; i < 16; i++) {
                if (job->filamentLengths[i] >= 0.0) {
                    job->filamentLength += job->filamentLengths[i];
                } else {
                    break;
                }
            }
        } else if (parser->layerHeight(line, &layerHeight) != 0) {
            job->layerHeightMm = layerHeight;
            logcImpl(1, "Control/GcodEmetadata.c:534", "layer_height = %f", job->layerHeightMm);
        } else if (parser->minX(line, &minX) != 0) {
        } else if (parser->minY(line, &minY) != 0) {
        } else if (parser->minZ(line, &minZ) != 0) {
        } else if (parser->maxX(line, &maxX) != 0) {
            job->modelSizeX = maxX - minX;
        } else if (parser->maxY(line, &maxY) != 0) {
            job->modelSizeY = maxY - minY;
        } else if (parser->maxZ(line, &maxZ) != 0) {
            job->modelHeightMm = maxZ - minZ;
        } else if ((material = parser->material(line)) != NULL) {
            COPY_COMMENT(job->material, material);
            logcImpl(1, "Control/GcodEmetadata.c:570", "material type = %s", job->material);
        } else if ((text = parser->colours(line)) != NULL) {
            COPY_COMMENT(job->multiColorMap, text);
            CutOpacity(job->multiColorMap);
            logcImpl(1, "Control/GcodEmetadata.c:577", "material colors = %s", job->multiColorMap);
        } else if ((text = parser->filamentIds(line)) != NULL) {
            COPY_COMMENT(job->materialIds, text);
            logcImpl(1, "Control/GcodEmetadata.c:583", "material Ids = %s", job->materialIds);
        } else if ((text = parser->filamentWeights(line)) != NULL) {
            COPY_COMMENT(job->filamentWeights, text);
            logcImpl(1, "Control/GcodEmetadata.c:589", "material filament_weight = %s", job->filamentWeights);
        } else if (parser->maxPrintTemps(line, &bedTemp, &extruderTemp) != 0) {
            job->bedMaxTemp = bedTemp;
            job->extruderMaxTemp = extruderTemp;
            logcImpl(1, "Control/GcodEmetadata.c:595", "Found max_print_temp: bed=%.1f°C, extruder=%.1f°C", bedTemp,
                     extruderTemp);
        } else if ((text = parser->printerModel(line)) != NULL) {
            strncpy(job->printerModel, text, sizeof(job->printerModel) - 1);
            job->printerModel[sizeof(job->printerModel) - 1] = 0;
            logcImpl(1, "Control/GcodEmetadata.c:600", "Found printer_model = %s", job->printerModel);
        } else if (parser->nozzleDiameter(line, &nozzle) != 0) {
            job->nozzleDiameter = nozzle;
            logcImpl(1, "Control/GcodEmetadata.c:604", "Found nozzle_diameter = %.3f mm", nozzle);
        } else if (parser->printableHeight(line, &height) != 0) {
            job->printableHeight = height;
            logcImpl(1, "Control/GcodEmetadata.c:608", "Found printable_height = %.2f mm", height);
        } else if ((text = parser->software(line)) != NULL) {
            strncpy(job->softwareFromFile, text, sizeof(job->softwareFromFile) - 1);
            job->softwareFromFile[sizeof(job->softwareFromFile) - 1] = 0;
            logcImpl(1, "Control/GcodEmetadata.c:613", "Found software_from_file = %s", job->softwareFromFile);
            free(text);
        } else if (strncmp(line, "START_PRINT ", 12) == 0) {
            char *pattern = "[0-9]{1,3}(\\.[0-9]*)?";
            SystemCmdMatch matches[5] = {0};
            int count = SystemCmdRegexMatch(line, pattern, matches, 5);
            double temps[5] = {0};
            for (int i = 0; i < count; i++) {
                COPY_MATCH(number, line, matches[i]);
                temps[i] = atof(number);
            }
            job->extruderTemp = temps[0];
            job->bedTemp = temps[1];
            logcImpl(1, "Control/GcodEmetadata.c:635", "get target temp readBuff = %s", line);
            logcImpl(1, "Control/GcodEmetadata.c:636", "nozzle_target_temp = %f", job->extruderTemp);
            logcImpl(1, "Control/GcodEmetadata.c:637", "bed_target_temp = %f", job->bedTemp);
        } else if (strncmp(line, "M141 S", 6) == 0 || strncmp(line, "M191 S", 6) == 0) {
            char *pattern = "[0-9]{1,3}.[0-9]*";
            SystemCmdMatch matches[5] = {0};
            int count __attribute__((unused)) = SystemCmdRegexMatch(line, pattern, matches, 5);
            COPY_MATCH(number, line, matches[1]);
            double temp = atof(number);
            job->chamberTemp = temp > job->chamberTemp ? temp : job->chamberTemp;
            logcImpl(1, "Control/GcodEmetadata.c:655", "get target temp readBuff = %s", line);
            logcImpl(1, "Control/GcodEmetadata.c:656", "cavity_target_temp = %f", job->chamberTemp);
        } else if (fd == -1 && parser->isSmallThumbnailBegin(line) != 0) {
            isPicture = true;
            if (job->thumbnailPath != NULL) {
                fd = open(job->thumbnailPath, O_RDWR | O_CREAT | O_TRUNC, 0777);
                if (fd < 0) {
                    logcImpl(3, "Control/GcodEmetadata.c:663", "open %s failed.Fd = %d.", job->thumbnailPath, fd);
                }
            }
        } else if (fd > 0 && parser->isThumbnailEnd(line) != 0) {
            if (!hasPicture && isPicture) {
                hasPicture = true;
                isPicture = false;
                char picture[4096] = {0};
                int length = Base64_decode((unsigned char *)picture, sizeof(picture), encoded,
                                                       strlen(encoded));
                int written = write(fd, picture, length);
                logcImpl(1, "Control/GcodEmetadata.c:678", "write image file len = %d, state = ", written,
                         strerror(errno));
            }
        } else if (isPicture) {
            char *data = line + 2;
            if (data == NULL) {
                break;
            }
            char *end = strstr(data, "\r\n");
            char *newline = strchr(data, '\n');
            char *carriageReturn = strchr(data, '\r');
            if (end != NULL) {
                *end = 0;
            } else if (newline != NULL) {
                *newline = 0;
            } else if (carriageReturn != NULL) {
                *carriageReturn = 0;
            }
            strcat(encoded, data);
            encodedLength += strlen(data);
            if (encodedLength > 2048) {
                int rest = encodedLength % 4;
                int whole = encodedLength - rest;
                char block[whole + 1];
                memset(block, 0, whole + 1);
                memcpy(block, encoded, whole);
                char tail[4] = {0};
                memcpy(tail, &encoded[whole], rest);
                memset(encoded, 0, sizeof(encoded));
                memcpy(encoded, tail, rest);
                encodedLength = rest;
                char picture[4096] = {0};
                int length = Base64_decode((unsigned char *)picture, sizeof(picture), block, strlen(block));
                int written = write(fd, picture, length);
                logcImpl(1, "Control/GcodEmetadata.c:717", "write image file len = %d, state = ", written,
                         strerror(errno));
            }
        }
        memset(line, 0, sizeof(line));
    }
    logcImpl(1, "Control/GcodEmetadata.c:723", "save local gcode thumbnail finish\n");
    logcImpl(1, "Control/GcodEmetadata.c:726", "准备调用ValidateGcodeCompatibilityIndependent函数,para指针: %p", job);
    if (job == NULL) {
        logcImpl(3, "Control/GcodEmetadata.c:728", "para参数为NULL,无法进行校验");
    } else {
        logcImpl(1, "Control/GcodEmetadata.c:730", "para参数有效,开始调用校验函数");
        ValidateGcodeCompatibilityIndependent(job);
        logcImpl(1, "Control/GcodEmetadata.c:732", "ValidateGcodeCompatibilityIndependent函数调用完成");
    }
    FindGcodeStart(file, &job->gcodeStartByte);
    FindGcodeEnd(file, &job->gcodeEndByte);
    fclose(file);
    close(fd);
    if (hasPicture) {
        logcImpl(1, "Control/GcodEmetadata.c:745", "save local gcode thumbnail finish\n");
        return 1;
    } else {
        logcImpl(2, "Control/GcodEmetadata.c:749", "There is no thumbnail for this gcode file\n");
        char source[4096] = {0};
        strcat(source, FileManagerGetDefaultFileIconPath());
        if (GcodeManagerIsUnpackedDir(path)) {
            char picture[4096] = {0};
            strcat(picture, path);
            char *suffix = strrchr(picture, '.');
            if (suffix != NULL) {
                *suffix = 0;
            }
            strcat(picture, "_small.png");
            if (access(picture, F_OK) == 0) {
                __builtin_memset(source, 0, sizeof(source));
                strcat(source, picture);
            }
        }
        char cmd[8704] = {0};
        snprintf(cmd, sizeof(cmd), "cp '%s' '%s' && sync", source, job->thumbnailPath);
        char output[1024] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/GcodEmetadata.c:779", "system fail! res = %s\n", output);
        }
    }
    return 0;
}

int GcodEmetadataSaveImage(char *path, PrintInfoJob *job, int target)
{
    if (path == NULL || job->previewPath == NULL) {
        logcImpl(2, "Control/GcodEmetadata.c:795", "path is empty !!\n");
        return 0;
    }
    logcImpl(1, "Control/GcodEmetadata.c:800", "start get local gcode Normal");
    int saved = 0;
    char *slash = strrchr(job->previewPath, '/');
    if (slash != NULL) {
        char dir[256] = {0};
        memcpy(dir, job->previewPath, slash - job->previewPath);
        if (access(dir, F_OK) != 0) {
            char cmd[300] = {0};
            snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", dir);
            char output[1024] = {0};
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/GcodEmetadata.c:816", "system fail! res = %s\n", output);
            }
        }
    }
    int fd = -1;
    GcodeParser *parser = GcodeParserGetByName(path);
    if (parser == NULL) {
        logcImpl(2, "Control/GcodEmetadata.c:824", "Gcode Parser Get By Name fail\n");
        return saved;
    }
    logcImpl(1, "Control/GcodEmetadata.c:829", "current gcode file = %s", path);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/GcodEmetadata.c:832", "gcode file open failed = %s\n", path);
        return saved;
    } else {
        logcImpl(1, "Control/GcodEmetadata.c:836", "start read gcode file photo");
        int encodedLength = 0;
        char encoded[4096] = {0};
        unsigned int numbers[10] = {0};
        bool isPicture = false;
        bool hasPicture = false;
        char line[2048] = {0};
        while (fgets(line, sizeof(line), file) != NULL) {
            if (strstr(line, "G0 X") != NULL || strstr(line, "G1 X") != NULL) {
                break;
            }
            if (parser->isLargeThumbnailBegin(line) != 0) {
                isPicture = true;
                int count = 0;
                char *next = NULL;
                char *word = strtok_r(line, " ", &next);
                while (word != NULL) {
                    count++;
                    if (count > 5) {
                        float number = atof(word);
                        if (number <= 0) {
                            numbers[count - 6] = 0;
                        } else {
                            numbers[count - 6] = (unsigned int)(number * 100 + 0.5);
                        }
                        logcImpl(1, "Control/GcodEmetadata.c:862", "photoParaBuf[%d] = %d", count - 6,
                                 numbers[count - 6]);
                    }
                    word = strtok_r(NULL, " ", &next);
                }
                fd = open(job->previewPath, O_RDWR | O_CREAT | O_TRUNC, 0777);
                if (fd < 0) {
                    logcImpl(3, "Control/GcodEmetadata.c:869", "open %s failed.Fd = %d.", job->previewPath, fd);
                }
            } else if (fd > 0 && parser->isThumbnailEnd(line) != 0) {
                if (!hasPicture && isPicture) {
                    hasPicture = true;
                    isPicture = false;
                    char picture[4096] = {0};
                    int length = Base64_decode((unsigned char *)picture, sizeof(picture), encoded,
                                                           strlen(encoded));
                    int written = write(fd, picture, length);
                    logcImpl(1, "Control/GcodEmetadata.c:883", "write image file len = %d, state = ", written,
                             strerror(errno));
                    break;
                }
            } else if (fd > 0 && isPicture) {
                char *data = line + 2;
                char *end = strstr(data, "\r\n");
                char *newline = strchr(data, '\n');
                char *carriageReturn = strchr(data, '\r');
                if (end != NULL) {
                    *end = 0;
                } else if (newline != NULL) {
                    *newline = 0;
                } else if (carriageReturn != NULL) {
                    *carriageReturn = 0;
                }
                strcat(encoded, data);
                encodedLength += strlen(data);
                if (encodedLength > 2048) {
                    int rest = encodedLength % 4;
                    int whole = encodedLength - rest;
                    char block[whole + 1];
                    memset(block, 0, whole + 1);
                    memcpy(block, encoded, whole);
                    char tail[4] = {0};
                    memcpy(tail, &encoded[whole], rest);
                    memset(encoded, 0, sizeof(encoded));
                    memcpy(encoded, tail, rest);
                    encodedLength = rest;
                    char picture[4096] = {0};
                    int length = Base64_decode((unsigned char *)picture, sizeof(picture), block,
                                                           strlen(block));
                    int written = write(fd, picture, length);
                    logcImpl(1, "Control/GcodEmetadata.c:921", "write image file len = %d, state = ", written,
                             strerror(errno));
                }
            }
            memset(line, 0, sizeof(line));
        }
        if (hasPicture) {
            logcImpl(1, "Control/GcodEmetadata.c:929", "save local gcode Normal finish\n");
            job->previewStartPixel = numbers[0];
            job->previewEndPixel = numbers[1];
            job->modelHeight = numbers[2];
            job->layerHeight = numbers[3];
            saved = 1;
        } else {
            logcImpl(2, "Control/GcodEmetadata.c:937", "There is no Normal for this gcode file\n");
            char source[4096] = {0};
            if (target == 1) {
                strcat(source, FileManagerGetDefaultFilePrintPhotoPath());
            } else {
                strcat(source, FileManagerGetDefaultFilePreviewPath());
            }
            if (GcodeManagerIsUnpackedDir(path)) {
                char picture[4096] = {0};
                strcat(picture, path);
                char *suffix = strrchr(picture, '.');
                if (suffix != NULL) {
                    *suffix = 0;
                }
                strcat(picture, ".png");
                if (access(picture, F_OK) == 0) {
                    __builtin_memset(source, 0, sizeof(source));
                    strcat(source, picture);
                }
            }
            char cmd[8704] = {0};
            snprintf(cmd, sizeof(cmd), "cp '%s' '%s' && sync", source, job->previewPath);
            char output[1024] = {0};
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/GcodEmetadata.c:968", "system fail! res = %s\n", output);
            }
            saved = 1;
        }
        fclose(file);
        close(fd);
    }
    return saved;
}

/* 0: the file fits this printer; else the first thing that does not: 1 slicer, 2 model, 3 nozzle, 4 height, 5 bed, 6 extruder. */
static int ValidateGcodeCompatibilityIndependent(PrintInfoJob *job)
{
    logcImpl(1, "Control/GcodEmetadata.c:986", "开始G-code兼容性独立校验");
    if (job == NULL) {
        logcImpl(3, "Control/GcodEmetadata.c:990", "ValidateGcodeCompatibilityIndependent: file_data is NULL!");
        return -1;
    }
    logcImpl(1, "Control/GcodEmetadata.c:995", " 系统设备配置信息");
    SystemConfig config = SaveFileGetSystemConfig();
    logcImpl(1, "Control/GcodEmetadata.c:999", "设备型号ID: %d", config.model);
    logcImpl(1, "Control/GcodEmetadata.c:1000", "设备型号字符串: %s",
             config.modelStr[0] != 0 ? config.modelStr : "(empty)");
    logcImpl(1, "Control/GcodEmetadata.c:1001", "设备最大打印高度: %d mm", config.bedHeight);
    UpdataPara para = ShareStateGetUpdataPara();
    double nozzle = 0.4;
    bool isDefault = true;
    if (ShareStateGetNozzleDiameterReady() != 0 && para.nozzleDiameter > 0) {
        nozzle = para.nozzleDiameter / 1000.0;
        isDefault = false;
        logcImpl(1, "Control/GcodEmetadata.c:1012", "获取到真实喷嘴直径: %.3f mm", nozzle);
    } else {
        logcImpl(2, "Control/GcodEmetadata.c:1014", "使用默认喷嘴直径: %.3f mm (Klipper可能未启动或数据未就绪)",
                 nozzle);
    }
    logcImpl(1, "Control/GcodEmetadata.c:1017", "设备喷嘴直径: %.3f mm (使用%s)", nozzle,
             isDefault ? "默认值" : "真实值");
    logcImpl(1, "Control/GcodEmetadata.c:1018", "设备最大热床温度: %d°C", para.bedMaxTemp);
    logcImpl(1, "Control/GcodEmetadata.c:1019", "设备最大挤出机温度: %d°C", para.extruderMaxTemp);
    job->fileCheckResult = 0;
    char *printerModel = job->printerModel;
    double fileNozzle = job->nozzleDiameter;
    double fileHeight = job->printableHeight;
    double fileBedTemp = job->bedMaxTemp;
    double fileExtruderTemp = job->extruderMaxTemp;
    char *software = job->softwareFromFile;
    logcImpl(1, "Control/GcodEmetadata.c:1033", "文件名: %s", job->fileName);
    logcImpl(1, "Control/GcodEmetadata.c:1034", "文件中的打印机型号: %s",
             printerModel[0] != 0 ? printerModel : "(empty)");
    logcImpl(1, "Control/GcodEmetadata.c:1035", "文件中的喷嘴直径: %.3f mm", fileNozzle);
    logcImpl(1, "Control/GcodEmetadata.c:1036", "文件中的可打印高度: %.2f mm", fileHeight);
    logcImpl(1, "Control/GcodEmetadata.c:1037", "文件中的热床温度: %.1f°C", fileBedTemp);
    logcImpl(1, "Control/GcodEmetadata.c:1038", "文件中的挤出机温度: %.1f°C", fileExtruderTemp);
    logcImpl(1, "Control/GcodEmetadata.c:1039", "文件中的软件来源: %s",
             software != NULL && software[0] != 0 ? software : "(empty)");
    char *expectedSoftware = "Creality";
    if (software != NULL && software[0] != 0) {
        if (strncmp(software, expectedSoftware, strlen(expectedSoftware)) == 0) {
            logcImpl(1, "Control/GcodEmetadata.c:1045", "软件来源匹配: %s", software);
        } else {
            logcImpl(1, "Control/GcodEmetadata.c:1048", "软件来源不支持! 文件software: %s, 期望: %s", software,
                     expectedSoftware);
            if (job->fileCheckResult == 0) {
                job->fileCheckResult = 1;
            }
        }
    } else {
        logcImpl(1, "Control/GcodEmetadata.c:1053", "软件来源信息不完整，跳过校验 (software为空)");
    }
    char *model = config.modelStr;
    if (printerModel != NULL && printerModel[0] != 0 && model != NULL && model[0] != 0) {
        bool isSame = false;
        char *expectedModel = NULL;
        if (strcasecmp(model, "F008") == 0) {
            expectedModel = "Creality K2 PLUS";
            if (strcasecmp(printerModel, "Creality K2 Plus") == 0) {
                isSame = true;
            }
        } else if (strcasecmp(model, "F012") == 0) {
            expectedModel = "Creality K2 Pro";
            if (strcasecmp(printerModel, "Creality K2 Pro") == 0) {
                isSame = true;
            }
        } else if (strcasecmp(model, "F021") == 0) {
            expectedModel = "Creality K2";
            if (strcasecmp(printerModel, "Creality K2") == 0) {
                isSame = true;
            }
        } else if (strcasecmp(model, "F031") == 0) {
            expectedModel = "Creality K3";
            if (strcasecmp(printerModel, "Creality K3") == 0) {
                isSame = true;
            }
        } else if (strcasecmp(model, "F038") == 0) {
            expectedModel = "Creality F038";
            if (strcasecmp(printerModel, "Creality F038") == 0) {
                isSame = true;
            }
        } else if (strcasecmp(model, "F025") == 0) {
            expectedModel = "Creality Sermoon M300";
            if (strcasecmp(printerModel, "Creality Sermoon M300") == 0) {
                isSame = true;
            }
        } else if (strcasecmp(model, "GS-04") == 0) {
            expectedModel = "Creality GS-04";
            if (strcasecmp(printerModel, "Creality GS-04") == 0) {
                isSame = true;
            }
        } else if (strcasecmp(model, "Z2") == 0) {
            expectedModel = "Creality Z2";
            if (strcasecmp(printerModel, "Creality Z2") == 0) {
                isSame = true;
            }
        } else {
            logcImpl(1, "Control/GcodEmetadata.c:1107", "设备型号 %s 不需要机型校验，跳过", model);
        }
        if (expectedModel != NULL) {
            if (isSame) {
                logcImpl(1, "Control/GcodEmetadata.c:1113", "机型匹配: 设备型号=%s, 文件机型=%s", model, printerModel);
            } else {
                logcImpl(1, "Control/GcodEmetadata.c:1116", "机型不匹配! 设备型号=%s (期望: %s), 文件机型=%s", model,
                         expectedModel, printerModel);
                if (job->fileCheckResult == 0) {
                    job->fileCheckResult = 2;
                }
            }
        }
    } else {
        logcImpl(1, "Control/GcodEmetadata.c:1122", "机型信息不完整，跳过校验");
        logcImpl(1, "Control/GcodEmetadata.c:1123", "文件机型: %s", printerModel != NULL ? printerModel : "(null)");
        logcImpl(1, "Control/GcodEmetadata.c:1124", "设备型号: %s", model != NULL ? model : "(null)");
    }
    double deviceNozzle = nozzle;
    if (fileNozzle > 0.0 && deviceNozzle > 0.0) {
        if (fabs(fileNozzle - deviceNozzle) <= 0.001) {
            logcImpl(1, "Control/GcodEmetadata.c:1132", "喷嘴直径匹配: %.3f mm", deviceNozzle);
        } else {
            logcImpl(1, "Control/GcodEmetadata.c:1135", "喷嘴直径不匹配! 文件喷嘴: %.3f mm, 设备喷嘴: %.3f mm",
                     fileNozzle, deviceNozzle);
            if (job->fileCheckResult == 0) {
                job->fileCheckResult = 3;
            }
        }
    } else {
        logcImpl(1, "Control/GcodEmetadata.c:1140", "喷嘴直径信息不完整，跳过校验");
        logcImpl(1, "Control/GcodEmetadata.c:1141", "文件喷嘴直径: %.3f mm", fileNozzle);
        logcImpl(1, "Control/GcodEmetadata.c:1142", "设备喷嘴直径: %.3f mm", deviceNozzle);
    }
    int deviceHeight = config.bedHeight;
    if (fileHeight > 0.0 && deviceHeight > 0) {
        if (fileHeight <= deviceHeight) {
            logcImpl(1, "Control/GcodEmetadata.c:1151", "打印高度在限制内: %.2f mm (设备最大: %d mm)", fileHeight,
                     deviceHeight);
        } else {
            logcImpl(1, "Control/GcodEmetadata.c:1154", "打印高度超出限制! 文件高度: %.2f mm, 设备最大: %d mm",
                     fileHeight, deviceHeight);
            if (job->fileCheckResult == 0) {
                job->fileCheckResult = 4;
            }
            logcImpl(1, "Control/GcodEmetadata.c:1157", "  SET fileCheckResult = %d (打印高度超出限制)",
                     job->fileCheckResult);
        }
    } else {
        logcImpl(1, "Control/GcodEmetadata.c:1160", "打印高度信息不完整，跳过校验");
        logcImpl(1, "Control/GcodEmetadata.c:1161", "文件打印高度: %.2f mm", fileHeight);
        logcImpl(1, "Control/GcodEmetadata.c:1162", "设备最大高度: %d mm", deviceHeight);
    }
    unsigned int deviceBedTemp = para.bedMaxTemp;
    unsigned int deviceExtruderTemp = para.extruderMaxTemp;
    if (fileBedTemp > 0.0 && deviceBedTemp != 0) {
        if (fileBedTemp <= deviceBedTemp) {
            logcImpl(1, "Control/GcodEmetadata.c:1173", "热床温度在限制内: %.1f°C (设备最大: %d°C)", fileBedTemp,
                     deviceBedTemp);
        } else {
            logcImpl(1, "Control/GcodEmetadata.c:1176", "热床温度超出限制! 文件温度: %.1f°C, 设备最大: %d°C",
                     fileBedTemp, deviceBedTemp);
            if (job->fileCheckResult == 0) {
                job->fileCheckResult = 5;
            }
        }
    } else {
        logcImpl(1, "Control/GcodEmetadata.c:1181", "SKIP - 热床温度信息不完整，跳过校验");
        logcImpl(1, "Control/GcodEmetadata.c:1182", "文件热床温度: %.1f°C", fileBedTemp);
        logcImpl(1, "Control/GcodEmetadata.c:1183", "设备最大热床温度: %d°C", deviceBedTemp);
    }
    if (fileExtruderTemp > 0.0 && deviceExtruderTemp != 0) {
        if (fileExtruderTemp <= deviceExtruderTemp) {
            logcImpl(1, "Control/GcodEmetadata.c:1190", "挤出机温度在限制内: %.1f°C (设备最大: %d°C)", fileExtruderTemp,
                     deviceExtruderTemp);
        } else {
            logcImpl(1, "Control/GcodEmetadata.c:1193", "挤出机温度超出限制! 文件温度: %.1f°C, 设备最大: %d°C",
                     fileExtruderTemp, deviceExtruderTemp);
            if (job->fileCheckResult == 0) {
                job->fileCheckResult = 6;
            }
        }
    } else {
        logcImpl(1, "Control/GcodEmetadata.c:1198", "挤出机温度信息不完整，跳过校验");
        logcImpl(1, "Control/GcodEmetadata.c:1199", "文件挤出机温度: %.1f°C", fileExtruderTemp);
        logcImpl(1, "Control/GcodEmetadata.c:1200", "设备最大挤出机温度: %d°C", deviceExtruderTemp);
    }
    logcImpl(1, "Control/GcodEmetadata.c:1202", "当前校验结果: %d", job->fileCheckResult);
    logcImpl(1, "Control/GcodEmetadata.c:1203", "G-code兼容性独立校验完成");
    return job->fileCheckResult;
}
