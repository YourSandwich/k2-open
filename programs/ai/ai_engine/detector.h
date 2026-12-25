/* ai_engine of stock 1.1.8.0, 0x4c89c-0x7dcdc: one check of one picture. All names were chosen here. GPLv3. */
#pragma once

#include <map>
#include <string>

#include <opencv2/opencv.hpp>

#include "yolov5.h"

class Detector {
public:
    explicit Detector(const std::string& user_dir);

    // Takes a picture with the camera and looks at it; output gets the path of the picture with the marks.
    int detect(int camera, int mode, Results* results, int* count, char* output);

private:
    int last_flow_picture(const std::string& folder);
    void parse_param_file();
    int detect_picture(const char* path, int mode, Results* results, int* count, const char* output);
    void cut_blob(const char* gcode_path, float z_height, cv::Mat& image);

    std::string user_dir_;
    std::string config_path_;
    std::string version_path_;
    std::string model_str_;
    std::string sys_version_;
};
