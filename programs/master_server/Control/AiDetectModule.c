/* What master-server asks the camera programs: the calibration of flow and pressure advance (it writes the test's gcode
 * from the printed file's own settings and reads the result out of a picture) and the waste found on klipper's
 * "load_ai" status. No thread of its own. GPLv3. */
#include "AiDetectModule.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <json-c/json.h>

#include "AiMode.h"
#include "AppFuncModule.h"
#include "AppModeSdPrint.h"
#include "AppPrint.h"
#include "CppModule/tnDataBridge.h"
#include "FileManager.h"
#include "Main.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "logc.h"
#include "stl_string.h"

/* contracts/cfs.md, contracts/pause_resume.md */
#define CMD_PAUSE 6006
#define CMD_BOX_TO_SAFE_POS 6134

typedef struct GcodeMaterial {
    int number;
    char colour[20];
    char type[20];
    char id[20];
    int pressureAdvanceOn;
    double pressureAdvance;
} GcodeMaterial;

typedef struct FlowPaParams {
    double outerWallSpeed;
    double accel;
    double decel;
    double decelFactor;
    double maxVolumetricSpeed;
    double layerHeight;
    double outerWallLineWidth;
    GcodeMaterial defaultMaterials[16];
    int defaultMaterialCount;
    GcodeMaterial materials[16];
    int materialCount;
    int tools[100];
    int toolCount;
} FlowPaParams;

typedef struct FlowEmParams {
    double flowRatios[10];
    int flowRatioCount;
    int totalLayers;
    GcodeMaterial defaultMaterials[16];
    int defaultMaterialCount;
    GcodeMaterial materials[16];
    int materialCount;
    int tools[100];
    int toolCount;
} FlowEmParams;

static char *splitNext;
static int wasteHits;

static int ExtractToolNumber(char *line, int *number)
{
    char *pattern = "^T([0-9]+)";
    SystemCmdMatch matches[5];
    int count = SystemCmdRegexMatch(line, pattern, matches, 5);
    if (count == 2 && matches[1].start != -1) {
        int length = matches[1].end - matches[1].start;
        char digits[1024];
        strncpy(digits, &line[matches[1].start], length);
        digits[length] = 0;
        *number = atoi(digits);
        return 1;
    }
    return 0;
}

static char *SplitNext(char *text, const char *separators)
{
    if (text != NULL) {
        splitNext = text;
    }
    if (splitNext == NULL) {
        return NULL;
    }
    char *part = splitNext;
    char *end = strpbrk(part, separators);
    if (end != NULL) {
        *end = 0;
        splitNext = &end[1];
    } else {
        splitNext = NULL;
    }
    return part;
}

static int ExtractMaterialArray(const char *key, const char *value, const char *separators, GcodeMaterial *materials)
{
    int count = 0;
    int number = 0;
    char text[strlen(value) + 1];

    strncpy(text, value, sizeof(text));
    text[sizeof(text) - 1] = 0;
    logcImpl(1, "Control/AiDetectModule.c:142", "ExtractMaterialArray material string: %s\n", text);
    char *part = SplitNext(text, separators);
    while (part != NULL && count < 16) {
        while (*part == ' ') {
            part++;
        }
        if (*part != 0) {
            size_t length = strlen(part);
            if (key != NULL && strcmp(key, "enable_pressure_advance") == 0) {
                int on = atoi(part);
                materials[count].pressureAdvanceOn = on != 0;
            } else if (key != NULL && strcmp(key, "pressure_advance") == 0) {
                materials[count].pressureAdvance = atof(part);
            } else if ((*part == '#' || *part == '0') && length == 7) {
                strncpy(materials[count].colour, part + 1, sizeof(materials[count].colour) - 1);
                materials[count].colour[sizeof(materials[count].colour) - 1] = 0;
            } else if (length == 5) {
                strncpy(materials[count].id, part, sizeof(materials[count].id) - 1);
                materials[count].id[sizeof(materials[count].id) - 1] = 0;
            } else {
                strncpy(materials[count].type, part, sizeof(materials[count].type) - 1);
                materials[count].type[sizeof(materials[count].type) - 1] = 0;
            }
            materials[count].number = number;
            count++;
        }
        number++;
        part = SplitNext(NULL, separators);
    }
    return count;
}

static int SplitKeyValue(char *line, char *key, char **value)
{
    if (line == NULL || key == NULL || value == NULL) {
        return -1;
    }
    char *equals = strchr(line, '=');
    if (equals == NULL) {
        return -1;
    }
    char *start = line;
    while (*start == ';' || isspace((unsigned char)*start)) {
        start++;
    }
    size_t length = equals - start;
    if (length == 0 || length >= 64) {
        return -1;
    }
    while (length > 0 && isspace((unsigned char)start[length - 1])) {
        length--;
    }
    if (length == 0) {
        return -1;
    }
    strncpy(key, start, length);
    key[length] = 0;
    char *text = equals + 1;
    while (*text != 0 && isspace((unsigned char)*text)) {
        text++;
    }
    *value = text;
    return 0;
}

static void ProcessFlowPaParams(char *chunk, __attribute__((unused)) size_t size, void *out)
{
    FlowPaParams *params = out;
    char *line = strtok(chunk, "\n");
    while (line != NULL) {
        int tool = 0;
        char key[64];
        if (strstr(line, ";Outer Wall Speed:") != NULL) {
            if (sscanf(line, ";Outer Wall Speed:%lf", &params->outerWallSpeed) == 1) {
                params->outerWallSpeed = params->outerWallSpeed * 60.0;
                logcImpl(1, "Control/AiDetectModule.c:266", "Outer Wall Speed=%lf\n", params->outerWallSpeed);
            }
        } else if (strstr(line, ";Outer Wall Acceleration:") != NULL) {
            if (sscanf(line, ";Outer Wall Acceleration:%lf", &params->accel) == 1) {
                if (params->accel != 0.0 && params->decel != 0.0) {
                    params->decel = params->accel * (params->decel / 100.0);
                }
                logcImpl(1, "Control/AiDetectModule.c:275", "Outer Wall Acceleration=%lf\n", params->accel);
            }
        } else if (strstr(line, ";Acceleration to decelerate:") != NULL) {
            if (sscanf(line, ";Acceleration to decelerate:%lf", &params->decel) == 1) {
                if (params->accel != 0.0 && params->decel != 0.0) {
                    params->decel = params->accel * (params->decel / 100.0);
                }
                logcImpl(1, "Control/AiDetectModule.c:284", "Acceleration to decelerate=%lf\n", params->decel);
            }
        } else if (strstr(line, "; filament_max_volumetric_speed =") != NULL) {
            if (sscanf(line, "; filament_max_volumetric_speed = %lf", &params->maxVolumetricSpeed) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:291", "filament_max_volumetric_speed=%lf\n",
                         params->maxVolumetricSpeed);
            }
        } else if (strstr(line, ";Max volumetric speed:") != NULL) {
            if (sscanf(line, ";Max volumetric speed:%lf", &params->maxVolumetricSpeed) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:298", "Max volumetric speed=%lf\n", params->maxVolumetricSpeed);
            }
        } else if (strstr(line, "; layer_height =") != NULL) {
            if (sscanf(line, "; layer_height = %lf", &params->layerHeight) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:305", "layer_height=%lf\n", params->layerHeight);
            }
        } else if (strstr(line, ";Layer Height:") != NULL) {
            if (sscanf(line, ";Layer Height:%lf", &params->layerHeight) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:312", ";Layer Height=%lf\n", params->layerHeight);
            }
        } else if (strstr(line, ";Layer height:") != NULL) {
            if (sscanf(line, ";Layer height:%lf", &params->layerHeight) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:319", "Layer height=%lf\n", params->layerHeight);
            }
        } else if (strstr(line, "; outer_wall_line_width =") != NULL) {
            if (sscanf(line, "; outer_wall_line_width = %lf", &params->outerWallLineWidth) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:326", "outer_wall_line_width=%lf\n", params->outerWallLineWidth);
            }
        } else if (strstr(line, ";Out Wall Line Width:") != NULL) {
            if (sscanf(line, ";Out Wall Line Width:%lf", &params->outerWallLineWidth) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:333", "Out Wall Line Width=%lf\n", params->outerWallLineWidth);
            }
        } else if (strstr(line, "; outer_wall_speed =") != NULL) {
            if (sscanf(line, "; outer_wall_speed = %lf", &params->outerWallSpeed) == 1) {
                params->outerWallSpeed = params->outerWallSpeed * 60.0;
                logcImpl(1, "Control/AiDetectModule.c:341", "out_wall_speed=%lf\n", params->outerWallSpeed);
            }
        } else if (strstr(line, "; outer_wall_acceleration = ") != NULL) {
            if (sscanf(line, "; outer_wall_acceleration = %lf", &params->accel) == 1) {
                if (params->accel != 0.0 && params->decelFactor != 0.0) {
                    params->decel = params->accel * (params->decelFactor / 100.0);
                }
                logcImpl(1, "Control/AiDetectModule.c:351", "[Orca]; outer_wall_acceleration = %lf\n", params->accel);
            }
        } else if (strstr(line, "; accel_to_decel_factor = ") != NULL) {
            if (sscanf(line, "; accel_to_decel_factor = %lf%%", &params->decelFactor) == 1) {
                if (params->accel != 0.0 && params->decelFactor != 0.0) {
                    params->decel = params->accel * (params->decelFactor / 100.0);
                }
                logcImpl(1, "Control/AiDetectModule.c:360", "[Orca]; accel_to_decel_factor = %lf\n",
                         params->decelFactor);
            }
        } else if (strstr(line, "; layer_height = ") != NULL) {
            if (sscanf(line, "; layer_height = %lf", &params->layerHeight) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:368", "[Orca] ; layer_height = %lf\n", params->layerHeight);
            }
        } else if (strstr(line, "; outer_wall_line_width = ") != NULL) {
            if (sscanf(line, "; outer_wall_line_width = %lf", &params->outerWallLineWidth) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:375", "[Orca] ; outer_wall_line_width = %lf\n",
                         params->outerWallLineWidth);
            }
        } else if (strstr(line, "; outer_wall_speed = ") != NULL) {
            if (sscanf(line, "; outer_wall_speed = %lf", &params->outerWallSpeed) == 1) {
                params->outerWallSpeed = params->outerWallSpeed * 60.0;
                logcImpl(1, "Control/AiDetectModule.c:383", "[Orca] ; outer_wall_speed = %lf\n",
                         params->outerWallSpeed);
            }
        } else if (strstr(line, "; filament_max_volumetric_speed = ") != NULL) {
            if (sscanf(line, "; filament_max_volumetric_speed = %lf", &params->maxVolumetricSpeed) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:390", "[Orca] ; filament_max_volumetric_speed = %lf\n",
                         params->maxVolumetricSpeed);
            }
        } else if (strstr(line, "; external_perimeter_acceleration = ") != NULL) {
            if (sscanf(line, "; external_perimeter_acceleration = %lf", &params->accel) == 1) {
                if (params->accel <= 0.0) {
                    params->accel = 5000.0;
                }
                if (params->decel <= 0.0) {
                    params->decel = params->accel / 2.0;
                }
                logcImpl(1, "Control/AiDetectModule.c:402", "[Pursa] ; external_perimeter_acceleration = %lf\n",
                         params->accel);
            }
        } else if (strstr(line, "; external_perimeter_extrusion_width = ") != NULL) {
            if (sscanf(line, "; external_perimeter_extrusion_width = %lf", &params->outerWallLineWidth) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:409", "[Pursa] ; external_perimeter_extrusion_width = %lf\n",
                         params->outerWallLineWidth);
            }
        } else if (strstr(line, "; external_perimeter_speed = ") != NULL) {
            if (sscanf(line, "; external_perimeter_speed = %lf", &params->outerWallSpeed) == 1) {
                params->outerWallSpeed = params->outerWallSpeed * 60.0;
                if (params->maxVolumetricSpeed == 0.0) {
                    params->maxVolumetricSpeed = params->outerWallSpeed / 60.0;
                }
                logcImpl(1, "Control/AiDetectModule.c:419", "[Pursa] ; external_perimeter_speed = %lf\n",
                         params->outerWallSpeed);
            }
        } else if (strstr(line, "; max_volumetric_speed = ") != NULL) {
            if (sscanf(line, "; max_volumetric_speed = %lf", &params->maxVolumetricSpeed) == 1) {
                if (params->maxVolumetricSpeed == 0.0 && params->outerWallSpeed != 0.0) {
                    params->maxVolumetricSpeed = params->outerWallSpeed / 60.0;
                }
                logcImpl(1, "Control/AiDetectModule.c:428", "[Pursa] ; max_volumetric_speed = %lf\n",
                         params->maxVolumetricSpeed);
            }
        } else if (strstr(line, "; default_filament_colour = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:433", "Processing flow_pa_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->defaultMaterialCount = ExtractMaterialArray(NULL, value, ";", params->defaultMaterials);
        } else if (strstr(line, "; default_filament_type = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:439", "Processing flow_pa_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->defaultMaterialCount = ExtractMaterialArray(NULL, value, ";", params->defaultMaterials);
        } else if (strstr(line, "; filament_colour = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:445", "Processing flow_pa_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->materialCount = ExtractMaterialArray(NULL, value, ";", params->materials);
        } else if (strstr(line, "; filament_type = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:451", "Processing flow_pa_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->materialCount = ExtractMaterialArray(NULL, value, ";", params->materials);
        } else if (strstr(line, "; filament_ids = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:457", "Processing flow_pa_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->materialCount = ExtractMaterialArray(NULL, value, ";", params->materials);
        } else if (strstr(line, "; enable_pressure_advance = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:463", "Processing flow_pa_params line => %s", line);
            char *text;
            if (SplitKeyValue(line, key, &text) == 0) {
                logcImpl(1, "Control/AiDetectModule.c:468", "Processing flow_pa_params line: key=%s, value=%s", key,
                         text);
                params->materialCount = ExtractMaterialArray(key, text, ",", params->materials);
            }
        } else if (strstr(line, "; pressure_advance = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:474", "Processing flow_pa_params line => %s", line);
            char *text;
            if (SplitKeyValue(line, key, &text) == 0) {
                logcImpl(1, "Control/AiDetectModule.c:479", "Processing flow_pa_params line: key=%s, value=%s", key,
                         text);
                params->materialCount = ExtractMaterialArray(key, text, ",", params->materials);
            }
        } else if (ExtractToolNumber(line, &tool) != 0 && params->toolCount < 100) {
            params->tools[params->toolCount++] = tool;
        }
        line = strtok(NULL, "\n");
    }
}

static void ProcessFlowEmParams(char *chunk, __attribute__((unused)) size_t size, void *out)
{
    FlowEmParams *params = out;
    char *line = strtok(chunk, "\n");
    while (line != NULL) {
        int tool = 0;
        char key[64];
        if (strstr(line, "; filament_flow_ratio =") != NULL) {
            char *value = strchr(line, '=') + 1;
            char *ratio = strtok(value, ", ");
            params->flowRatioCount = 0;
            while (ratio != NULL && params->flowRatioCount < 10) {
                if (sscanf(ratio, "%lf", &params->flowRatios[params->flowRatioCount]) == 1) {
                    logcImpl(1, "Control/AiDetectModule.c:527", "filament_flow_ratio[%d] = %lf\n",
                             params->flowRatioCount, params->flowRatios[params->flowRatioCount]);
                    params->flowRatioCount++;
                } else {
                    logcImpl(1, "Control/AiDetectModule.c:532", "Failed to parse flow_ratio_count[%d]\n",
                             params->flowRatioCount);
                }
                ratio = strtok(NULL, ", ");
            }
        } else if (strstr(line, "; total layers count = ") != NULL) {
            if (sscanf(line, "; total layers count = %d", &params->totalLayers) == 1) {
                logcImpl(1, "Control/AiDetectModule.c:541", "; total layers count = %d\n", params->totalLayers);
            }
        } else if (strstr(line, "; default_filament_colour = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:546", "Processing flow_em_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->defaultMaterialCount = ExtractMaterialArray(NULL, value, ";", params->defaultMaterials);
        } else if (strstr(line, "; default_filament_type = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:552", "Processing flow_em_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->defaultMaterialCount = ExtractMaterialArray(NULL, value, ";", params->defaultMaterials);
        } else if (strstr(line, "; filament_colour = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:558", "Processing flow_em_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->materialCount = ExtractMaterialArray(NULL, value, ";", params->materials);
        } else if (strstr(line, "; filament_type = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:564", "Processing flow_em_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->materialCount = ExtractMaterialArray(NULL, value, ";", params->materials);
        } else if (strstr(line, "; filament_ids = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:570", "Processing flow_em_params line => %s", line);
            char *value = strchr(line, '=') + 1;
            params->materialCount = ExtractMaterialArray(NULL, value, ";", params->materials);
        } else if (strstr(line, "; enable_pressure_advance = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:576", "Processing flow_em_params line => %s", line);
            char *text;
            if (SplitKeyValue(line, key, &text) == 0) {
                logcImpl(1, "Control/AiDetectModule.c:581", "Processing flow_em_params line: key=%s, value=%s", key,
                         text);
                params->materialCount = ExtractMaterialArray(key, text, ",", params->materials);
            }
        } else if (strstr(line, "; pressure_advance = ") != NULL) {
            logcImpl(1, "Control/AiDetectModule.c:587", "Processing flow_em_params line => %s", line);
            char *text;
            if (SplitKeyValue(line, key, &text) == 0) {
                logcImpl(1, "Control/AiDetectModule.c:592", "Processing flow_em_params line: key=%s, value=%s", key,
                         text);
                params->materialCount = ExtractMaterialArray(key, text, ",", params->materials);
            }
        } else if (ExtractToolNumber(line, &tool) != 0 && params->toolCount < 100) {
            params->tools[params->toolCount++] = tool;
        }
        line = strtok(NULL, "\n");
    }
}

static int ReadAndProcessFileChunked(char *path, size_t chunkSize, size_t frontSize, size_t backSize,
                                     void (*process)(char *chunk, size_t size, void *params), void *params)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(1, "Control/AiDetectModule.c:623", "read_and_process_file_chunked Failed to open file: %s\n", path);
        return -1;
    }
    char *chunk = malloc(chunkSize + 1);
    if (chunk == NULL) {
        logcImpl(1, "Control/AiDetectModule.c:630", "read_and_process_file_chunked Memory allocation failed\n");
        fclose(file);
        return -1;
    }
    logcImpl(1, "Control/AiDetectModule.c:635", "read_and_process_file_chunked=>front_size");
    fseek(file, 0, SEEK_SET);
    size_t done = 0;
    while (done < frontSize) {
        if (fgets(chunk, chunkSize + 1, file) == NULL) {
            break;
        }
        size_t len = strlen(chunk);
        done += len;
        process(chunk, len, params);
    }
    logcImpl(1, "Control/AiDetectModule.c:650", "read_and_process_file_chunked=>back_size");
    if (backSize != 0) {
        fseek(file, -backSize, SEEK_END);
        done = 0;
        while (done < backSize) {
            if (fgets(chunk, chunkSize + 1, file) == NULL) {
                break;
            }
            size_t len = strlen(chunk);
            done += len;
            if ((size_t)ftell(file) < frontSize) {
                continue;
            }
            process(chunk, len, params);
        }
    }
    free(chunk);
    fclose(file);
    return 0;
}

int FlowPa_ExtractAndSetGcodeParams(AiControlPrefer *prefer, char *gcodePath, float originX, float originY,
                                    double *bedTemp, int *index, char *materialName, char *colorValue, double *value)
{
    logcImpl(1, "Control/AiDetectModule.c:697",
             "FlowPa_ExtractAndSetGcodeParams=>start gcodePath=%s originX=%f originY=%f", gcodePath, originX, originY);
    char line[1024] = {0};
    char changed[1024] = {0};
    char head[256] = {0};
    double extruderTemp = 0.0;
    double fileBedTemp = 0.0;
    FlowPaParams params = {0};
    params.toolCount = 0;
    for (int i = 0; i < 100; i++) {
        params.tools[i] = 0;
    }
    FILE *file = NULL;
    FILE *tmpFile = NULL;
    if (gcodePath == NULL) {
        logcImpl(1, "Control/AiDetectModule.c:716", "FlowPa_ExtractAndSetGcodeParams gcodePath=%s", gcodePath);
        return -1;
    }
    int result = ReadAndProcessFileChunked(gcodePath, 2048, 512 * 1024, 512 * 1024, ProcessFlowPaParams, &params);
    if (result != 0) {
        logcImpl(1, "Control/AiDetectModule.c:723", "read_and_process_file_chunked result=%d", result);
        goto fail;
    }
    extruderTemp = ShareStateGetPrintInfo()->fileExtruderTemp;
    fileBedTemp = ShareStateGetPrintInfo()->fileBedTemp;
    if (params.toolCount > 0) {
        *index = params.tools[0];
    } else {
        *index = -1;
    }
    if (extruderTemp <= 0.0 || fileBedTemp <= 0.0 || params.accel <= 0.0 || params.decel <= 0.0 ||
        params.outerWallSpeed <= 0.0 || params.maxVolumetricSpeed <= 0.0 || params.outerWallLineWidth <= 0.0 ||
        params.layerHeight <= 0.0) {
        logcImpl(
            2, "Control/AiDetectModule.c:743",
            "extruder_temp=%lf \nbed_temp=%lf \naccel=%lf \ndecel=%lf \nout_wall_speed=%lf \nmax_volume_speed=%lf \nouter_wall_line_width=%lf \nlayer_height=%lf",
            extruderTemp, fileBedTemp, params.accel, params.decel, params.outerWallSpeed, params.maxVolumetricSpeed,
            params.outerWallLineWidth, params.layerHeight);
        goto fail;
    }
    double speed = params.maxVolumetricSpeed / params.layerHeight / params.outerWallLineWidth * 60.0;
    if (speed > params.outerWallSpeed) {
        speed = params.outerWallSpeed;
    }
    if (extruderTemp <= 0.0) {
        extruderTemp = 220.0;
    }
    if (fileBedTemp <= 0.0) {
        fileBedTemp = 60.0;
    }
    if (params.accel <= 0.0) {
        params.accel = 5000.0;
    }
    if (params.decel <= 0.0) {
        params.decel = 2500.0;
    }
    if (speed <= 0.0) {
        speed = 10800.0;
    }
    *bedTemp = fileBedTemp;
    logcImpl(
        0, "Control/AiDetectModule.c:775",
        "extruder_temp=%lf \nbed_temp=%lf \naccel=%lf \ndecel=%lf \nout_wall_speed=%lf \nmax_volume_speed=%lf \nouter_wall_line_width=%lf \nlayer_height=%lf",
        extruderTemp, fileBedTemp, params.accel, params.decel, params.outerWallSpeed, params.maxVolumetricSpeed,
        params.outerWallLineWidth, params.layerHeight);
    logcImpl(0, "Control/AiDetectModule.c:776", "speed=%lf\n", speed);
    logcImpl(1, "Control/AiDetectModule.c:779",
             "T_numbers_count=%d, T_numbers[0]=%d, default_material_count=%d, material_count=%d\n", params.toolCount,
             params.tools[0], params.defaultMaterialCount, params.materialCount);
    char *path = FileManagerGetMaterialDatabasePath();
    strcpy(materialName, "-1");
    strcpy(colorValue, "-1");
    *value = -1.0;
    MaterialDatabaseHandle *database = new_material(path);
    for (int i = 0; i < params.materialCount; i++) {
        char *detailName = database->getMaterialName(database, params.materials[i].id);
        float pressureAdvance = 0.044f;
        if (strlen(params.materials[i].id) > 0) {
            pressureAdvance = (float)database->getPressureAdvance(database, params.materials[i].id);
        } else {
            logcImpl(1, "Control/AiDetectModule.c:798", "material_id is empty for index %d", i);
        }
        logcImpl(
            1, "Control/AiDetectModule.c:810",
            "Filament Material[%d] = %s, Detail Name = %s, ID = %s, Colour = %s, T_number: %d, Pressure Advance: %.3f, Gcode_enable_PA: %d, Gcode_PA: %.3f\n",
            i, params.materials[i].type, detailName, params.materials[i].id, params.materials[i].colour,
            params.materials[i].number, pressureAdvance, params.materials[i].pressureAdvanceOn,
            params.materials[i].pressureAdvance);
        free(detailName);
        if (params.materials[i].number == params.tools[0]) {
            strncpy(materialName, params.materials[i].type, 19);
            materialName[19] = 0;
            strncpy(colorValue, params.materials[i].colour, 19);
            colorValue[19] = 0;
            *value = pressureAdvance;
        }
    }
    database->destroy(database);
    logcImpl(
        1, "Control/AiDetectModule.c:826",
        "FlowPa_ExtractAndSetGcodeParams GcodeFile First Material Name: %s, First Color Value: %s, Pressure Advance: %.3f",
        materialName, colorValue, *value);
    char *tnDataPath = FileManagerGetTnDataPath();
    TnDataHandle *tnData = new_pa_file(tnDataPath, path);
    tnData->dump(tnData);
    char tCommand[20];
    snprintf(tCommand, sizeof(tCommand), "T%d", params.tools[0]);
    SlotDataC slot = tnData->getSlotData(tnData, tCommand);
    logcImpl(
        1, "Control/AiDetectModule.c:842",
        "FlowPa_ExtractAndSetGcodeParams CFS t_command: %s, Vender: %s, Remain Length: %s, Color Value: %s, Material Type: %s, Material Name: %s, Pressure Advance: %.3f",
        tCommand, slot.vender, slot.remainLength, slot.colorValue, slot.materialType, slot.materialName,
        slot.pressureAdvance);
    if (strcmp(slot.materialName, "-1") != 0) {
        strncpy(materialName, slot.materialName, 19);
        materialName[19] = 0;
    }
    if (strcmp(slot.colorValue, "-1") != 0) {
        strncpy(colorValue, slot.colorValue, 19);
        colorValue[19] = 0;
    }
    if (slot.pressureAdvance != -1.0) {
        *value = slot.pressureAdvance;
    }
    free(slot.vender);
    free(slot.remainLength);
    free(slot.colorValue);
    free(slot.materialType);
    free(slot.materialName);
    tnData->destroy(tnData);
    logcImpl(
        1, "Control/AiDetectModule.c:864",
        "FlowPa_ExtractAndSetGcodeParams after sync CFS info, First Material Name: %s, First Color Value: %s, Pressure Advance: %.3f",
        materialName, colorValue, *value);
    char *filePath = NULL;
    if (prefer->flow_detect_mode == 0 || prefer->flow_detect_mode == 2) {
        filePath = FileManagerGetDefaultAutoPressureAdvanceTestpadvancePath();
    } else if (prefer->flow_detect_mode == 1) {
        filePath = FileManagerGetDefaultAutoPressureAdvanceMultiPath();
    }
    file = fopen(filePath, "r");
    if (file == NULL) {
        logcImpl(1, "Control/AiDetectModule.c:878", "Error opening filePath=%s", filePath);
    }
    char tmpPath[256] = {0};
    snprintf(tmpPath, sizeof(tmpPath), "/tmp/%s.tmp", "Auto_pressure_advance_mode.gcode");
    tmpFile = fopen(tmpPath, "w");
    if (file == NULL || tmpFile == NULL) {
        goto fail;
    }
    while (fgets(line, 1024, file) != NULL) {
        if (strstr(line, "; Flow Detection Photo Start x = ") != NULL) {
            float photoX;
            sscanf(line, "; Flow Detection Photo Start x = %f", &photoX);
            photoX += originX;
            snprintf(changed, sizeof(changed), "; Flow Detection Photo Start x = %.1f\r\n", photoX);
        } else if (strstr(line, "; Flow Detection Photo Start y = ") != NULL) {
            float photoY;
            sscanf(line, "; Flow Detection Photo Start y = %f", &photoY);
            photoY += originY;
            snprintf(changed, sizeof(changed), "; Flow Detection Photo Start y = %.1f\r\n", photoY);
        } else if (strstr(line, "; Flow Detection End y = ") != NULL) {
            float endY;
            sscanf(line, "; Flow Detection End y = %f", &endY);
            endY += originY;
            snprintf(changed, sizeof(changed), "; Flow Detection End y = %.1f\r\n", endY);
        } else if (strstr(line, "M109 S") != NULL) {
            snprintf(changed, sizeof(changed), "M109 S%0.1lf\r\n", extruderTemp);
        } else if (strstr(line, "M190 S") != NULL) {
            snprintf(changed, sizeof(changed), "M190 S%0.1lf\r\n", fileBedTemp);
        } else if (strstr(line, "M140 S") != NULL) {
            snprintf(changed, sizeof(changed), "M140 S%0.1lf\r\n", fileBedTemp);
        } else if (strstr(line, "SET_VELOCITY_LIMIT ACCEL=") != NULL) {
            snprintf(changed, sizeof(changed), "SET_VELOCITY_LIMIT ACCEL=%0.0lf\r\n", params.accel);
        } else if (strstr(line, "SET_VELOCITY_LIMIT ACCEL_TO_DECEL=") != NULL) {
            snprintf(changed, sizeof(changed), "SET_VELOCITY_LIMIT ACCEL_TO_DECEL=%0.0lf\r\n", params.decel);
        } else if (strstr(line, ";G1 originX originY F12000") != NULL) {
            snprintf(changed, sizeof(changed), "G1 X%.1f Y%.1f F12000\r\n", originX, originY);
        } else if (strstr(line, ";G92 originX originY") != NULL) {
            snprintf(changed, sizeof(changed), "G92 X%.1f Y%.1f\r\n", originX, originY);
        } else {
            char *feed = strstr(line, "F10800");
            if (feed != NULL) {
                int length = feed - line;
                memcpy(head, line, length);
                snprintf(changed, sizeof(changed), "%s F%0.0lf\r\n", head, speed);
            } else {
                strcpy(changed, line);
            }
        }
        fputs(changed, tmpFile);
        __builtin_memset(line, 0, sizeof(line));
        __builtin_memset(head, 0, sizeof(head));
        __builtin_memset(changed, 0, sizeof(changed));
    }
    if (file != NULL) {
        fclose(file);
    }
    if (tmpFile != NULL) {
        fclose(tmpFile);
    }
    logcImpl(1, "Control/AiDetectModule.c:980", "FlowPa_ExtractAndSetGcodeParams=>end");
    return 0;
fail:
    if (file != NULL) {
        fclose(file);
    }
    if (tmpFile != NULL) {
        fclose(tmpFile);
    }
    return -1;
}

int FlowEm_ExtractAndSetGcodeParams(char *gcodePath, float originX, float originY, double *flowRatio, int *layers,
                                    int *index, char *materialName, char *colorValue, double *value)
{
    logcImpl(1, "Control/AiDetectModule.c:1002",
             "FlowEm_ExtractAndSetGcodeParams=>start gcodePath=%s originX=%f originY=%f", gcodePath, originX, originY);
    char line[1024] = {0};
    char changed[1024] = {0};
    double extruderTemp = 0.0;
    double bedTemp = 0.0;
    FlowEmParams params = {0};
    params.flowRatioCount = 0;
    for (int i = 0; i < 10; i++) {
        params.flowRatios[i] = 1.0;
    }
    params.toolCount = 0;
    for (int i = 0; i < 100; i++) {
        params.tools[i] = 0;
    }
    FILE *file = NULL;
    FILE *tmpFile = NULL;
    if (gcodePath == NULL) {
        return -1;
    }
    int result = ReadAndProcessFileChunked(gcodePath, 2048, 512 * 1024, 512 * 1024, ProcessFlowEmParams, &params);
    if (result != 0) {
        goto fail;
    }
    UpdataPara para = ShareStateGetUpdataPara();
    double maxSizeX = (double)(para.stepperXMax / 100);
    double maxSizeY = (double)(para.stepperYMax / 100);
    double maxSizeZ = (double)(para.stepperZMax / 100);
    logcImpl(1, "Control/AiDetectModule.c:1038",
             "FlowEm_ExtractAndSetGcodeParams devMaxSizeX=%f devMaxSizeY=%f devMaxSizeZ=%f", maxSizeX, maxSizeY,
             maxSizeZ);
    extruderTemp = ShareStateGetPrintInfo()->fileExtruderTemp;
    bedTemp = ShareStateGetPrintInfo()->fileBedTemp;
    *flowRatio = params.flowRatios[0];
    *layers = params.totalLayers;
    if (params.toolCount > 0) {
        *index = params.tools[0];
    } else {
        *index = -1;
    }
    logcImpl(
        1, "Control/AiDetectModule.c:1057",
        "extruder_temp=%lf bed_temp=%lf filament_flow_ratio[0]=%lf, flow_ratio_count=%d, total_layers_count=%d, T_numbers_count=%d, T_numbers[0]=%d, default_material_count=%d, material_count=%d\n",
        extruderTemp, bedTemp, params.flowRatios[0], params.flowRatioCount, params.totalLayers, params.toolCount,
        params.tools[0], params.defaultMaterialCount, params.materialCount);
    char *path = FileManagerGetMaterialDatabasePath();
    strcpy(materialName, "-1");
    strcpy(colorValue, "-1");
    *value = -1.0;
    MaterialDatabaseHandle *database = new_material(path);
    for (int i = 0; i < params.materialCount; i++) {
        char *detailName = database->getMaterialName(database, params.materials[i].id);
        float pressureAdvance = 0.044f;
        if (strlen(params.materials[i].id) > 0) {
            pressureAdvance = (float)database->getPressureAdvance(database, params.materials[i].id);
        } else {
            logcImpl(1, "Control/AiDetectModule.c:1076", "material_id is empty for index %d", i);
        }
        logcImpl(
            1, "Control/AiDetectModule.c:1088",
            "Filament Material[%d] = %s, Detail Name = %s, ID = %s, Colour = %s, T_number: %d, Pressure Advance: %.3f, Gcode_enable_PA: %d, Gcode_PA: %.3f\n",
            i, params.materials[i].type, detailName, params.materials[i].id, params.materials[i].colour,
            params.materials[i].number, pressureAdvance, params.materials[i].pressureAdvanceOn,
            params.materials[i].pressureAdvance);
        free(detailName);
        if (params.materials[i].number == params.tools[0]) {
            strncpy(materialName, params.materials[i].type, 19);
            materialName[19] = 0;
            strncpy(colorValue, params.materials[i].colour, 19);
            colorValue[19] = 0;
            *value = pressureAdvance;
        }
    }
    database->destroy(database);
    logcImpl(
        1, "Control/AiDetectModule.c:1104",
        "FlowEm_ExtractAndSetGcodeParams GcodeFile First Material Name: %s, First Color Value: %s, Pressure Advance: %.3f",
        materialName, colorValue, *value);
    char *tnDataPath = FileManagerGetTnDataPath();
    TnDataHandle *tnData = new_pa_file(tnDataPath, path);
    tnData->dump(tnData);
    char tCommand[20];
    snprintf(tCommand, sizeof(tCommand), "T%d", params.tools[0]);
    SlotDataC slot = tnData->getSlotData(tnData, tCommand);
    logcImpl(
        1, "Control/AiDetectModule.c:1120",
        "FlowEm_ExtractAndSetGcodeParams CFS t_command: %s, Vender: %s, Remain Length: %s, Color Value: %s, Material Type: %s, Material Name: %s, Pressure Advance: %.3f",
        tCommand, slot.vender, slot.remainLength, slot.colorValue, slot.materialType, slot.materialName,
        slot.pressureAdvance);
    if (strcmp(slot.materialName, "-1") != 0) {
        strncpy(materialName, slot.materialName, 19);
        materialName[19] = 0;
    }
    if (strcmp(slot.colorValue, "-1") != 0) {
        strncpy(colorValue, slot.colorValue, 19);
        colorValue[19] = 0;
    }
    if (slot.pressureAdvance != -1.0) {
        *value = slot.pressureAdvance;
    }
    free(slot.vender);
    free(slot.remainLength);
    free(slot.colorValue);
    free(slot.materialType);
    free(slot.materialName);
    tnData->destroy(tnData);
    logcImpl(
        1, "Control/AiDetectModule.c:1144",
        "FlowEm_ExtractAndSetGcodeParams after sync CFS info, First Material Name: %s, First Color Value: %s, Pressure Advance: %.3f",
        materialName, colorValue, *value);
    char *filePath = FileManagerGetDefaultAutoEmPath();
    file = fopen(filePath, "r");
    char tmpPath[256];
    snprintf(tmpPath, sizeof(tmpPath), "/tmp/%s.tmp", "Auto_Em.gcode");
    tmpFile = fopen(tmpPath, "w");
    if (file == NULL || tmpFile == NULL) {
        goto fail;
    }
    while (fgets(line, 1024, file) != NULL && feof(file) == 0) {
        if (strstr(line, "; Flow Detection Photo Start x = ") != NULL) {
            float photoX;
            sscanf(line, "; Flow Detection Photo Start x = %f", &photoX);
            photoX += originX;
            snprintf(changed, sizeof(changed), "; Flow Detection Photo Start x = %.1f\r\n", photoX);
        } else if (strstr(line, "; Flow Detection Photo Start y = ") != NULL) {
            float photoY;
            sscanf(line, "; Flow Detection Photo Start y = %f", &photoY);
            photoY += originY;
            snprintf(changed, sizeof(changed), "; Flow Detection Photo Start y = %.1f\r\n", photoY);
        } else if (strstr(line, "; Flow Detection End y = ") != NULL) {
            float endY;
            sscanf(line, "; Flow Detection End y = %f", &endY);
            endY += originY;
            snprintf(changed, sizeof(changed), "; Flow Detection End y = %.1f\r\n", endY);
        } else if (strstr(line, "M109 S") != NULL) {
            snprintf(changed, sizeof(changed), "M109 S%0.1lf\r\n", extruderTemp);
        } else if (strstr(line, "M190 S") != NULL) {
            snprintf(changed, sizeof(changed), "M190 S%0.1lf\r\n", bedTemp);
        } else if (strstr(line, "M140 S") != NULL) {
            snprintf(changed, sizeof(changed), "M140 S%0.1lf\r\n", bedTemp);
        } else if (strstr(line, "G1 Xmin") != NULL) {
            double y;
            double e;
            double f;
            if (sscanf(line, "G1 Xmin Y%lf E%lf F%lf", &y, &e, &f) == 3) {
                snprintf(changed, sizeof(changed), "G1 X%d Y%.2lf E%.2lf F%.2lf\r\n", (int)maxSizeX - 52, y, e, f);
            } else if (sscanf(line, "G1 Xmin F%lf", &f) == 1) {
                snprintf(changed, sizeof(changed), "G1 X%d F%.2lf\r\n", (int)maxSizeX - 52, f);
            } else {
                strcpy(changed, line);
            }
        } else if (strstr(line, "G1 Xmax") != NULL) {
            double y;
            double e;
            double f;
            if (sscanf(line, "G1 Xmax Y%lf E%lf F%lf", &y, &e, &f) == 3) {
                snprintf(changed, sizeof(changed), "G1 X%d Y%.2lf E%.2lf F%.2lf\r\n", (int)maxSizeX - 2, y, e, f);
            } else {
                strcpy(changed, line);
            }
        } else if (strstr(line, ";G1 originX originY F12000") != NULL) {
            snprintf(changed, sizeof(changed), "G1 X%.1f Y%.1f F12000\r\n", originX, originY);
        } else if (strstr(line, ";G92 originX originY") != NULL) {
            snprintf(changed, sizeof(changed), "G92 X%.1f Y%.1f\r\n", originX, originY);
        } else if (strstr(line, "M221 base") != NULL) {
            snprintf(changed, sizeof(changed), "M221 S%0.1lf\r\n", 98.0);
        } else if (strstr(line, "M221 S") != NULL) {
            double percent;
            sscanf(line, "M221 S%lf", &percent);
            snprintf(changed, sizeof(changed), "M221 S%0.1lf\r\n", params.flowRatios[0] * percent);
        } else {
            strcpy(changed, line);
        }
        fputs(changed, tmpFile);
    }
    fclose(file);
    fclose(tmpFile);
    logcImpl(1, "Control/AiDetectModule.c:1269", "FlowEm_ExtractAndSetGcodeParams=>end");
    return 0;
fail:
    if (file != NULL) {
        fclose(file);
    }
    if (tmpFile != NULL) {
        fclose(tmpFile);
    }
    return -1;
}

int AiDetectKlipperRuns(void)
{
    char cmd[256];
    char output[2048] = {0};
    int ok = -1;
    snprintf(cmd, sizeof(cmd), "ps | grep klippy.py | grep -v grep");
    ok = SystemCmdGetOutput(cmd, output, sizeof(output));
    if (ok == 0) {
        logcImpl(2, "Control/AiDetectModule.c:1298", "klipper judge exist cmd fail !!\n");
        return -1;
    }
    if (strlen(output) > 0) {
        return 1;
    }
    logcImpl(2, "Control/AiDetectModule.c:1309", "Klipper process is not running.\n");
    return 0;
}

void AiDetectParseLoadAi(struct json_object *root, LoadAi *loadAi)
{
    struct json_object *aiSwitch;
    json_object_object_get_ex(root, "ai_switch", &aiSwitch);
    struct json_object *aiWasteSwitch;
    json_object_object_get_ex(root, "ai_waste_switch", &aiWasteSwitch);
    struct json_object *commandType;
    json_object_object_get_ex(root, "command_type", &commandType);
    struct json_object *command;
    json_object_object_get_ex(root, "command", &command);
    struct json_object *commandDescription;
    json_object_object_get_ex(root, "command_description", &commandDescription);
    struct json_object *errorText;
    json_object_object_get_ex(root, "stderr", &errorText);
    struct json_object *aiResults;
    json_object_object_get_ex(root, "ai_results", &aiResults);
    struct json_object *maxReProb;
    json_object_object_get_ex(root, "max_re_prob", &maxReProb);
    struct json_object *normalizedTotalArea;
    json_object_object_get_ex(root, "normalized_total_area", &normalizedTotalArea);
    struct json_object *outputWidth;
    json_object_object_get_ex(root, "output_width", &outputWidth);
    struct json_object *outputHeight;
    json_object_object_get_ex(root, "output_height", &outputHeight);
    if (aiSwitch != NULL && json_object_is_type(aiSwitch, json_type_int)) {
        loadAi->aiSwitch = json_object_get_int(aiSwitch);
    }
    if (aiWasteSwitch != NULL && json_object_is_type(aiWasteSwitch, json_type_int)) {
        loadAi->aiWasteSwitch = json_object_get_int(aiWasteSwitch);
    }
    if (commandType != NULL && json_object_is_type(commandType, json_type_string)) {
        const char *text = json_object_get_string(commandType);
        if (loadAi->commandType == NULL) {
            loadAi->commandType = StlStringCreate();
        }
        StlStringAssign(loadAi->commandType, text);
    }
    if (command != NULL && json_object_is_type(command, json_type_string)) {
        const char *text = json_object_get_string(command);
        if (loadAi->command == NULL) {
            loadAi->command = StlStringCreate();
        }
        StlStringAssign(loadAi->command, text);
    }
    if (commandDescription != NULL && json_object_is_type(commandDescription, json_type_string)) {
        const char *text = json_object_get_string(commandDescription);
        if (loadAi->commandDescription == NULL) {
            loadAi->commandDescription = StlStringCreate();
        }
        StlStringAssign(loadAi->commandDescription, text);
    }
    if (errorText != NULL && json_object_is_type(errorText, json_type_string)) {
        const char *text = json_object_get_string(errorText);
        if (loadAi->errorText == NULL) {
            loadAi->errorText = StlStringCreate();
        }
        StlStringAssign(loadAi->errorText, text);
    }
    if (aiResults != NULL && json_object_is_type(aiResults, json_type_string)) {
        const char *text = json_object_get_string(aiResults);
        if (loadAi->aiResults == NULL) {
            loadAi->aiResults = StlStringCreate();
        }
        StlStringAssign(loadAi->aiResults, text);
    }
    if (maxReProb != NULL && json_object_is_type(maxReProb, json_type_double)) {
        loadAi->maxReProb = (float)json_object_get_double(maxReProb);
    }
    if (normalizedTotalArea != NULL && json_object_is_type(normalizedTotalArea, json_type_double)) {
        loadAi->normalizedTotalArea = (float)json_object_get_double(normalizedTotalArea);
    }
    if (outputWidth != NULL && json_object_is_type(outputWidth, json_type_int)) {
        loadAi->outputWidth = json_object_get_int(outputWidth);
    }
    if (outputHeight != NULL && json_object_is_type(outputHeight, json_type_int)) {
        loadAi->outputHeight = json_object_get_int(outputHeight);
    }
}

void AiDetectLogLoadAi(LoadAi *loadAi)
{
    if ((loadAi->aiSwitch == 1 || loadAi->aiWasteSwitch == 1) && loadAi->commandType != NULL &&
        loadAi->command != NULL && loadAi->commandDescription != NULL && loadAi->errorText != NULL &&
        loadAi->aiResults != NULL) {
        struct json_object *params = json_object_new_object();
        json_object_object_add(params, "ai_switch", json_object_new_int(loadAi->aiSwitch));
        json_object_object_add(params, "ai_waste_switch", json_object_new_int(loadAi->aiWasteSwitch));
        json_object_object_add(params, "command_type", json_object_new_string(loadAi->commandType->text));
        json_object_object_add(params, "command", json_object_new_string(loadAi->command->text));
        json_object_object_add(params, "command_description", json_object_new_string(loadAi->commandDescription->text));
        json_object_object_add(params, "stderr", json_object_new_string(loadAi->errorText->text));
        struct json_object *root = json_tokener_parse(loadAi->aiResults->text);
        json_object_object_add(params, "ai_results", root);
        json_object_object_add(params, "max_re_prob", json_object_new_double(loadAi->maxReProb));
        json_object_object_add(params, "normalized_total_area", json_object_new_double(loadAi->normalizedTotalArea));
        json_object_object_add(params, "output_width", json_object_new_int(loadAi->outputWidth));
        json_object_object_add(params, "output_height", json_object_new_int(loadAi->outputHeight));
        logcImpl(1, "Control/AiDetectModule.c:1438", "GenerateLoadAiJson=%s\n", json_object_to_json_string(params));
        json_object_put(params);
    }
}

static int AiDetectParseResults(char *text, AiDetection *detections, int max)
{
    struct json_object *root = json_tokener_parse(text);
    if (root != NULL && json_object_is_type(root, json_type_array)) {
        int count = json_object_array_length(root);
        int ret = count < max ? count : max;
        for (int i = 0; i < ret; i++) {
            struct json_object *item = json_object_array_get_idx(root, i);
            if (item != NULL && json_object_is_type(item, json_type_object)) {
                struct json_object *reProb = json_object_object_get(item, "re_prob");
                struct json_object *num = json_object_object_get(item, "num");
                struct json_object *reLabel = json_object_object_get(item, "re_label");
                struct json_object *reObjRectX = json_object_object_get(item, "re_obj_rect_x");
                struct json_object *reObjRectY = json_object_object_get(item, "re_obj_rect_y");
                struct json_object *reObjRectWidth = json_object_object_get(item, "re_obj_rect_width");
                struct json_object *reObjRectHeight = json_object_object_get(item, "re_obj_rect_height");
                if (num != NULL && json_object_is_type(num, json_type_int)) {
                    detections[i].num = json_object_get_int(num);
                }
                if (reLabel != NULL && json_object_is_type(reLabel, json_type_int)) {
                    detections[i].label = json_object_get_int(reLabel);
                }
                if (reProb != NULL && json_object_is_type(reProb, json_type_double)) {
                    detections[i].prob = (float)json_object_get_double(reProb);
                }
                if (reObjRectX != NULL && json_object_is_type(reObjRectX, json_type_double)) {
                    detections[i].rectX = (float)json_object_get_double(reObjRectX);
                }
                if (reObjRectY != NULL && json_object_is_type(reObjRectY, json_type_double)) {
                    detections[i].rectY = (float)json_object_get_double(reObjRectY);
                }
                if (reObjRectWidth != NULL && json_object_is_type(reObjRectWidth, json_type_double)) {
                    detections[i].rectWidth = (float)json_object_get_double(reObjRectWidth);
                }
                if (reObjRectHeight != NULL && json_object_is_type(reObjRectHeight, json_type_double)) {
                    detections[i].rectHeight = (float)json_object_get_double(reObjRectHeight);
                }
            }
        }
        json_object_put(root);
        return ret;
    }
    if (root != NULL) {
        json_object_put(root);
    }
    return 0;
}

void AiDetectWaste(LoadAi *loadAi)
{
    if (loadAi->commandDescription != NULL && loadAi->errorText != NULL && loadAi->aiResults != NULL) {
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        if (StlStringCompare(loadAi->commandDescription, "waste") == 0 &&
            StlStringCompare(loadAi->errorText, "") == 0) {
            AiDetection detections[10];
            int count = AiDetectParseResults(loadAi->aiResults->text, detections, 10);
            if (count < 0) {
                logcImpl(2, "Control/AiDetectModule.c:1542", "camera ai detect waste fail\n");
                return;
            }
            logcImpl(1, "Control/AiDetectModule.c:1547", "camera ai waste detect aiResultSize[%d]", count);
            for (int i = 0; i < count; i++) {
                logcImpl(
                    1, "Control/AiDetectModule.c:1554",
                    "ai waste result[%d]=>num = %d, label = %d, prob = %f, obj_rect_x = %f, obj_rect_y = %f, obj_rect_w = %f, obj_rect_h = %f",
                    i, detections[i].num, detections[i].label, detections[i].prob, detections[i].rectX,
                    detections[i].rectY, detections[i].rectWidth, detections[i].rectHeight);
            }
            SaveFileGetAiControlPrefer(&prefer);
            int hits = 0;
            for (int i = 0; i < count; i++) {
                if (detections[i].label == 0 && detections[i].prob * 100.0f >= prefer.wastetruth) {
                    hits++;
                }
            }
            logcImpl(1, "Control/AiDetectModule.c:1568",
                     "ai detect waste body size = %d, load_ai->max_re_prob=%f, wastetruth=%f\n", hits,
                     loadAi->maxReProb, prefer.wastetruth);
            if (hits > 0) {
                wasteHits++;
                logcImpl(1, "Control/AiDetectModule.c:1573", "waste detected. Consecutive detections count: %d",
                         wasteHits);
                if (wasteHits > 1) {
                    logcImpl(1, "Control/AiDetectModule.c:1578", "Consecutive waste detections threshold reached!!!");
                    char msg[256] = {0};
                    snprintf(msg, sizeof(msg), "ai detect waste; num [%d]", hits);
                    AppPrintSetFault(119, msg, NULL, 0);
                    if (AppPrintGetDevState() == 1) {
                        GcodeCmd gcodeCmd = GCODE_CMD__INIT;
                        unsigned char packed[8192];
                        memset(packed, 0, sizeof(packed));
                        size_t len = gcode_cmd__pack(&gcodeCmd, packed);
                        MsgFrame frame;
                        MSG_FRAME_FILL(frame, MSG_ORIGIN_CONTROLLER, CMD_PAUSE, packed, len);
                        size_t size = len + 16;
                        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
                        GcodeCmd gcodeCmd2 = GCODE_CMD__INIT;
                        unsigned char packed2[8192];
                        memset(packed2, 0, sizeof(packed2));
                        size_t len2 = gcode_cmd__pack(&gcodeCmd2, packed2);
                        MsgFrame frame2;
                        MSG_FRAME_FILL(frame2, MSG_ORIGIN_CONTROLLER, CMD_BOX_TO_SAFE_POS, packed2, len2);
                        size_t size2 = len2 + 16;
                        MSG_SEND(MSG_ORIGIN_CONTROLLER, frame2, size2);
                    }
                    wasteHits = 0;
                    logcImpl(0, "Control/AiDetectModule.c:1611", "Consecutive detections reset zero after report");
                }
            } else {
                wasteHits = 0;
                logcImpl(0, "Control/AiDetectModule.c:1617", "No waste detected. Reset consecutive detections.");
            }
        }
    }
}

double AiDetectFlowImage(char *imagePath, char *type, char *userDataDir, char result, char debug)
{
    logcImpl(1, "Control/AiDetectModule.c:1625", "ai flow detect img path = %s \n", imagePath);
    char output[3000] = {0};
    char cmd[1024] = {0};
    double position = 0.0;
    if (access(imagePath, F_OK) != 0) {
        logcImpl(2, "Control/AiDetectModule.c:1632", "ai flow img %s no exist!!!\n", imagePath);
        return -1.0;
    }
    long long startMs = AppFuncModuleNowMs();
    snprintf(cmd, sizeof(cmd), "yolo_attention --devicepath=%s --type=%s --user_data_dir=%s --result=%d --debug=%d",
             imagePath, type, userDataDir, result, debug);
    logcImpl(1, "Control/AiDetectModule.c:1637", "flowImgAiDetect2 detect_cmd=%s", cmd);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AiDetectModule.c:1641", "ai flow detect cmd fail !!\n");
        return -1.0;
    }
    logcImpl(1, "Control/AiDetectModule.c:1646", "ai flow detect res = \n%s\n", output);
    char *found = strstr(output, "End Position");
    if (found == NULL) {
        logcImpl(2, "Control/AiDetectModule.c:1651", "ai flow img detect result fail\n");
        return -1.0;
    }
    if (sscanf(found, "End Position = %lf", &position) == 1) {
        logcImpl(1, "Control/AiDetectModule.c:1656", "End Position = %lf\n", position);
    }
    long long endMs = AppFuncModuleNowMs();
    logcImpl(1, "Control/AiDetectModule.c:1659", "[Flow]ai flow detect time = %lld ms\n", endMs - startMs);
    return position;
}

void AiDetectFlowImageJob(ThreadWork *work)
{
    ThreadWork *self = work;
    FlowImageJob *job = self->arg;
    double *position = malloc(sizeof(double));
    *position = AiDetectFlowImage(job->imagePath, job->type, job->userDataDir, job->result, job->debug);
    self->task->put(self->task, position);
}
