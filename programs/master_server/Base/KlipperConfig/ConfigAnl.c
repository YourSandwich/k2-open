/* Reads the sections master-server needs from klippy's configfile reply into this file's globals (stock's
 * 0x236ab0-0x236b6f, in stock's order) and the shared display parameters (master-server 0x28e94, 0x28e70, 0x26e48,
 * 0x26cc0), hands out their addresses (0x26aa0-0x26ca0) and releases them (0x28fa4). */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json-c/json.h>

#include "ConfigAnl.h"
#include "FileManager.h"
#include "ShareState.h"
#include "SystemCmd.h"
#include "logc.h"

static bool forcedLeveling;
static char *nozzleMcuSerial;
static char *levelingMcuSerial;
static ConfigAnlExtruder extruder;
static double bedMaxTemp;
static struct json_object *loadMaterialGcode;
static struct json_object *quitMaterialGcode;
static struct json_object *boxLoadMaterialGcode;
static struct json_object *boxQuitMaterialGcode;
static struct json_object *printCalibrationGcode;
static ConfigAnlLaserOffset laserOffset;
static int hotendFanHeaterTemp;
static bool fanFeedback;
static ConfigAnlStepper stepperX;
static ConfigAnlStepper stepperY;
static ConfigAnlStepper stepperZ;
static char unused[0x40];

bool *ConfigAnlGetForcedLeveling(void)
{
    return &forcedLeveling;
}

char **ConfigAnlGetNozzleMcuSerial(void)
{
    return &nozzleMcuSerial;
}

char **ConfigAnlGetLevelingMcuSerial(void)
{
    return &levelingMcuSerial;
}

ConfigAnlExtruder *ConfigAnlGetExtruder(void)
{
    return &extruder;
}

double *ConfigAnlGetBedMaxTemp(void)
{
    return &bedMaxTemp;
}

struct json_object **ConfigAnlGetLoadMaterialGcode(void)
{
    return &loadMaterialGcode;
}

struct json_object **ConfigAnlGetQuitMaterialGcode(void)
{
    return &quitMaterialGcode;
}

struct json_object **ConfigAnlGetBoxLoadMaterialGcode(void)
{
    return &boxLoadMaterialGcode;
}

struct json_object **ConfigAnlGetBoxQuitMaterialGcode(void)
{
    return &boxQuitMaterialGcode;
}

struct json_object **ConfigAnlGetPrintCalibrationGcode(void)
{
    return &printCalibrationGcode;
}

ConfigAnlLaserOffset *ConfigAnlGetLaserOffset(void)
{
    return &laserOffset;
}

int *ConfigAnlGetHotendFanHeaterTemp(void)
{
    return &hotendFanHeaterTemp;
}

bool *ConfigAnlGetFanFeedback(void)
{
    return &fanFeedback;
}

ConfigAnlStepper *ConfigAnlGetStepperX(void)
{
    return &stepperX;
}

ConfigAnlStepper *ConfigAnlGetStepperY(void)
{
    return &stepperY;
}

ConfigAnlStepper *ConfigAnlGetStepperZ(void)
{
    return &stepperZ;
}

char *ConfigAnlGetUnused(void)
{
    return unused;
}

void ConfigAnlParseGcodeMacro(struct json_object *gcode, struct json_object *array)
{
    char line[256];
    char *token;
    char macro[json_object_get_string_len(gcode) + 1];

    bzero(macro, sizeof(macro));
    strcat(macro, json_object_get_string(gcode));
    logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:69", "gcode macro = %s", macro);
    token = strtok(macro, "\n");
    while (token != NULL) {
        memset(line, 0, sizeof(line));
        if (strstr(token, "G0 ") != NULL || strstr(token, "G1 ") != NULL)
            snprintf(line, sizeof(line), "%s\nM400", token);
        else
            strcat(line, token);
        json_object_array_add(array, json_object_new_string(line));
        token = strtok(NULL, "\n");
    }
}

int ConfigAnlParseConfig(struct json_object *config)
{
    UpdataPara para = ShareStateGetUpdataPara();

    struct json_object *virtualSdcardObj = json_object_object_get(config, "virtual_sdcard");
    if (virtualSdcardObj != NULL && json_object_is_type(virtualSdcardObj, json_type_object)) {
        logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:99", "sdcardObj = %s",
                 json_object_to_json_string_ext(virtualSdcardObj, JSON_C_TO_STRING_NOSLASHESCAPE));
        struct json_object *pathObj = json_object_object_get(virtualSdcardObj, "path");
        if (pathObj != NULL && json_object_is_type(pathObj, json_type_string)) {
            const char *configured = json_object_get_string(pathObj);
            char path[256] = {0};
            char *home;
            char *sdcardPath;

            if (*configured == '~') {
                home = getenv("HOME");
                logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:108", "'HOME' pwd = %s", home);
                strcat(path, home);
                strcat(path, configured + 1);
            } else {
                strcat(path, configured);
            }
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:113", "updata sdcard path = %s", path);
            sdcardPath = FileManagerGetMntSDCARDPath();
            memset(sdcardPath, 0, strlen(sdcardPath));
            memcpy(sdcardPath, path, strlen(path));
            ShareStateSetGcodePath(path);
            ShareStateSetConfigReady(1);
        }
        struct json_object *forcedLevelingObj = json_object_object_get(virtualSdcardObj, "forced_leveling");
        if (forcedLevelingObj != NULL && json_object_is_type(forcedLevelingObj, json_type_string)) {
            if (strstr(json_object_get_string(forcedLevelingObj), "true") != NULL)
                forcedLeveling = 1;
            else
                forcedLeveling = 0;
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:131", "forced_leveling = %d", forcedLeveling);
        }
    }
    struct json_object *nozzleMcuObj = json_object_object_get(config, "mcu nozzle_mcu");
    if (nozzleMcuObj != NULL && json_object_is_type(nozzleMcuObj, json_type_object)) {
        struct json_object *serialObj = json_object_object_get(nozzleMcuObj, "serial");
        if (serialObj != NULL && json_object_is_type(serialObj, json_type_string)) {
            nozzleMcuSerial = realloc(nozzleMcuSerial, json_object_get_string_len(serialObj) + 1);
            memset(nozzleMcuSerial, 0, json_object_get_string_len(serialObj) + 1);
            strcat(nozzleMcuSerial, json_object_get_string(serialObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:144", "nozzle mcu serial = %s", nozzleMcuSerial);
        }
    }
    struct json_object *levelingMcuObj = json_object_object_get(config, "mcu leveling_mcu");
    if (levelingMcuObj != NULL && json_object_is_type(levelingMcuObj, json_type_object)) {
        struct json_object *serialObj = json_object_object_get(levelingMcuObj, "serial");
        if (serialObj != NULL && json_object_is_type(serialObj, json_type_string)) {
            levelingMcuSerial = realloc(levelingMcuSerial, json_object_get_string_len(serialObj) + 1);
            memset(levelingMcuSerial, 0, json_object_get_string_len(serialObj) + 1);
            strcat(levelingMcuSerial, json_object_get_string(serialObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:157", "leveling mcu serial = %s", levelingMcuSerial);
        }
    }
    struct json_object *loadMaterialObj = json_object_object_get(config, "gcode_macro LOAD_MATERIAL");
    if (loadMaterialObj != NULL && json_object_is_type(loadMaterialObj, json_type_object)) {
        struct json_object *gcodeObj = json_object_object_get(loadMaterialObj, "gcode");
        if (gcodeObj != NULL && json_object_is_type(gcodeObj, json_type_string)) {
            if (loadMaterialGcode != NULL)
                json_object_put(loadMaterialGcode);
            loadMaterialGcode = json_object_new_array();
            ConfigAnlParseGcodeMacro(gcodeObj, loadMaterialGcode);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:170", "gcode macro = %s\n",
                     json_object_to_json_string(loadMaterialGcode));
        }
    }
    struct json_object *quitMaterialObj = json_object_object_get(config, "gcode_macro QUIT_MATERIAL");
    if (quitMaterialObj != NULL && json_object_is_type(quitMaterialObj, json_type_object)) {
        struct json_object *gcodeObj = json_object_object_get(quitMaterialObj, "gcode");
        if (gcodeObj != NULL && json_object_is_type(gcodeObj, json_type_string)) {
            if (quitMaterialGcode != NULL)
                json_object_put(quitMaterialGcode);
            quitMaterialGcode = json_object_new_array();
            ConfigAnlParseGcodeMacro(gcodeObj, quitMaterialGcode);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:183", "gcode macro = %s\n",
                     json_object_to_json_string(quitMaterialGcode));
        }
    }
    struct json_object *boxLoadMaterialObj = json_object_object_get(config, "gcode_macro BOX_LOAD_MATERIAL");
    if (boxLoadMaterialObj != NULL && json_object_is_type(boxLoadMaterialObj, json_type_object)) {
        struct json_object *gcodeObj = json_object_object_get(boxLoadMaterialObj, "gcode");
        if (gcodeObj != NULL && json_object_is_type(gcodeObj, json_type_string)) {
            if (boxLoadMaterialGcode != NULL)
                json_object_put(boxLoadMaterialGcode);
            boxLoadMaterialGcode = json_object_new_array();
            ConfigAnlParseGcodeMacro(gcodeObj, boxLoadMaterialGcode);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:197", "gcode macro = %s\n",
                     json_object_to_json_string(boxLoadMaterialGcode));
        }
    }
    struct json_object *boxQuitMaterialObj = json_object_object_get(config, "gcode_macro BOX_QUIT_MATERIAL");
    if (boxQuitMaterialObj != NULL && json_object_is_type(boxQuitMaterialObj, json_type_object)) {
        struct json_object *gcodeObj = json_object_object_get(boxQuitMaterialObj, "gcode");
        if (gcodeObj != NULL && json_object_is_type(gcodeObj, json_type_string)) {
            if (boxQuitMaterialGcode != NULL)
                json_object_put(boxQuitMaterialGcode);
            boxQuitMaterialGcode = json_object_new_array();
            ConfigAnlParseGcodeMacro(gcodeObj, boxQuitMaterialGcode);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:210", "gcode macro = %s\n",
                     json_object_to_json_string(boxQuitMaterialGcode));
        }
    }
    struct json_object *printCalibrationObj = json_object_object_get(config, "gcode_macro PRINT_CALIBRATION");
    if (printCalibrationObj != NULL && json_object_is_type(printCalibrationObj, json_type_object)) {
        struct json_object *gcodeObj = json_object_object_get(printCalibrationObj, "gcode");
        if (gcodeObj != NULL && json_object_is_type(gcodeObj, json_type_string)) {
            if (printCalibrationGcode != NULL)
                json_object_put(printCalibrationGcode);
            printCalibrationGcode = json_object_new_array();
            ConfigAnlParseGcodeMacro(gcodeObj, printCalibrationGcode);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:223", "gcode macro = %s\n",
                     json_object_to_json_string(printCalibrationGcode));
        }
    }
    struct json_object *chamberHeaterObj = json_object_object_get(config, "heater_generic chamber_heater");
    if (chamberHeaterObj != NULL && json_object_is_type(chamberHeaterObj, json_type_object)) {
        struct json_object *maxTempObj = json_object_object_get(chamberHeaterObj, "max_temp");
        if (maxTempObj != NULL && json_object_is_type(maxTempObj, json_type_string)) {
            const char *maxTemp = json_object_get_string(maxTempObj);
            para.chamberMaxTemp = atof(maxTemp);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:235", "chamber max_temp = %d", para.chamberMaxTemp);
        }
    }
    struct json_object *extruderObj = json_object_object_get(config, "extruder");
    if (extruderObj != NULL && json_object_is_type(extruderObj, json_type_object)) {
        struct json_object *filamentDiameterObj = json_object_object_get(extruderObj, "filament_diameter");
        if (filamentDiameterObj != NULL && json_object_is_type(filamentDiameterObj, json_type_string)) {
            const char *filamentDiameter = json_object_get_string(filamentDiameterObj);
            extruder.filamentDiameter = atof(filamentDiameter);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:248", "filament_diameter = %f", extruder.filamentDiameter);
        }
        struct json_object *maxTempObj = json_object_object_get(extruderObj, "max_temp");
        if (maxTempObj != NULL && json_object_is_type(maxTempObj, json_type_string)) {
            const char *maxTemp = json_object_get_string(maxTempObj);
            extruder.maxTemp = atof(maxTemp);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:255", "max_temp = %f", extruder.maxTemp);
            para.extruderMaxTemp = extruder.maxTemp;
        }
    }
    struct json_object *heaterBedObj = json_object_object_get(config, "heater_bed");
    if (heaterBedObj != NULL && json_object_is_type(heaterBedObj, json_type_object)) {
        struct json_object *maxTempObj = json_object_object_get(heaterBedObj, "max_temp");
        if (maxTempObj != NULL && json_object_is_type(maxTempObj, json_type_string)) {
            const char *maxTemp = json_object_get_string(maxTempObj);
            bedMaxTemp = atof(maxTemp);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:268", "max_temp = %f", bedMaxTemp);
            para.bedMaxTemp = bedMaxTemp;
        }
    }
    struct json_object *laserObj = json_object_object_get(config, "laser");
    if (laserObj != NULL && json_object_is_type(laserObj, json_type_object)) {
        struct json_object *xOffsetObj = json_object_object_get(laserObj, "x_offset");
        if (xOffsetObj != NULL && json_object_is_type(xOffsetObj, json_type_string)) {
            const char *xOffset = json_object_get_string(xOffsetObj);
            laserOffset.x = atof(xOffset);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:281", "laser x_offset = %f", laserOffset.x);
        }
        struct json_object *yOffsetObj = json_object_object_get(laserObj, "y_offset");
        if (yOffsetObj != NULL && json_object_is_type(yOffsetObj, json_type_string)) {
            const char *yOffset = json_object_get_string(yOffsetObj);
            laserOffset.y = atof(yOffset);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:288", "laser y_offset = %f", laserOffset.y);
        }
        struct json_object *zOffsetObj = json_object_object_get(laserObj, "z_offset");
        if (zOffsetObj != NULL && json_object_is_type(zOffsetObj, json_type_string)) {
            const char *zOffset = json_object_get_string(zOffsetObj);
            laserOffset.z = atof(zOffset);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:295", "laser z_offset = %f", laserOffset.z);
        }
    }
    struct json_object *hotendFanObj = json_object_object_get(config, "heater_fan hotend_fan");
    if (hotendFanObj != NULL && json_object_is_type(hotendFanObj, json_type_object)) {
        struct json_object *heaterTempObj = json_object_object_get(hotendFanObj, "heater_temp");
        if (heaterTempObj != NULL && json_object_is_type(heaterTempObj, json_type_string)) {
            const char *heaterTemp = json_object_get_string(heaterTempObj);
            hotendFanHeaterTemp = atoi(heaterTemp);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:307", "heater_temp = %d", hotendFanHeaterTemp);
        }
    }
    struct json_object *fanFeedbackObj = json_object_object_get(config, "fan_feedback");
    if (fanFeedbackObj != NULL && json_object_is_type(fanFeedbackObj, json_type_object)) {
        fanFeedback = 1;
        para.fanFeedback = 1;
        logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:316", "exist fan_feedback");
    } else {
        para.fanFeedback = 0;
    }
    struct json_object *stepperXObj = json_object_object_get(config, "stepper_x");
    if (stepperXObj != NULL && json_object_is_type(stepperXObj, json_type_object)) {
        struct json_object *positionMinObj = json_object_object_get(stepperXObj, "position_min");
        if (positionMinObj != NULL && json_object_is_type(positionMinObj, json_type_string)) {
            const char *positionMin = json_object_get_string(positionMinObj);
            stepperX.min = atof(positionMin);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:329", "position_min = %f", stepperX.min);
            if (stepperX.min > 0)
                para.stepperXMin = stepperX.min * 100 + 0.5;
            else
                para.stepperXMin = stepperX.min * 100 - 0.5;
        }
        struct json_object *positionMaxObj = json_object_object_get(stepperXObj, "position_max");
        if (positionMaxObj != NULL && json_object_is_type(positionMaxObj, json_type_string)) {
            const char *positionMax = json_object_get_string(positionMaxObj);
            stepperX.max = atof(positionMax);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:338", "position_max = %f", stepperX.max);
            para.stepperXMax = stepperX.max * 100 + 0.5;
        }
    }
    struct json_object *stepperYObj = json_object_object_get(config, "stepper_y");
    if (stepperYObj != NULL && json_object_is_type(stepperYObj, json_type_object)) {
        struct json_object *positionMinObj = json_object_object_get(stepperYObj, "position_min");
        if (positionMinObj != NULL && json_object_is_type(positionMinObj, json_type_string)) {
            const char *positionMin = json_object_get_string(positionMinObj);
            stepperY.min = atof(positionMin);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:350", "position_min = %f", stepperY.min);
            if (stepperY.min > 0)
                para.stepperYMin = stepperY.min * 100 + 0.5;
            else
                para.stepperYMin = stepperY.min * 100 - 0.5;
        }
        struct json_object *positionMaxObj = json_object_object_get(stepperYObj, "position_max");
        if (positionMaxObj != NULL && json_object_is_type(positionMaxObj, json_type_string)) {
            const char *positionMax = json_object_get_string(positionMaxObj);
            stepperY.max = atof(positionMax);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:359", "position_max = %f", stepperY.max);
            para.stepperYMax = stepperY.max * 100 + 0.5;
        }
    }
    struct json_object *stepperZObj = json_object_object_get(config, "stepper_z");
    if (stepperZObj != NULL && json_object_is_type(stepperZObj, json_type_object)) {
        struct json_object *positionMinObj = json_object_object_get(stepperZObj, "position_min");
        if (positionMinObj != NULL && json_object_is_type(positionMinObj, json_type_string)) {
            const char *positionMin = json_object_get_string(positionMinObj);
            stepperZ.min = atof(positionMin);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:371", "position_min = %f", stepperZ.min);
            if (stepperZ.min > 0)
                para.stepperZMin = stepperZ.min * 100 + 0.5;
            else
                para.stepperZMin = stepperZ.min * 100 - 0.5;
        }
        struct json_object *positionMaxObj = json_object_object_get(stepperZObj, "position_max");
        if (positionMaxObj != NULL && json_object_is_type(positionMaxObj, json_type_string)) {
            const char *positionMax = json_object_get_string(positionMaxObj);
            stepperZ.max = atof(positionMax);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:380", "position_max = %f", stepperZ.max);
            para.stepperZMax = stepperZ.max * 100 + 0.5;
        }
    }
    struct json_object *productParamObj = SystemCmdJsonGet(config, "gcode_macro product_param", json_type_object);
    if (productParamObj != NULL) {
        struct json_object *bedSizeXObj = SystemCmdJsonGet(productParamObj, "variable_bed_size_x", json_type_string);
        if (bedSizeXObj != NULL) {
            para.bedSizeX = atoi(json_object_get_string(bedSizeXObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:392", "variable_bed_size_x = %d", para.bedSizeX);
        }
        struct json_object *bedSizeYObj = SystemCmdJsonGet(productParamObj, "variable_bed_size_y", json_type_string);
        if (bedSizeYObj != NULL) {
            para.bedSizeY = atoi(json_object_get_string(bedSizeYObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:397", "variable_bed_size_y = %d", para.bedSizeY);
        }
        struct json_object *bedSizeZObj = SystemCmdJsonGet(productParamObj, "variable_bed_size_z", json_type_string);
        if (bedSizeZObj != NULL) {
            para.bedSizeZ = atoi(json_object_get_string(bedSizeZObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:402", "variable_bed_size_z = %d", para.bedSizeZ);
        }
        struct json_object *nozzleTempObj = SystemCmdJsonGet(productParamObj, "variable_nozzle_temp", json_type_string);
        if (nozzleTempObj != NULL) {
            para.nozzleTemp = atoi(json_object_get_string(nozzleTempObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:409", "variable_nozzle_temp = %d", para.nozzleTemp);
        }
        struct json_object *bedTempObj = SystemCmdJsonGet(productParamObj, "variable_bed_temp", json_type_string);
        if (bedTempObj != NULL) {
            para.bedTemp = atoi(json_object_get_string(bedTempObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:414", "variable_bed_temp = %d", para.bedTemp);
        }
        struct json_object *chamberTempObj = SystemCmdJsonGet(productParamObj, "variable_chamber_temp", json_type_string);
        if (chamberTempObj != NULL) {
            para.chamberTemp = atoi(json_object_get_string(chamberTempObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:419", "variable_chamber_temp = %d", para.chamberTemp);
        }
    }
    struct json_object *prtouchV2Obj = json_object_object_get(config, "prtouch_v2");
    if (prtouchV2Obj != NULL && json_object_is_type(prtouchV2Obj, json_type_object)) {
        bzero(para.prtouchVersion, sizeof(para.prtouchVersion));
        strcat(para.prtouchVersion, "prtouch_v2");
        logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:430", "updataPara.prtouchVersion:%s\n", para.prtouchVersion);
    }
    struct json_object *prtouchV3Obj = json_object_object_get(config, "prtouch_v3");
    if (prtouchV3Obj != NULL && json_object_is_type(prtouchV3Obj, json_type_object)) {
        bzero(para.prtouchVersion, sizeof(para.prtouchVersion));
        strcat(para.prtouchVersion, "prtouch_v3");
        logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:437", "updataPara.prtouchVersion:%s\n", para.prtouchVersion);
        struct json_object *cumulativeHeatingTimeObj = SystemCmdJsonGet(prtouchV3Obj, "cumulative_heating_time", json_type_string);
        if (cumulativeHeatingTimeObj != NULL) {
            const char *times = json_object_get_string(cumulativeHeatingTimeObj);
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:444", "cumulative_heating_time = %s", times);
            bzero(para.prtouchV3.heatingTime, sizeof(para.prtouchV3.heatingTime));
            const char *pattern = "[0-9]{1,4}";
            SystemCmdMatch matches[256] = {0};
            int count = SystemCmdRegexMatch(times, pattern, matches, 256);
            for (int i = 0; i < count; i++) {
                int len = matches[i].end - matches[i].start;
                char number[len + 1];

                memset(number, 0, len + 1);
                memcpy(number, times + matches[i].start, len);
                number[len] = '\0';
                para.prtouchV3.heatingTime[i] = atoi(number);
                logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:459", "prtouchV3.heatingTime[%d] = %d", i,
                         para.prtouchV3.heatingTime[i]);
            }
        }
        struct json_object *elevatedChamberTempObj = SystemCmdJsonGet(prtouchV3Obj, "elevated_chamber_temp", json_type_string);
        if (elevatedChamberTempObj != NULL) {
            if (strstr(json_object_get_string(elevatedChamberTempObj), "True") != NULL)
                para.prtouchV3.elevated_chamber_temp = true;
            else
                para.prtouchV3.elevated_chamber_temp = false;
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:469", "prtouchV3.elevated_chamber_temp = %d",
                     para.prtouchV3.elevated_chamber_temp);
        }
        struct json_object *needSteadyRegionalObj = SystemCmdJsonGet(prtouchV3Obj, "need_steady_regional", json_type_string);
        if (needSteadyRegionalObj != NULL) {
            para.prtouchV3.need_steady_regional = atof(json_object_get_string(needSteadyRegionalObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:476", "prtouchV3.need_steady_regional = %f",
                     para.prtouchV3.need_steady_regional);
        }
    }
    struct json_object *boxObj = json_object_object_get(config, "box");
    if (boxObj != NULL && json_object_is_type(boxObj, json_type_object)) {
        struct json_object *checkCutPosXMaxObj = SystemCmdJsonGet(boxObj, "check_cut_pos_x_max", json_type_string);
        if (checkCutPosXMaxObj != NULL) {
            para.box.check_cut_pos_x_max = atof(json_object_get_string(checkCutPosXMaxObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:488", "box.check_cut_pos_x_max = %f",
                     para.box.check_cut_pos_x_max);
        }
        struct json_object *checkCutPosXMinObj = SystemCmdJsonGet(boxObj, "check_cut_pos_x_min", json_type_string);
        if (checkCutPosXMinObj != NULL) {
            para.box.check_cut_pos_x_min = atof(json_object_get_string(checkCutPosXMinObj));
            logcImpl(1, "Base/KlipperConfig/ConfigAnl.c:495", "box.check_cut_pos_x_min = %f",
                     para.box.check_cut_pos_x_min);
        }
    }
    ShareStateSetUpdataPara(para);
    return 0;
}

int ConfigAnlParseSettings(struct json_object *settings)
{
    (void)settings;
    return 0;
}

int ConfigAnlParseConfigfile(struct json_object *result)
{
    struct json_object *status, *configfile, *config, *settings;

    status = json_object_object_get(result, "status");
    if (status != NULL && json_object_is_type(status, json_type_object)) {
        configfile = json_object_object_get(status, "configfile");
        if (configfile != NULL && json_object_is_type(configfile, json_type_object)) {
            config = json_object_object_get(configfile, "config");
            if (config != NULL && json_object_is_type(config, json_type_object))
                ConfigAnlParseConfig(config);
            settings = json_object_object_get(configfile, "settings");
            if (settings != NULL && json_object_is_type(settings, json_type_object))
                ConfigAnlParseSettings(settings);
        }
    }
    return 0;
}

int ConfigAnlRelease(void)
{
    if (nozzleMcuSerial != NULL)
        free(nozzleMcuSerial);
    if (levelingMcuSerial != NULL)
        free(levelingMcuSerial);
    if (loadMaterialGcode != NULL)
        json_object_put(loadMaterialGcode);
    if (quitMaterialGcode != NULL)
        json_object_put(quitMaterialGcode);
    if (printCalibrationGcode != NULL)
        json_object_put(printCalibrationGcode);
    return 0;
}
