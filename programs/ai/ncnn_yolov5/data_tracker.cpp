/* libncnn_yolov5.so of stock 1.1.8.0, 0x28528-0x2be30: the data collection, when the user has switched it on. The names it exports are stock's, the
   others and the file's were chosen here. GPLv3. */
#include "data_tracker.h"
#include "file_utils.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

#include <json/json.h>

#include "spaghetti_md5.h"

static const std::string base64_chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static const std::map<std::string, TriggerReason> trigger_reasons = {
    {"ywjc", TriggerReason::FOREIGN_OBJECT}, {"zwjc", TriggerReason::DIRT}, {"waste", TriggerReason::WASTE}, {"plate", TriggerReason::PLATE},
    {"ymjc", TriggerReason::SPAGHETTI}, {"fault", TriggerReason::SPAGHETTI}, {"spaghetti", TriggerReason::SPAGHETTI}, {"pasta_platform", TriggerReason::SPAGHETTI}};

static const std::map<TriggerReason, DetectionResult> detection_results = {
    {TriggerReason::DIRT, DetectionResult::DIRT}, {TriggerReason::WASTE, DetectionResult::WASTE}, {TriggerReason::PLATE, DetectionResult::PLATE_MISSING}, {TriggerReason::SPAGHETTI, DetectionResult::SPAGHETTI}};

static std::string base64_encode(const std::string& in)
{
    std::string out;
    int val = 0;
    int bits = -6;
    for (unsigned char c : in) {
        val = (val << 8) + c;
        bits += 8;
        while (bits >= 0) {
            out.push_back(base64_chars[(val >> bits) & 0x3F]);
            bits -= 6;
        }
    }
    if (bits > -6)
        out.push_back(base64_chars[((val << 8) >> (bits + 8)) & 0x3F]);
    while (out.size() % 4)
        out.push_back('=');
    return out;
}

static bool has_mtd1()
{
    int fd = open("/dev/mtd1", O_RDONLY);
    if (fd < 0)
        return false;
    close(fd);
    return true;
}

std::string DataTracker::nowReqIdMs() const
{
    using namespace std::chrono;
    auto ms = duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    return std::to_string(ms);
}

int DataTracker::writePipeJson(const std::string& content) const
{
    std::string name = "pipe-" + currentDateYmd() + ".json";
    std::cout << "DataTracker] upload_file: " << name << std::endl;
    std::string path = data_path + name;
    std::string line = content + '\x03';
    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) {
        std::cout << "DataTracker open file failed: " << path << std::endl;
        return -1;
    }
    size_t done = 0;
    while (done < line.size()) {
        ssize_t n = write(fd, line.data() + done, line.size() - done);
        if (n < 0) {
            std::cout << "DataTracker write file failed: " << path << std::endl;
            close(fd);
            return -1;
        }
        done += n;
    }
    close(fd);
    return 0;
}

// The smallest quality steps that bring a picture under 300 KB, found by halving between 5 and 95.
static bool compress_image(const std::string& from, const std::string& to)
{
    cv::Mat image = cv::imread(from);
    if (image.empty()) {
        std::cerr << "Error: Cannot load image!" << std::endl;
        return false;
    }
    int low = 5;
    int high = 95;
    std::vector<unsigned char> buffer;
    while (low <= high) {
        int quality = (low + high) / 2;
        std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, quality};
        buffer.clear();
        cv::imencode(".jpg", image, buffer, params);
        int size_kb = buffer.size() / 1024;
        if (size_kb > 300)
            high = quality - 1;
        else
            low = quality + 1;
    }
    std::ofstream file(to, std::ios::binary);
    file.write((const char*)buffer.data(), buffer.size());
    return true;
}

int DataTracker::uploadFileHandle(const std::string& user_dir, const std::string& kind, float confidence, const std::string& print_id, const std::string& img_path, std::string& out_path, std::string& req_id, std::string& prob)
{
    std::ostringstream text;
    text << std::fixed << std::setprecision(2) << confidence;
    prob = text.str();
    req_id = nowReqIdMs();
    std::string folder;
    if (kind == "flowCalib")
        folder = cv2d::mergePath({user_dir, "ai_image/", "flow_pa_img/"});
    else if (kind == "flowRatio")
        folder = cv2d::mergePath({user_dir, "ai_image/", "flow_em_img/"});
    if (kind == "flowCalib" || kind == "flowRatio") {
        out_path = image_path + print_id + "-" + kind + "-" + prob + "-" + req_id + ".zip";
        cv2d::zipDirectory(folder, out_path);
    } else {
        out_path = image_path + print_id + "-" + kind + "-" + prob + "-" + req_id + ".jpg";
        std::streampos size = cv2d::getFileSize(img_path);
        if (size == -1) {
            std::cerr << "Could not determine file size!" << std::endl;
            return -1;
        }
        if (size / 1024.0 > 500) {
            if (!compress_image(img_path, out_path)) {
                std::cerr << "compress image failed: " << img_path << " -> " << out_path << std::endl;
                return -1;
            }
        } else if (!cv2d::copyFile(img_path, out_path)) {
            std::cerr << "move file failed: " << img_path << " -> " << out_path << std::endl;
            return -1;
        }
    }
    return 0;
}

std::string DataTracker::currentDateYmd() const
{
    std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm day;
    localtime_r(&now, &day);
    std::ostringstream text;
    text << std::put_time(&day, "%Y%m%d");
    return text.str();
}

static const char* config_names[] = {"config.json", "config.cfg"};

static std::string join(const std::string& folder, const std::string& name)
{
    if (folder.empty())
        return name;
    char last = folder[folder.size() - 1];
    if (last == '/' || last == '\\')
        return folder + name;
    return folder + "/" + name;
}

static bool is_file(const std::string& path)
{
    struct stat info = {};
    return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode);
}

static std::string read_data_path(const std::string& config_dir)
{
    std::string config;
    for (const char* name : config_names) {
        std::string path = join(config_dir, name);
        if (is_file(path)) {
            config = path;
            break;
        }
    }
    if (config.empty()) {
        std::cerr << "[DataTracker] config.json/config.cfg not found under: " << config_dir << std::endl;
        return std::string();
    }
    std::ifstream file(config);
    if (!file.is_open()) {
        std::cerr << "[DataTracker] open config failed: " << config << std::endl;
        return std::string();
    }
    Json::Value root;
    try {
        file >> root;
    } catch (const std::exception& e) {
        std::cerr << "[DataTracker] parse config failed: " << config << ", " << e.what() << std::endl;
        return std::string();
    }
    if (!root.isMember("print_path_new") || !root["print_path_new"].isString()) {
        std::cerr << "[DataTracker] print_path_new missing in: " << config << std::endl;
        return std::string();
    }
    return cv2d::getFilePath(root["print_path_new"].asString());
}

// The user's own switch "share data" on the printer's screen.
static bool ai_share_switch(const std::string& path)
{
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Error opening system_config file: " << path << std::endl;
        return false;
    }
    Json::Value root;
    Json::CharReaderBuilder builder;
    std::string errors;
    if (!Json::parseFromStream(builder, file, &root, &errors)) {
        std::cerr << "Error parsing JSON data: " << errors << std::endl;
        return false;
    }
    if (!root.isMember("user_info") || !root["user_info"].isObject()) {
        std::cerr << "Error finding 'user_info' object" << std::endl;
        return false;
    }
    const Json::Value& user_info = root["user_info"];
    if (!user_info.isMember("data_collect")) {
        std::cerr << "Error finding 'data_collect'" << std::endl;
        return false;
    }
    const Json::Value& data_collect = user_info["data_collect"];
    if (data_collect.isInt())
        return data_collect.asInt() != 0;
    if (data_collect.isBool())
        return data_collect.asBool();
    std::cerr << "'data_collect' has invalid type" << std::endl;
    return false;
}

namespace {
struct UploadFile {
    std::string path;
    time_t time;
};
}

static bool ends_with(const std::string& text, const char* end)
{
    return text.size() >= 4 && text.compare(text.size() - 4, 4, end) == 0;
}

// Keeps the ten newest files and those marked .snd, which another program is sending.
static void remove_old_files(const std::string& folder)
{
    DIR* dir = opendir(folder.c_str());
    if (dir == nullptr)
        return;
    std::vector<UploadFile> files;
    while (dirent* entry = readdir(dir)) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        std::string path = folder + "/" + entry->d_name;
        struct stat info;
        if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
            continue;
        std::string name = entry->d_name;
        if (ends_with(name, ".snd")) {
            remove(path.c_str());
            continue;
        }
        UploadFile file;
        file.path = path;
        file.time = info.st_mtime;
        files.push_back(file);
    }
    closedir(dir);
    if (files.size() > 10) {
        std::sort(files.begin(), files.end(), [](const UploadFile& a, const UploadFile& b) { return a.time < b.time; });
        size_t too_many = files.size() - 10;
        for (size_t i = 0; i < too_many; i++)
            remove(files[i].path.c_str());
    }
}

static bool is_folder(const std::string& path)
{
    struct stat info = {};
    if (stat(path.c_str(), &info) != 0)
        return false;
    return S_ISDIR(info.st_mode);
}

DataTracker::DataTracker(const std::string& user_dir, const std::string& config_dir) : ready(false)
{
    data_path = read_data_path(config_dir);
    std::cout << "[DataTracker] dataUploadPath: " << data_path << std::endl;
    if (!data_path.empty() && data_path[data_path.size() - 1] != '/')
        data_path.push_back('/');
    std::string system_config = cv2d::mergePath(user_dir, "./creality/userdata/config/system_config.json");
    if (!ai_share_switch(system_config)) {
        std::cerr << "[DataTracker] ai_share_switch_judgment close. " << std::endl;
        ready = false;
        return;
    }
    image_path = cv2d::mergePath({user_dir, "ai_upload/"});
    cv2d::createDirectories(image_path);
    remove_old_files(image_path);
    if (is_folder(data_path))
        ready = true;
    else
        ready = false;
}

int DataTracker::uploadDataDecide(std::string mode, const std::string& user_dir, const std::string& kind, float confidence, const std::string& img_path)
{
    if (!ready) {
        std::cerr << "[DataTracker] not ready, upload path: " << data_path << std::endl;
        return -1;
    }
    std::string out_path, req_id, prob;
    if (uploadFileHandle(user_dir, kind, confidence, mode, img_path, out_path, req_id, prob) != 0) {
        std::cerr << "[DataTracker] uploadFileHandle failed" << std::endl;
        return -1;
    }
    std::string data = prob + "|" + req_id + "|" + out_path + "|ai";
    Json::Value root;
    root["reqId"] = req_id;
    root["dn"] = "00000000000000";
    root["code"] = "key609";
    root["data"] = data;
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    std::string text = Json::writeString(builder, root);
    std::cout << "k609 content_str:" << text << std::endl;
    std::string content = text;
    if (has_mtd1())
        content = base64_encode(text) + "33";
    int ret = writePipeJson(content);
    std::cout << "uploadData success, content_str:" << cv2d::getFileName(out_path) << std::endl;
    return ret;
}

int DataTracker::trackUnlocked(const TrackEvent& event)
{
    TriggerReason trigger_reason = event.trigger_reason;
    int print_stage = event.print_stage;
    AlgAttribute alg = event.alg;
    FirmwareUpdateAttribute firmware = event.firmware;
    Json::Value data;
    if (alg.detection_result == DetectionResult::NORMAL)
        data["callback_type"] = "normal";
    else
        data["callback_type"] = "anomaly";
    data["trigger_reason"] = (int)trigger_reason;
    data["detection_result"] = (int)alg.detection_result;
    data["confidence"] = alg.confidence;
    data["rect_info"] = alg.rect_info;
    data["file_name"] = alg.file_name;
    data["print_stage"] = print_stage;
    data["current_layer_height"] = firmware.current_layer;
    data["print_id"] = firmware.print_id;
    data["gcode_print_id"] = firmware.gcode_print_id;
    data["cloud_print_task_id"] = firmware.cloud_print_task_id;
    Json::Value root;
    root["reqId"] = nowReqIdMs();
    root["code"] = "key610";
    root["data"] = data;
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    builder["precision"] = 2;
    builder["precisionType"] = "decimal";
    std::string text = Json::writeString(builder, root);
    std::cout << "k610 content_str: " << text << std::endl;
    std::string content = text;
    if (has_mtd1())
        content = base64_encode(text) + "33";
    return writePipeJson(content);
}

int DataTracker::uploadDataDecideK610(const std::string& user_dir, const std::string& kind, const std::vector<Object>& objects, const std::string& img_path, int current_layer, const FirmwareConfig& firmware)
{
    if (!ready) {
        std::cerr << "[DataTracker] not ready, upload path: " << data_path << std::endl;
        return -1;
    }
    float confidence = 0;
    if (!objects.empty()) {
        if (kind == "waste")
            confidence = objects[0].score;
        else
            confidence = objects[0].prob;
    }
    std::string out_path, req_id, prob;
    if (uploadFileHandle(user_dir, kind, confidence, firmware.model, img_path, out_path, req_id, prob) != 0) {
        std::cerr << "[DataTracker] uploadFileHandle failed" << std::endl;
        return -1;
    }
    TrackEvent event;
    auto reason = trigger_reasons.find(kind);
    if (reason == trigger_reasons.end()) {
        std::cerr << "[DataTracker] unknown trigger reason: " << kind << std::endl;
        return -1;
    }
    event.trigger_reason = reason->second;
    switch (event.trigger_reason) {
    case TriggerReason::FOREIGN_OBJECT:
    case TriggerReason::DIRT:
    case TriggerReason::PLATE:
        event.print_stage = 1;
        break;
    case TriggerReason::SPAGHETTI:
    case TriggerReason::WASTE:
        event.print_stage = 2;
        break;
    default:
        std::cerr << "[DataTracker] unknown trigger reason: " << (int)event.trigger_reason << std::endl;
        return -1;
    }
    event.firmware.current_layer = current_layer;
    event.firmware.print_id = firmware.print_id;
    event.firmware.gcode_print_id = firmware.gcode_print_id;
    event.firmware.cloud_print_task_id = firmware.cloud_print_task_id;
    event.alg.confidence = confidence;
    if (!objects.empty()) {
        std::ostringstream text;
        text << std::fixed << std::setprecision(2) << objects[0].rect.x << "," << objects[0].rect.y << "," << objects[0].rect.width << "," << objects[0].rect.height;
        event.alg.rect_info = text.str();
    }
    event.alg.file_name = out_path;
    if (event.trigger_reason == TriggerReason::FOREIGN_OBJECT) {
        bool plate = false;
        bool object = false;
        for (const auto& obj : objects) {
            if (obj.label == 1)
                plate = true;
            else
                object = true;
        }
        if (plate && object)
            event.alg.detection_result = DetectionResult::PLATE_AND_FOREIGN_OBJECT;
        else if (plate)
            event.alg.detection_result = DetectionResult::PLATE;
        else if (object)
            event.alg.detection_result = DetectionResult::FOREIGN_OBJECT;
        else
            event.alg.detection_result = DetectionResult::NORMAL;
    } else if (event.alg.confidence > 0) {
        auto result = detection_results.find(event.trigger_reason);
        if (result != detection_results.end())
            event.alg.detection_result = result->second;
    } else {
        event.alg.detection_result = DetectionResult::NORMAL;
    }
    event.alg.version = event.trigger_reason == TriggerReason::SPAGHETTI ? SPAGHETTI_BIN_MD5 : firmware.sys_version;
    return trackUnlocked(event);
}
