/* The klippy configuration master-server keeps: ConfigAnl.c's static globals (stock's 0x236ab0-0x236b6f, reached
 * from other files only through the getters 0x26aa0-0x26ca0), the configfile reply parsers (0x28e94, 0x28e70,
 * 0x26e48, 0x26cc0) and the release (0x28fa4). Three of the globals are small structs; their layouts are below. */
#ifndef CONFIGANL_H
#define CONFIGANL_H

#include <assert.h>
#include <stdbool.h>

struct json_object;

typedef struct ConfigAnlExtruder {
    double filamentDiameter;
    double maxTemp;
} ConfigAnlExtruder;

typedef struct ConfigAnlLaserOffset {
    float x;
    float y;
    float z;
} ConfigAnlLaserOffset;

typedef struct ConfigAnlStepper {
    double min;
    double max;
} ConfigAnlStepper;

static_assert(sizeof(ConfigAnlExtruder) == 16, "stock 0x236ac0-0x236acf");
static_assert(sizeof(ConfigAnlLaserOffset) == 12, "stock 0x236aec-0x236af7, copied whole by the getter's callers");
static_assert(sizeof(ConfigAnlStepper) == 16, "stock 0x236b00, 0x236b10, 0x236b20");

bool *ConfigAnlGetForcedLeveling(void);
char **ConfigAnlGetNozzleMcuSerial(void);
char **ConfigAnlGetLevelingMcuSerial(void);
ConfigAnlExtruder *ConfigAnlGetExtruder(void);
double *ConfigAnlGetBedMaxTemp(void);
struct json_object **ConfigAnlGetLoadMaterialGcode(void);
struct json_object **ConfigAnlGetQuitMaterialGcode(void);
struct json_object **ConfigAnlGetBoxLoadMaterialGcode(void);
struct json_object **ConfigAnlGetBoxQuitMaterialGcode(void);
struct json_object **ConfigAnlGetPrintCalibrationGcode(void);
ConfigAnlLaserOffset *ConfigAnlGetLaserOffset(void);
int *ConfigAnlGetHotendFanHeaterTemp(void);
bool *ConfigAnlGetFanFeedback(void);
ConfigAnlStepper *ConfigAnlGetStepperX(void);
ConfigAnlStepper *ConfigAnlGetStepperY(void);
ConfigAnlStepper *ConfigAnlGetStepperZ(void);
char *ConfigAnlGetUnused(void);

int ConfigAnlParseConfigfile(struct json_object *result);
int ConfigAnlParseSettings(struct json_object *settings);
int ConfigAnlParseConfig(struct json_object *config);
void ConfigAnlParseGcodeMacro(struct json_object *gcode, struct json_object *array);
int ConfigAnlRelease(void);

#endif
