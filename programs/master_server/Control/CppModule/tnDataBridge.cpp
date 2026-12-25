/* C handles over the C++ readers of the material database, the slots, a gcode file's options and printer.cfg:
 * master-server 1.1.8.0's untagged bridge object (0x17e60c-0x17f5b4; stock file name unknown), 1:1 reference. GPLv3. */
#include "tnDataBridge.h"

#include <string.h>

#include <iostream>

#include "GcodeParserBridge.h"
#include "PrinterConfigBridge.h"
#include "gcode_parser.hpp"
#include "materialDatabase.hpp"
#include "open_contracts.hpp"
#include "printer_config_loader.h"
#include "tn_data_parser.hpp"

static void destroyMaterial(MaterialDatabaseHandle *handle)
{
    delete (MaterialDatabaseParser *)handle->database;
    delete handle;
}

static char *materialType(MaterialDatabaseHandle *handle, const char *id)
{
    MaterialDatabaseParser *database = (MaterialDatabaseParser *)handle->database;
    std::string type = database->getMaterialType(id);

    return strdup(type.c_str());
}

static char *materialName(MaterialDatabaseHandle *handle, const char *id)
{
    MaterialDatabaseParser *database = (MaterialDatabaseParser *)handle->database;
    std::string name = database->getMaterialName(id);

    return strdup(name.c_str());
}

static double pressureAdvance(MaterialDatabaseHandle *handle, const char *id)
{
    MaterialDatabaseParser *database = (MaterialDatabaseParser *)handle->database;

    return database->getPressureAdvance(id);
}

static double pressureAdvanceByType(MaterialDatabaseHandle *handle, const char *type)
{
    MaterialDatabaseParser *database = (MaterialDatabaseParser *)handle->database;

    return database->getPressureAdvanceByType(type);
}

static void dumpMaterial(MaterialDatabaseHandle *handle)
{
    MaterialDatabaseParser *database = (MaterialDatabaseParser *)handle->database;

    database->dump();
}

MaterialDatabaseHandle *new_material(const char *path)
{
    MaterialDatabaseHandle *handle = new MaterialDatabaseHandle;

    handle->database = new MaterialDatabaseParser(path);
    handle->destroy = destroyMaterial;
    handle->getMaterialType = materialType;
    handle->getMaterialName = materialName;
    handle->getPressureAdvance = pressureAdvance;
    handle->getPressureAdvanceByType = pressureAdvanceByType;
    handle->dump = dumpMaterial;
    return handle;
}

static void destroyTnData(TnDataHandle *handle)
{
    delete (TnDataParser *)handle->parser;
    delete handle;
}

static SlotDataC slotData(TnDataHandle *handle, const char *tCommand)
{
    TnDataParser *parser = (TnDataParser *)handle->parser;
    SlotData slot = parser->getSlotData(tCommand);
    SlotDataC result;

    result.vender = strdup(slot.vender.c_str());
    result.remainLength = strdup(slot.remainLength.c_str());
    result.colorValue = strdup(slot.colorValue.c_str());
    result.materialType = strdup(slot.materialType.c_str());
    result.materialName = strdup(slot.materialName.c_str());
    result.pressureAdvance = slot.pressureAdvance;
    return result;
}

static char *mappedKey(TnDataHandle *handle, const char *tCommand)
{
    TnDataParser *parser = (TnDataParser *)handle->parser;
    std::string key = parser->getMappedKey(tCommand);

    return strdup(key.c_str());
}

static char *tCommandOfKey(TnDataHandle *handle, const char *key)
{
    TnDataParser *parser = (TnDataParser *)handle->parser;
    std::string tCommand = parser->keyToTCommand(key);

    return strdup(tCommand.c_str());
}

static void dumpTnData(TnDataHandle *handle)
{
    TnDataParser *parser = (TnDataParser *)handle->parser;

    parser->dump();
}

TnDataHandle *new_pa_file(const char *path, const char *databasePath)
{
    TnDataHandle *handle = new TnDataHandle;

    handle->parser = new TnDataParser(path, databasePath);
    handle->destroy = destroyTnData;
    handle->getSlotData = slotData;
    handle->getMappedKey = mappedKey;
    handle->keyToTCommand = tCommandOfKey;
    handle->dump = dumpTnData;
    return handle;
}

static void destroyGcodeParser(GcodeParserHandle *handle)
{
    delete (GCodeParser *)handle->parser;
    delete handle;
}

static int parseGcode(GcodeParserHandle *handle, const char *path, int mode)
{
    GCodeParser *parser = (GCodeParser *)handle->parser;

    return parser->parse(path, mode);
}

static void readMulticolorMethod(GcodeParserHandle *handle, int *method)
{
    GCodeParser *parser = (GCodeParser *)handle->parser;

    *method = parser->getMulticolorMethod();
}

static int multicolorMethod(GcodeParserHandle *handle)
{
    GCodeParser *parser = (GCodeParser *)handle->parser;

    return parser->getMulticolorMethod();
}

GcodeParserHandle *GcodeParserCreate(void)
{
    GcodeParserHandle *handle = new GcodeParserHandle;

    handle->parser = new GCodeParser();
    handle->destroy = destroyGcodeParser;
    handle->parse = parseGcode;
    handle->readMulticolorMethod = readMulticolorMethod;
    handle->getMulticolorMethod = multicolorMethod;
    return handle;
}

static void destroyPrinterConfig(PrinterConfigHandle *handle)
{
    delete (PrinterConfigLoader *)handle->loader;
    delete handle;
}

static int loadPrinterConfig(PrinterConfigHandle *handle, const char *path)
{
    if (handle == NULL || path == NULL)
        return -1;
    PrinterConfigLoader *loader = (PrinterConfigLoader *)handle->loader;
    bool loaded = loader->LoadFromFile(path);
    if (!loaded)
        return -1;
    return 0;
}

static ExtruderConfigC *extruderConfig(PrinterConfigHandle *handle)
{
    static ExtruderConfigC result;
    PrinterConfigLoader *loader = (PrinterConfigLoader *)handle->loader;
    const ExtruderConfig &config = loader->config();

    result.maxExtrudeCrossSection = config.max_extrude_cross_section;
    result.maxExtrudeOnlyDistance = config.max_extrude_only_distance;
    result.microsteps = config.microsteps;
    result.rotationDistance = config.rotation_distance;
    result.nozzleDiameter = config.nozzle_diameter;
    result.filamentDiameter = config.filament_diameter;
    result.pressureAdvance = config.pressure_advance;
    result.pressureAdvanceSmoothTime = config.pressure_advance_smooth_time;
    result.pidKp = config.pid_kp;
    result.pidKi = config.pid_ki;
    result.pidKd = config.pid_kd;
    result.highTempValue = config.high_temp_value;
    result.pidKpHighTemp = config.pid_kp_high_temp;
    result.pidKiHighTemp = config.pid_ki_high_temp;
    result.pidKdHighTemp = config.pid_kd_high_temp;
    result.minTemp = config.min_temp;
    result.maxTemp = config.max_temp;
    return &result;
}

static void dumpPrinterConfig(PrinterConfigHandle *handle)
{
    if (handle == NULL)
        return;
    PrinterConfigLoader *loader = (PrinterConfigLoader *)handle->loader;
    loader->PrintConfig();
}

PrinterConfigHandle *PrinterConfigCreate(void)
{
    PrinterConfigHandle *handle = new PrinterConfigHandle;

    handle->loader = new PrinterConfigLoader;
    handle->destroy = destroyPrinterConfig;
    handle->load = loadPrinterConfig;
    handle->get = extruderConfig;
    handle->dump = dumpPrinterConfig;
    return handle;
}
