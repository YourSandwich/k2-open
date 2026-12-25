/* libncnn_yolov5.so of stock 1.1.8.0, 0x28124-0x28524: hands a result to the data collection. The names it exports are stock's, the others and the
   file's were chosen here. GPLv3. */
#pragma once
#include "data_tracker.h"

void ai_inference_result_decide(std::string mode, std::string img_path, const std::string& kind, const float& confidence, std::string user_dir);
void ai_inference_result_decide(std::string mode, std::string unused, const char* kind, const std::vector<Object>& objects, const char* img_path, std::string user_dir);
void ai_inference_result_decide(const std::string& user_dir, const std::string& kind, const std::vector<Object>& objects, const std::string& img_path, int current_layer, const FirmwareConfig& firmware);
