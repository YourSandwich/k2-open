/* detection of stock 1.1.8.0, 0x15104-0x15f80: runs one detector on a picture file. Nothing on the printer starts it. GPLv3. */
#include "decide.h"
#include "yolov5.h"

#include <cstdio>
#include <iostream>

#include <opencv2/opencv.hpp>

int main(int argc, char** argv)
{
    if (argc != 4 && argc != 6) {
        fprintf(stderr, "Usage: %s [imagepath] [savepath] [mode] \n", argv[0]);
        fprintf(stderr, "or Usage: %s [imagepath] [savepath] [mode] [gcode_file] [z_height]\n", argv[0]);
        return -1;
    }
    const char* image_path = argv[1];
    const char* save_path = argv[2];
    const char* mode = argv[3];
    cv::Mat image = cv::imread(image_path, 1);
    cv::Mat copy = image.clone();
    if (image.empty()) {
        fprintf(stderr, "cv::imread %s failed\n", image_path);
        return -1;
    }
    std::vector<Object> objects;
    if (std::string(mode).find("waste") != std::string::npos)
        detect_yolov5(image_path, image, objects, mode);
    else if (std::string(mode).find("plate") != std::string::npos)
        detect_traditional_alg(image_path, objects, mode);
    else
        detect_yolov5(image, objects, mode);
    draw_objects(image, objects, save_path, mode);
    Results results[10];
    int count;
    get_results(image, objects, results, &count, mode);
    std::string user_dir = "/mnt/UDISK/";
    FirmwareConfig firmware;
    firmware.model = "";
    firmware.sys_version = "";
    firmware.print_id = "";
    firmware.gcode_print_id = "";
    firmware.cloud_print_task_id = "";
    ai_inference_result_decide(user_dir, mode, objects, image_path, 0, firmware);
    return 0;
}
