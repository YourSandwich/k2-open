/* The ai_*_mode setting names and their indexes both ways: stock's master-server 1.1.8.0 compiles these two header
 * helpers into 26 units, every copy uncalled (0x4fff8 and 0x500c0 in PastaDetectV2.c). A unit that includes this gets
 * stock's copies at stock's place. GPLv3. */
#ifndef AIMODE_H
#define AIMODE_H

#include <string.h>

static __attribute__((unused)) const char *AiModeName(int mode)
{
    switch (mode) {
    case 0:
        return "ai_fault_mode";
    case 1:
        return "ai_foreign_objects_mode";
    case 2:
        return "ai_warp_mode";
    case 3:
        return "ai_blob_mode";
    case 4:
        return "ai_zwjc_mode";
    case 5:
        return "ai_waste_mode";
    case 6:
        return "ai_cuo_mode";
    case 7:
        return "ai_plate_missing_mode";
    case 8:
        return "ai_max_mode";
    default:
        return "unknown enum string.";
    }
}

static __attribute__((unused)) int AiModeFromName(const char *name)
{
    if (strcmp(name, "ai_fault_mode") == 0)
        return 0;
    if (strcmp(name, "ai_foreign_objects_mode") == 0)
        return 1;
    if (strcmp(name, "ai_warp_mode") == 0)
        return 2;
    if (strcmp(name, "ai_blob_mode") == 0)
        return 3;
    if (strcmp(name, "ai_zwjc_mode") == 0)
        return 4;
    if (strcmp(name, "ai_waste_mode") == 0)
        return 5;
    if (strcmp(name, "ai_cuo_mode") == 0)
        return 6;
    if (strcmp(name, "ai_plate_missing_mode") == 0)
        return 7;
    if (strcmp(name, "ai_max_mode") == 0)
        return 8;
    return 0;
}

#endif
