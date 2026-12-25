/* The checks of ai_engine 1.1.8.0 and their names, as in master-server. The names are stock's, but for those of the two functions. GPLv3. */
#pragma once

#include <cstring>

enum AiMode {
    ai_fault_mode,
    ai_foreign_objects_mode,
    ai_warp_mode,
    ai_blob_mode,
    ai_zwjc_mode,
    ai_waste_mode,
    ai_cuo_mode,
    ai_plate_missing_mode,
    ai_max_mode
};

static __attribute__((unused)) const char* ai_mode_name(int mode)
{
    switch (mode) {
    case ai_fault_mode:
        return "ai_fault_mode";
    case ai_foreign_objects_mode:
        return "ai_foreign_objects_mode";
    case ai_warp_mode:
        return "ai_warp_mode";
    case ai_blob_mode:
        return "ai_blob_mode";
    case ai_zwjc_mode:
        return "ai_zwjc_mode";
    case ai_waste_mode:
        return "ai_waste_mode";
    case ai_cuo_mode:
        return "ai_cuo_mode";
    case ai_plate_missing_mode:
        return "ai_plate_missing_mode";
    case ai_max_mode:
        return "ai_max_mode";
    default:
        return "unknown enum string.";
    }
}

static __attribute__((unused)) int ai_mode_from_name(const char* name)
{
    if (strcmp(name, "ai_fault_mode") == 0)
        return ai_fault_mode;
    if (strcmp(name, "ai_foreign_objects_mode") == 0)
        return ai_foreign_objects_mode;
    if (strcmp(name, "ai_warp_mode") == 0)
        return ai_warp_mode;
    if (strcmp(name, "ai_blob_mode") == 0)
        return ai_blob_mode;
    if (strcmp(name, "ai_zwjc_mode") == 0)
        return ai_zwjc_mode;
    if (strcmp(name, "ai_waste_mode") == 0)
        return ai_waste_mode;
    if (strcmp(name, "ai_cuo_mode") == 0)
        return ai_cuo_mode;
    if (strcmp(name, "ai_plate_missing_mode") == 0)
        return ai_plate_missing_mode;
    if (strcmp(name, "ai_max_mode") == 0)
        return ai_max_mode;
    return ai_fault_mode;
}
