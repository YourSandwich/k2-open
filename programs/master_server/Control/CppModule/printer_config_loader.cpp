/* Reads [extruder] of a Klipper-style INI file with Creality's mINI fork: master-server 1.1.7.0's
 * Control/CppModule/printer_config_loader.cpp, 1:1 reference (printer_config_loader.md). GPLv3. */
#include "printer_config_loader.h"

#include <cstdio>
#include <iostream>
#include <sstream>

#include "logc.h"
#include "mini/ini.h"

template <typename T>
T FromString(const std::string &str)
{
    std::istringstream iss(str);
    T value = 0;
    iss >> value;
    return value;
}

bool PrinterConfigLoader::LoadFromFile(const std::string &filename)
{
    mINI::INIFile file(filename);
    mINI::INIStructure ini;
    if (!file.read(ini)) {
        std::cerr << "Failed to read INI file: " << filename << std::endl;
        return false;
    }
    logcImpl(1, "Control/CppModule/printer_config_loader.cpp:53", "PrinterConfigLoader::LoadFromFile filename=%s",
             filename.c_str());
    if (ini.has("extruder")) {
        auto &section = ini["extruder"];
        extruder.max_extrude_cross_section = FromString<float>(section.get("max_extrude_cross_section"));
        extruder.max_extrude_only_distance = FromString<float>(section.get("max_extrude_only_distance"));
        extruder.step_pin = section.get("step_pin");
        extruder.dir_pin = section.get("dir_pin");
        extruder.enable_pin = section.get("enable_pin");
        extruder.microsteps = FromString<int>(section.get("microsteps"));
        extruder.rotation_distance = FromString<float>(section.get("rotation_distance"));
        extruder.nozzle_diameter = FromString<float>(section.get("nozzle_diameter"));
        extruder.filament_diameter = FromString<float>(section.get("filament_diameter"));
        extruder.heater_pin = section.get("heater_pin");
        extruder.sensor_type = section.get("sensor_type");
        extruder.sensor_pin = section.get("sensor_pin");
        extruder.pressure_advance = FromString<float>(section.get("pressure_advance"));
        extruder.pressure_advance_smooth_time = FromString<float>(section.get("pressure_advance_smooth_time"));
        extruder.control = section.get("control");
        extruder.pid_kp = FromString<float>(section.get("pid_kp"));
        extruder.pid_ki = FromString<float>(section.get("pid_ki"));
        extruder.pid_kd = FromString<float>(section.get("pid_kd"));
        extruder.high_temp_value = FromString<float>(section.get("high_temp_value"));
        extruder.pid_kp_high_temp = FromString<float>(section.get("pid_kp_high_temp"));
        extruder.pid_ki_high_temp = FromString<float>(section.get("pid_ki_high_temp"));
        extruder.pid_kd_high_temp = FromString<float>(section.get("pid_kd_high_temp"));
        extruder.min_temp = FromString<float>(section.get("min_temp"));
        extruder.max_temp = FromString<float>(section.get("max_temp"));
    }
    return true;
}

void PrinterConfigLoader::PrintConfig() const
{
    const ExtruderConfig &config = extruder;
    puts("ExtruderConfig:");
    printf("  max_extrude_cross_section: %f\n", config.max_extrude_cross_section);
    printf("  max_extrude_only_distance: %f\n", config.max_extrude_only_distance);
    printf("  step_pin: %s\n", config.step_pin.c_str());
    printf("  dir_pin: %s\n", config.dir_pin.c_str());
    printf("  enable_pin: %s\n", config.enable_pin.c_str());
    printf("  microsteps: %d\n", config.microsteps);
    printf("  rotation_distance: %f\n", config.rotation_distance);
    printf("  nozzle_diameter: %f\n", config.nozzle_diameter);
    printf("  filament_diameter: %f\n", config.filament_diameter);
    printf("  heater_pin: %s\n", config.heater_pin.c_str());
    printf("  sensor_type: %s\n", config.sensor_type.c_str());
    printf("  sensor_pin: %s\n", config.sensor_pin.c_str());
    printf("  pressure_advance: %f\n", config.pressure_advance);
    printf("  pressure_advance_smooth_time: %f\n", config.pressure_advance_smooth_time);
    printf("  control: %s\n", config.control.c_str());
    printf("  pid_kp: %f\n", config.pid_kp);
    printf("  pid_ki: %f\n", config.pid_ki);
    printf("  pid_kd: %f\n", config.pid_kd);
    printf("  high_temp_value: %f\n", config.high_temp_value);
    printf("  pid_kp_high_temp: %f\n", config.pid_kp_high_temp);
    printf("  pidpid_ki_high_temp_kd: %f\n", config.pid_ki_high_temp);
    printf("  pid_kd_high_temp: %f\n", config.pid_kd_high_temp);
    printf("  min_temp: %f\n", config.min_temp);
    printf("  max_temp: %f\n", config.max_temp);
}
