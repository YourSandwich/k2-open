/* libncnn_yolov5.so of stock 1.1.8.0, 0x303fc-0x38328: looks for the plate by comparing with a picture of it. The names it exports are stock's, the
   others and the file's were chosen here. GPLv3. */
#pragma once
#include "object.h"

#include <string>
#include <vector>

struct DetectionInput {
    std::string image_path;
    std::string config_path;
};

struct DetectionOutput {
    bool plate_missing;
    std::vector<Object> objects;
};

int PlatformDet(DetectionInput& input, DetectionOutput& output);
