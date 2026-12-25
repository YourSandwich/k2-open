/* E2 replay: preloaded into stock master-server under qemu-arm, this constructor loads every INI file of the list
 * (PCL_CASES, plus the edge cases below written to PCL_OUT/cases) with stock's PrinterConfigLoader::LoadFromFile
 * (0x13fe14) and with ours, each side on its own object filled with the same sentinels, then runs that side's dump
 * (0x141130) on it, and compares per file: the return, the 24 fields, the log lines, stdout and stderr bytes. Our
 * side runs its own copy of Creality's mINI fork (linked -Bsymbolic). PCL_SHOW prints the edge cases' outcome.
 * Exits before main. */
#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

#include "logc.h"
#include "printer_config_loader.h"

namespace {

using Load = bool (*)(PrinterConfigLoader *, const std::string &);
using Print = void (*)(const PrinterConfigLoader *);

const Load stockLoad = reinterpret_cast<Load>(0x13fe14);
const Print stockPrint = reinterpret_cast<Print>(0x141130);

float ExtruderConfig::*const floats[] = {
    &ExtruderConfig::max_extrude_cross_section, &ExtruderConfig::max_extrude_only_distance,
    &ExtruderConfig::rotation_distance, &ExtruderConfig::nozzle_diameter, &ExtruderConfig::filament_diameter,
    &ExtruderConfig::pressure_advance, &ExtruderConfig::pressure_advance_smooth_time, &ExtruderConfig::pid_kp,
    &ExtruderConfig::pid_ki, &ExtruderConfig::pid_kd, &ExtruderConfig::high_temp_value,
    &ExtruderConfig::pid_kp_high_temp, &ExtruderConfig::pid_ki_high_temp, &ExtruderConfig::pid_kd_high_temp,
    &ExtruderConfig::min_temp, &ExtruderConfig::max_temp};
std::string ExtruderConfig::*const strings[] = {
    &ExtruderConfig::step_pin, &ExtruderConfig::dir_pin, &ExtruderConfig::enable_pin, &ExtruderConfig::heater_pin,
    &ExtruderConfig::sensor_type, &ExtruderConfig::sensor_pin, &ExtruderConfig::control};
const uint32_t sentinelBits = 0x7fa5a5a5;
const int sentinelInt = 0x5a5a5a5a;
const char sentinelText[] = "unset";

const char saveConfig[] =
    "[extruder]\nstep_pin: PB1\ncontrol: pid\npid_kp: 20\n\n"
    "#*# <---------------------- SAVE_CONFIG ---------------------->\n"
    "#*# DO NOT EDIT THIS BLOCK OR BELOW. The contents are auto-generated.\n#*#\n#*# [extruder]\n#*# control = mpc\n"
    "#*# pid_kp = 25.1\n#*# pid_ki = 1.5\n#*# pid_kd = 100.25\n#*#\n#*# [bed_mesh default]\n#*# points =\n"
    "#*# \t0.1, 0.2\n#*# \t0.3, 0.4\n";
const char multiline[] =
    "#*# \tbefore any key\n[extruder]\n#*# control =\n#*# \tpid\n#*# \twatermark\nmicrosteps: 8\n#*# heater_pin =\n"
    "#*# PA1\n# plain comment\n  continued without marker\n#*# sensor_pin = PA3\n#*# \tnot joined\n#*# step_pin =\n";
const char numbers[] =
    "[extruder]\nrotation_distance: abc\nmicrosteps: 99999999999\nnozzle_diameter: 0.4mm\npid_kp: -1e40\n"
    "pid_ki: 1e-50\npid_kd: nan\nmax_temp: inf\nmin_temp: 0x10\nfilament_diameter: +1.75\npressure_advance: .04\n"
    "pressure_advance_smooth_time: 4e\nhigh_temp_value: -0\nmax_extrude_cross_section:   \n"
    "max_extrude_only_distance: 1,5\npid_kp_high_temp: 1e38\npid_ki_high_temp: -2147483649\n";
const char oddLines[] =
    "microsteps: 3\n[extruder\n[extruder] # main\nstep_pin\n: lone\n=\n# comment: x\n; semi: y\n[]\n"
    "heater_pin = PA2\n#*# sensor_pin: PA3\n#*#\n#*# [extruder]\n[extruder #x]\n[ext#ruder]\nmicrosteps: 5\n";
const char nulBytes[] = "[extruder]\0\nmicrosteps: 4\0 2\nstep_pin: P\0B\n";

std::vector<std::pair<std::string, std::string>> edgeCases()
{
    return {
        {"empty", ""},
        {"no_extruder", "[printer]\nkinematics: corexy\nmax_velocity: 300\n"},
        {"case_space", "[ Extruder ]\n  Rotation_Distance :  22.5  \nMICROSTEPS: 16\nnozzle_diameter:0.4\n"
                       "\tstep_pin\t:\tPB1\t\n"},
        {"save_config", saveConfig},
        {"multiline", multiline},
        {"numbers", numbers},
        {"crlf_bom", "\xEF\xBB\xBF[extruder]\r\nmicrosteps: 32\r\nstep_pin: PC1\r\n"},
        {"short_bom", "\xEF\xBB"},
        {"bom_only_three", "\xEF\xBB\xBF"},
        {"duplicates", "[extruder]\nmicrosteps: 8\nmicrosteps: 4\n[printer]\nx: 1\n[extruder]\nmicrosteps: 16\n"
                       "step_pin: A\n"},
        {"escapes", "[extruder]\nstep\\:pin: a\\:b\ndir_pin: x\\:y:z\nenable_pin\\: q\n#*# [extruder]\n"
                    "#*# heater\\=pin = q\\=r\n#*# sensor_type = a=b\n"},
        {"odd_lines", oddLines},
        {"nul_bytes", std::string(nulBytes, sizeof(nulBytes) - 1)},
        {"long_value", "[extruder]\nstep_pin: " + std::string(100000, 'x') + "\nmicrosteps: 2\n"},
        {"only_marker", "#*#"},
        {"no_final_newline", "[extruder]\nmicrosteps: 7"},
        {"uppercase", "[EXTRUDER]\nMicroSteps: 9\nCONTROL: PID\n"},
        {"inline_comments", "[extruder]\nstep_pin: PB1 # main\nrotation_distance: 22.5 ; mm\ncontrol: pid#x\n"},
        {"equals_outside_marker", "[extruder]\nmicrosteps = 4\npid_kp=1\n#*# pid_ki: 2\n"},
    };
}

/* Function-local: the constructor below may run before this unit's static initializers. */
std::string &logged()
{
    static std::string text;
    return text;
}

[[noreturn]] void die(const std::string &what)
{
    fprintf(stderr, "printerconfig_diff: %s: %s\n", what.c_str(), strerror(errno));
    _exit(2);
}

std::string slurp(const std::string &path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

/* Runs call with fds 1 and 2 on files in dir and returns what it wrote to each. */
template <typename F>
std::pair<std::string, std::string> captured(const std::string &dir, F call)
{
    const std::string paths[2] = {dir + "/capture.out", dir + "/capture.err"};
    fflush(stdout);
    fflush(stderr);
    int saved[2], files[2];
    for (int i = 0; i < 2; i++) {
        saved[i] = dup(i + 1);
        files[i] = open(paths[i].c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (saved[i] < 0 || files[i] < 0 || dup2(files[i], i + 1) < 0)
            die("capture " + paths[i]);
    }
    call();
    fflush(stdout);
    fflush(stderr);
    for (int i = 0; i < 2; i++) {
        if (dup2(saved[i], i + 1) < 0)
            die("restore fd");
        close(saved[i]);
        close(files[i]);
    }
    return {slurp(paths[0]), slurp(paths[1])};
}

std::string quoted(const std::string &s)
{
    std::string out = "\"";
    for (unsigned char c : s) {
        char hex[8];
        snprintf(hex, sizeof(hex), "\\x%02x", c);
        out += c >= 0x20 && c < 0x7f && c != '"' && c != '\\' ? std::string(1, static_cast<char>(c)) : hex;
    }
    return out + "\"";
}

std::string fields(const ExtruderConfig &config)
{
    std::string out;
    for (auto field : floats) {
        uint32_t bits;
        char hex[16];
        memcpy(&bits, &(config.*field), sizeof(bits));
        snprintf(hex, sizeof(hex), "%08x ", static_cast<unsigned>(bits));
        out += hex;
    }
    out += std::to_string(config.microsteps);
    for (auto field : strings)
        out += " " + quoted(config.*field);
    return out;
}

struct Outcome {
    std::string text;
    bool loaded, joined;
};

Outcome run(bool stock, const std::string &path, const std::string &dir)
{
    PrinterConfigLoader loader;
    float sentinel;
    memcpy(&sentinel, &sentinelBits, sizeof(sentinel));
    for (auto field : floats)
        loader.extruder.*field = sentinel;
    loader.extruder.microsteps = sentinelInt;
    for (auto field : strings)
        loader.extruder.*field = sentinelText;
    logged().clear();
    bool ret = false;
    auto load = captured(dir, [&] { ret = stock ? stockLoad(&loader, path) : loader.LoadFromFile(path); });
    const std::string log = logged();
    auto dump = captured(dir, [&] {
        if (stock)
            stockPrint(&loader);
        else
            loader.PrintConfig();
    });
    bool joined = false;
    for (auto field : strings)
        joined |= (loader.extruder.*field).find('\n') != std::string::npos;
    return {"ret " + std::to_string(ret) + " | fields " + fields(loader.extruder) + " | log " + quoted(log) +
                " | out " + quoted(load.first) + " | err " + quoted(load.second) + " | dump " + quoted(dump.first) +
                " " + quoted(dump.second),
            loader.extruder.microsteps != sentinelInt, joined};
}

__attribute__((constructor)) void replay()
{
    static std::ios_base::Init streams;
    const char *out = getenv("PCL_OUT");
    const char *list = getenv("PCL_CASES");
    if (!out || !list) {
        fprintf(stderr, "printerconfig_diff: PCL_OUT and PCL_CASES must be set\n");
        _exit(2);
    }
    const std::string dir = out;
    std::vector<std::string> paths;
    for (const auto &edge : edgeCases()) {
        paths.push_back(dir + "/cases/" + edge.first + ".cfg");
        std::ofstream file(paths.back(), std::ios::binary);
        file << edge.second;
        if (!file.flush())
            die("write " + paths.back());
    }
    paths.push_back(dir + "/cases/missing.cfg");
    paths.push_back("");
    std::ifstream listed(list);
    for (std::string line; std::getline(listed, line);)
        paths.push_back(line);
    const bool show = getenv("PCL_SHOW") != nullptr;
    int bad = 0, failed = 0, loaded = 0, joined = 0;
    for (const auto &path : paths) {
        const Outcome stock = run(true, path, dir), ours = run(false, path, dir);
        const bool same = stock.text == ours.text;
        bad += !same;
        failed += stock.text.compare(0, 6, "ret 0 ") == 0;
        loaded += stock.loaded;
        joined += stock.joined;
        printf("%s %s\n", same ? "OK" : "MISMATCH", quoted(path).c_str());
        if (!same)
            printf("  stock %s\n  ours  %s\n", stock.text.substr(0, 3000).c_str(), ours.text.substr(0, 3000).c_str());
        else if (show && path.compare(0, dir.size() + 7, dir + "/cases/") == 0)
            printf("  both  %s\n", stock.text.substr(0, 3000).c_str());
    }
    printf("COVERAGE files %zu failed_reads %d extruder_loaded %d joined_values %d\n", paths.size(), failed, loaded,
           joined);
    const bool covered = failed >= 2 && loaded >= 100 && joined >= 1;
    printf("TOTAL %zu MISMATCH %d\n", paths.size(), bad + !covered);
    fflush(stdout);
    _exit(bad != 0 || !covered);
}

}  // namespace

extern "C" void logcImpl(int level, const char *location, const char *format, ...)
{
    char text[1024];
    va_list ap;
    va_start(ap, format);
    vsnprintf(text, sizeof(text), format, ap);
    va_end(ap);
    logged() += "[" + std::to_string(level) + " " + location + "] " + text + "|";
}
