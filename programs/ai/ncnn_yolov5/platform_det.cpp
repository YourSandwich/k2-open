/* libncnn_yolov5.so of stock 1.1.8.0, 0x303fc-0x38328: looks for the plate by comparing with a picture of it. The names it exports are stock's, the
   others and the file's were chosen here. GPLv3. */
#include "platform_det.h"

#include <fstream>
#include <iostream>

#include <nlohmann/json.hpp>

struct PlatformDetectionConfig {
    std::string templateImagePath;
    double threshold;
    float scaleFactor;
};

int loadConfig(const std::string& path, PlatformDetectionConfig& config)
{
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Error: Unable to open config file!" << std::endl;
        return -1;
    }
    nlohmann::json j;
    file >> j;
    config.templateImagePath = std::string(j["platform"]["templateMatching"]["templateImagePath"]);
    config.threshold = j["platform"]["templateMatching"]["threshold"];
    config.scaleFactor = j["platform"]["templateMatching"]["scaleFactor"];
    return 2;
}

int detect_platform_template(const std::string& config_path, const cv::Mat& image, std::vector<Object>& objects, const char*)
{
    PlatformDetectionConfig config;
    int ret = loadConfig(config_path, config);
    if (ret != 2)
        return ret;
    cv::Mat templ = cv::imread(config.templateImagePath, cv::IMREAD_COLOR);
    if (templ.empty()) {
        std::cerr << "Error: Template image is empty!" << std::endl;
        return -3;
    }
    cv::Rect roi(711, 505, 317, 215);
    cv::Mat plate = image(roi);
    cv::Mat gray, templ_gray;
    cv::cvtColor(plate, gray, cv::COLOR_BGR2GRAY);
    cv::cvtColor(templ, templ_gray, cv::COLOR_BGR2GRAY);
    cv::Mat small, templ_small;
    cv::resize(gray, small, cv::Size(), config.scaleFactor, config.scaleFactor);
    cv::resize(templ_gray, templ_small, cv::Size(), config.scaleFactor, config.scaleFactor);
    cv::Mat result;
    cv::matchTemplate(small, templ_small, result, cv::TM_CCOEFF_NORMED);
    double max_val;
    cv::Point max_loc;
    cv::minMaxLoc(result, nullptr, &max_val, nullptr, &max_loc);
    if (max_val >= config.threshold) {
        max_loc.x /= config.scaleFactor;
        max_loc.y /= config.scaleFactor;
        max_loc.x += roi.x;
        max_loc.y += roi.y;
        objects.push_back({cv::Rect_<float>(max_loc.x, max_loc.y, templ.cols, templ.rows), 0, static_cast<float>(max_val), 1.0f});
        return 1;
    }
    objects.push_back({cv::Rect_<float>(0, 0, 0, 0), 0, static_cast<float>(max_val)});
    return 0;
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type" /* stock forgot the last return: gcc 8.3 runs on into the end for an empty picture, which gives -1 */
int PlatformDet(DetectionInput& input, DetectionOutput& output)
{
    cv::Mat image = cv::imread(input.image_path, cv::IMREAD_COLOR);
    if (image.empty()) {
        std::cerr << "Error: Input image is empty!" << std::endl;
        return -1;
    }
    std::vector<Object> objects;
    int ret = detect_platform_template(input.config_path, image, objects, "default_mode");
    output.objects = objects;
    if (ret == 0) {
        output.plate_missing = true;
        return ret;
    }
    if (ret == 1) {
        output.plate_missing = false;
        return ret;
    }
    output.plate_missing = false;
    std::cerr << "Error: Unexpected result value " << ret << std::endl;
}
#pragma GCC diagnostic pop
