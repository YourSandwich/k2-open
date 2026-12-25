/* libncnn_yolov5.so of stock 1.1.8.0, 0x28124-0x28524: hands a result to the data collection. The names it exports are stock's, the others and the
   file's were chosen here. GPLv3. */
#include "decide.h"

#include <iostream>

void ai_inference_result_decide(std::string mode, std::string img_path, const std::string& kind, const float& confidence, std::string user_dir)
{
    std::cout << "ai_inference_result_decide img_path: " << img_path << std::endl;
    DataTracker tracker(user_dir, "/etc/appetc/alchemistp/");
    tracker.uploadDataDecide(mode, user_dir, kind, confidence, img_path);
}

void ai_inference_result_decide(std::string mode, std::string, const char* kind, const std::vector<Object>& objects, const char* img_path, std::string user_dir)
{
    std::cout << "img_path: " << img_path << std::endl;
    if (objects.size() == 0) {
        std::cout << "objects is empty" << std::endl;
        return;
    }
    DataTracker tracker(user_dir, "/etc/appetc/alchemistp/");
    float confidence;
    if (std::string(kind).find("waste") != std::string::npos)
        confidence = objects[0].score;
    else
        confidence = objects[0].prob;
    tracker.uploadDataDecide(mode, user_dir, std::string(kind), confidence, img_path);
}

void ai_inference_result_decide(const std::string& user_dir, const std::string& kind, const std::vector<Object>& objects, const std::string& img_path, int current_layer, const FirmwareConfig& firmware)
{
    if (kind != "ywjc" && objects.empty())
        return;
    DataTracker tracker(user_dir, "/etc/appetc/alchemistp/");
    tracker.uploadDataDecideK610(user_dir, kind, objects, img_path, current_layer, firmware);
}
