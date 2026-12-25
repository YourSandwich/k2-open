/* The [extruder] settings of an INI file: master-server 1.1.7.0's Control/CppModule/printer_config_loader.cpp, 1:1
 * reference. Names are ours (stock is stripped) except PrinterConfigLoader::LoadFromFile (its log line). GPLv3. */
#ifndef PRINTER_CONFIG_LOADER_H
#define PRINTER_CONFIG_LOADER_H

#include <string>

struct ExtruderConfig {
    float max_extrude_cross_section = 0;
    float max_extrude_only_distance = 0;
    std::string step_pin;
    std::string dir_pin;
    std::string enable_pin;
    int microsteps = 0;
    float rotation_distance = 0;
    float nozzle_diameter = 0;
    float filament_diameter = 0;
    std::string heater_pin;
    std::string sensor_type;
    std::string sensor_pin;
    float pressure_advance = 0;
    float pressure_advance_smooth_time = 0;
    std::string control;
    float pid_kp = 0;
    float pid_ki = 0;
    float pid_kd = 0;
    float high_temp_value = 0;
    float pid_kp_high_temp = 0;
    float pid_ki_high_temp = 0;
    float pid_kd_high_temp = 0;
    float min_temp = 0;
    float max_temp = 0;
};

class PrinterConfigLoader {
public:
    bool LoadFromFile(const std::string &filename);
    void PrintConfig() const;
    const ExtruderConfig &config() const { return extruder; }

    ExtruderConfig extruder;
};

#endif
