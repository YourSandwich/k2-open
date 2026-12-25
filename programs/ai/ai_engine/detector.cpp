/* ai_engine of stock 1.1.8.0, 0x4c89c-0x7dcdc: takes the picture, chooses the detector and keeps the picture with the marks. All names were chosen
   here. GPLv3. */
#include <map>
#include <string>

#include "ai_mode.h"
#include "detector.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <experimental/filesystem>
#include <iostream>
#include <regex>
#include <vector>

#include "cflags/cflags.h"
#include "decide.h"
#include "gcode_rect.h"
#include "util/file_util.h"
#include "util/json_util.h"
#include "util/system_util.h"

#define CONFIG_DIR "creality/userdata/config"
#define PICTURE_DIR "/mnt/UDISK/ai_image"
#define FLOW_DIR "/mnt/UDISK/ai_image/flowdetect_img"
#define FLOW_PICTURE "FlowIrImage"

const int PATH_SIZE = 256;

namespace fs = std::experimental::filesystem;

extern "C" int ai_snapshot(int camera);

DECLARE_string(gcode_path);
DECLARE_double(z_height);
DECLARE_uint32(current_layer);
DECLARE_string(print_id);
DECLARE_string(gcode_print_id);
DECLARE_string(cloud_print_task_id);

Detector::Detector(const std::string& user_dir)
{
    user_dir_ = user_dir;
    char config_path[PATH_SIZE];
    char version_path[PATH_SIZE];
    sprintf(config_path, "%s/%s/%s", user_dir.c_str(), CONFIG_DIR, "system_config.json");
    sprintf(version_path, "%s/%s/%s", user_dir.c_str(), CONFIG_DIR, "system_version.json");
    config_path_ = config_path;
    version_path_ = version_path;
}

int Detector::last_flow_picture(const std::string& folder)
{
    std::vector<int> numbers;
    std::regex pattern("^" + std::string(FLOW_PICTURE) + "(\\d+)");
    for (const auto& entry : fs::recursive_directory_iterator(folder)) {
        if (fs::is_regular_file(entry)) {
            std::string name = entry.path().filename().string();
            std::smatch match;
            if (std::regex_search(name, match, pattern)) {
                int number = std::stoi(match[1].str());
                numbers.push_back(number);
            }
        }
    }
    if (!numbers.empty()) {
        int last = *std::max_element(numbers.begin(), numbers.end());
        return last;
    }
    return 0;
}

void Detector::parse_param_file()
{
    nlohmann::json config = util::json::parse_file(config_path_);
    nlohmann::json version = util::json::parse_file(version_path_);
    model_str_ = (std::string)config["device_info"]["model_str"];
    sys_version_ = (std::string)version["sys_version"];
    std::replace_if(model_str_.begin(), model_str_.end(), [](char c) { return c == ' '; }, '_');
    printf("ParseParamFile model_str_=%s\n", model_str_.c_str());
    printf("ParseParamFile sys_version_=%s\n", sys_version_.c_str());
}

int Detector::detect(int camera, int mode, Results* results, int* count, char* output)
{
    const char* input_name;
    const char* output_name;
    int ret = 0;
    char input[PATH_SIZE];
    char from[4096] = {0};
    char to[4096] = {0};
    char copy_command[16384] = {0};
    char processed[PATH_SIZE];
    parse_param_file();
    input_name = nullptr;
    if (camera == 0)
        input_name = "main_capture.bmp";
    else
        input_name = "sub_capture.bmp";
    sprintf(input, "%s/%s", PICTURE_DIR, input_name);
    output_name = nullptr;
    if (camera == 0) {
        switch (mode) {
        case ai_fault_mode:
        case ai_foreign_objects_mode:
        case ai_warp_mode:
        case ai_blob_mode:
        case ai_zwjc_mode:
        case ai_cuo_mode:
        case ai_plate_missing_mode:
            snprintf(processed, sizeof(processed), "main_processed_%s.jpg", ai_mode_name(mode));
            output_name = processed;
            break;
        default:
            output_name = "main_processed.jpg";
            break;
        }
    } else {
        switch (mode) {
        case ai_waste_mode:
            snprintf(processed, sizeof(processed), "sub_processed_%s.jpg", ai_mode_name(mode));
            output_name = processed;
            break;
        default:
            output_name = "sub_processed.jpg";
            break;
        }
    }
    sprintf(output, "%s/%s", PICTURE_DIR, output_name);
    if (util::file::exists(output)) {
        char command[512] = {0};
        snprintf(command, sizeof(command), "rm %s", output);
        printf("delete history output_image cmd=%s\n", command);
        std::string result;
        if (!util::system::run(command, result))
            printf("system fail! res = %s\n", result); // the string object itself, not its text
    }
    ret = ai_snapshot(camera);
    if (ret < 0) {
        printf("ai_snapshot failed!\n");
        return -1;
    }
    if (camera == 1) {
        int number = last_flow_picture(FLOW_DIR);
        sprintf(from, "%s/%s%d.jpg", FLOW_DIR, FLOW_PICTURE, number);
        sprintf(to, "%s/%s", PICTURE_DIR, "sub_capture.bmp");
        snprintf(copy_command, sizeof(copy_command), "cp %s %s", from, to);
        system(copy_command);
        if (mode == ai_waste_mode) {
            char command[512] = {0};
            snprintf(command, sizeof(command), "find %s/ -type f -exec rm {} +", FLOW_DIR);
            printf("delete flowdetect_img cmd=%s\n", command);
            std::string result;
            if (!util::system::run(command, result))
                printf("system fail! res = %s\n", result.c_str());
        }
    }
    printf("input = %s\n", input);
    if (detect_picture(input, mode, results, count, output) < 0)
        return -1;
    return 0;
}

int Detector::detect_picture(const char* path, int mode, Results* results, int* count, const char* output)
{
    cv::Mat image;
    std::vector<Object> objects;
    image = cv::imread(path, 1);
    cv::Mat copy = image.clone();
    if (image.empty()) {
        fprintf(stderr, "cv::imread %s failed\n", path);
        return -1;
    }
    const char* kind = "";
    if (mode == ai_foreign_objects_mode) {
        kind = "ywjc";
    } else if (mode == ai_warp_mode) {
        kind = "warp";
    } else if (mode == ai_blob_mode) {
        kind = "blob";
        if (strlen(FLAGS_gcode_path) != 0)
            cut_blob(FLAGS_gcode_path, FLAGS_z_height, copy);
    } else if (mode == ai_zwjc_mode) {
        kind = "zwjc";
    } else if (mode == ai_waste_mode) {
        kind = "waste";
    } else if (mode == ai_cuo_mode) {
        kind = "cuo";
    } else if (mode == ai_plate_missing_mode) {
        kind = "plate";
    } else {
        kind = "ymjc";
    }
    if (std::string(kind) == "waste")
        detect_yolov5(path, copy, objects, kind);
    else if (std::string(kind) == "plate")
        detect_traditional_alg(path, objects, kind);
    else
        detect_yolov5(copy, objects, kind);
    get_results(copy, objects, results, count, kind);
    if (*count > 0) {
        draw_objects(copy, objects, output, kind);
        cv::Mat drawn = cv::imread(output, 1);
        if (!drawn.empty()) {
            int width = drawn.cols;
            int height = drawn.rows;
            printf("output width: %d, height: %d\n", width, height);
        } else {
            fprintf(stderr, "read output_img %s failed\n", output);
        }
    }
    {
        FirmwareConfig firmware;
        firmware.model = model_str_;
        firmware.sys_version = sys_version_;
        firmware.print_id = FLAGS_print_id ? FLAGS_print_id : "";
        firmware.gcode_print_id = FLAGS_gcode_print_id ? FLAGS_gcode_print_id : "";
        firmware.cloud_print_task_id = FLAGS_cloud_print_task_id ? FLAGS_cloud_print_task_id : "";
        ai_inference_result_decide(user_dir_, kind, objects, path, FLAGS_current_layer, firmware);
    }
    return 0;
}

void Detector::cut_blob(const char* gcode_path, float z_height, cv::Mat& image)
{
    const char* parameters = "../blob_opt/parameter.xml";
    cv::Point top_left;
    cv::Point bottom_right;
    cv::Mat cut = image.clone();
    getRect_by_gcode(gcode_path, parameters, z_height, cut, top_left, bottom_right);
    if (!cut.empty())
        image = cut.clone();
}
