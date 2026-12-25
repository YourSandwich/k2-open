/* libncnn_yolov5.so of stock 1.1.8.0, 0x28528-0x2be30: the data collection, when the user has switched it on. The names it exports are stock's, the
   others and the file's were chosen here. GPLv3. */
#pragma once
#include "object.h"

#include <string>
#include <vector>

enum class TriggerReason : int { FOREIGN_OBJECT = 2, SPAGHETTI = 3, WASTE = 4, DIRT = 5, PLATE = 6 };
enum class DetectionResult : int { NORMAL = 0, PLATE = 1, FOREIGN_OBJECT = 2, PLATE_AND_FOREIGN_OBJECT = 3, SPAGHETTI = 4, WASTE = 5, DIRT = 6, PLATE_MISSING = 7 };

struct FirmwareConfig {
    std::string model = "";
    std::string sys_version = "";
    std::string print_id = "";
    std::string gcode_print_id = "";
    std::string cloud_print_task_id = "";
};

struct AlgAttribute {
    float confidence = 0;
    std::string rect_info = "";
    std::string version = "";
    std::string file_name = "";
    DetectionResult detection_result;
};

struct FirmwareUpdateAttribute {
    int current_layer = 0;
    std::string print_id = "";
    std::string gcode_print_id = "";
    std::string cloud_print_task_id = "";
};

struct TrackEvent {
    TriggerReason trigger_reason;
    int print_stage;
    AlgAttribute alg;
    FirmwareUpdateAttribute firmware;
};

// Copies pictures into a folder that another program uploads, and describes each in a file beside them.
class DataTracker {
public:
    DataTracker(const std::string& user_dir, const std::string& config_dir);
    int uploadDataDecide(std::string mode, const std::string& user_dir, const std::string& kind, float confidence, const std::string& img_path);
    int uploadDataDecideK610(const std::string& user_dir, const std::string& kind, const std::vector<Object>& objects, const std::string& img_path, int current_layer, const FirmwareConfig& firmware);

private:
    int trackUnlocked(const TrackEvent& event);
    int uploadFileHandle(const std::string& user_dir, const std::string& kind, float confidence, const std::string& print_id, const std::string& img_path, std::string& out_path, std::string& req_id, std::string& prob);
    int writePipeJson(const std::string& content) const;
    std::string nowReqIdMs() const;
    std::string currentDateYmd() const;

    std::string data_path;  // 0x00: where the description goes
    bool ready;             // 0x18
    std::string image_path; // 0x1c: ai_upload/
};
