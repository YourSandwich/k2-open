/* The C handle over PrinterConfigLoader (printer_config_loader.h): part of master-server 1.1.8.0's untagged C++ bridge
 * object, by stock entry. Names are ours (stock is stripped). GPLv3. */
#ifndef PRINTERCONFIGBRIDGE_H
#define PRINTERCONFIGBRIDGE_H

#ifdef __cplusplus
extern "C" {
#endif

/* The numbers of printer.cfg's [extruder], in one buffer that each call of get() fills anew (0x458658). */
typedef struct ExtruderConfigC {
    float maxExtrudeCrossSection;
    float maxExtrudeOnlyDistance;
    int microsteps;
    float rotationDistance;
    float nozzleDiameter;
    float filamentDiameter;
    float pressureAdvance;
    float pressureAdvanceSmoothTime;
    float pidKp;
    float pidKi;
    float pidKd;
    float highTempValue;
    float pidKpHighTemp;
    float pidKiHighTemp;
    float pidKdHighTemp;
    float minTemp;
    float maxTemp;
} ExtruderConfigC;

typedef struct PrinterConfigHandle {
    void *loader;
    void (*destroy)(struct PrinterConfigHandle *handle);
    int (*load)(struct PrinterConfigHandle *handle, const char *path); /* 0, or -1 */
    ExtruderConfigC *(*get)(struct PrinterConfigHandle *handle);
    void (*dump)(struct PrinterConfigHandle *handle);
} PrinterConfigHandle;

PrinterConfigHandle *PrinterConfigCreate(void); /* 0x17f4c4 */

#ifdef __cplusplus
}
#endif

#endif
