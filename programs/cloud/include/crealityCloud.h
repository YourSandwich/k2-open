// The interface of Creality's cloud library, libcrealitycloud.so of 1.1.8.0, as app-server uses it.
#pragma once
#include <json-c/json.h>

#include <functional>
#include <string>
#include <vector>

#include "JsonObject.h"

enum CLOUD_SERVER_TYPE { CLOUD_SERVER_0, CLOUD_SERVER_1, CLOUD_SERVER_2, CLOUD_SERVER_3, CLOUD_SERVER_4, CLOUD_SERVER_5 };
enum CLOUD_RESULT { CLOUD_RESULT_OK, CLOUD_RESULT_FAIL };
enum CloudLang_t { CLOUD_LANG_0 };
enum ATTR_TYPE { ATTR_TELEMETRY, ATTR_STATE };
enum CMD_TYPE { CMD_GET, CMD_SET };
enum CREALITYCLOUD_STATUS {
    CREALITYCLOUD_IDLE,
    CREALITYCLOUD_REGISTER,   // asks for the printer's account at the MQTT server
    CREALITYCLOUD_CONNECT,    // waits for the MQTT connection
    CREALITYCLOUD_CONNECTED,  // sends all values once
    CREALITYCLOUD_RUNNING     // sends what changed
};
enum FileUploadState_t {
    FILE_UPLOAD_IDLE,
    FILE_UPLOAD_DONE,
    FILE_UPLOAD_RUNNING,
    FILE_UPLOAD_PACKING,
    FILE_UPLOAD_FAILED,
    FILE_UPLOAD_CANCELLED,
    FILE_UPLOAD_STOPPED
};
enum CloudDownloadState_t { CLOUD_DOWNLOAD_DONE, CLOUD_DOWNLOAD_RUNNING, CLOUD_DOWNLOAD_FAILED, CLOUD_DOWNLOAD_STOPPED };
enum UpgradeTarget_t { UPGRADE_TARGET_SYSTEM, UPGRADE_TARGET_CFS };

struct CREALITYCLOUD_INIT_PARAM {
    std::string filePath;
    std::string sn;
    std::string mac;
    std::string model;
    std::string productionSn;
    std::string systemVersion;
    std::string hardwareVersion;
    std::string osVersion;
    CloudLang_t language;
    std::string platform;
    unsigned short deviceType;
    unsigned short iotType;
    CLOUD_SERVER_TYPE server;
};

struct NewImageInfo {
    bool force;
    std::string version;
    std::string name;
    unsigned int size;
    std::string manual;
    std::string url;
};

struct UploadVideoOptions_t {
    std::string name;
    std::string path;
    std::string printId;
    std::function<int(FileUploadState_t, int, void *)> onState;
    void *userData;
};

struct cloudDownloadOptions_t {
    std::string url;
    std::string path;
    std::function<int(int, std::string)> onState;  // CloudDownloadState_t and the file
    std::function<int(int)> onProgress;
};

int crealitycloud_init(CREALITYCLOUD_INIT_PARAM &param);
int crealitycloud_uninit();
int crealitycloud_start(std::function<void(int)> onStatus);
int crealitycloud_stop();
int crealitycloud_reset(CLOUD_SERVER_TYPE server);
CREALITYCLOUD_STATUS crealitycloud_getstatus();
void crealitycloud_change_language(CloudLang_t language);
void crealitycloud_registorattr(ATTR_TYPE type, const std::string &name, int value, int interval);
void crealitycloud_registorattr(ATTR_TYPE type, const std::string &name, double value, int interval);
void crealitycloud_registorattr(ATTR_TYPE type, const std::string &name, const JsonObject &value, int interval);
void crealitycloud_registorattr(ATTR_TYPE type, const std::string &name, std::string value, int interval);
void crealitycloud_updateattr(ATTR_TYPE type, const std::string &name, void *value);
void crealitycloud_changInterval(const std::string &name, int interval);
void crealitycloud_addtogethor(const std::string &name, std::vector<std::string> &others);
void crealitycloud_sendattr(std::string &text);
// onCmd gets the number of the request, the values and userData. Its result 1 is answered as success, 0 not at all, any other as failure.
void crealitycloud_registorcmd(CMD_TYPE type, const std::string &name, std::function<int(int, json_object *, void *)> onCmd, void *userData);
void crealitycloud_responsecmd(int id, std::string &text);
std::string crealitycloud_get_materials(std::string &body);
std::string crealitycloud_get_stem_mode_list(const std::string &body);
std::string crealitycloud_get_stem_mode_detail(const std::string &id);
std::vector<std::string> crealitycloud_get_user_materials(const std::string &path);
bool crealitycloud_check_upgrade(NewImageInfo *info, UpgradeTarget_t target);
int crealitycloud_start_upgrade(std::string &folder, NewImageInfo &info, UpgradeTarget_t target,
                                std::function<int(CloudDownloadState_t, int, UpgradeTarget_t, const std::string &)> onState);
int crealitycloud_stop_upgrade();
int crealitycloud_download_file(std::string &url, std::string &path, std::function<void(int)> onProgress);
int crealitycloud_download_file(cloudDownloadOptions_t &options);
CLOUD_RESULT crealitycloud_upload_video(UploadVideoOptions_t &options);
std::string crealitycloud_get_uploading_videopath();
std::string crealitycloud_get_uploaded_videoid();
int crealitycloud_upload_log(std::string &path, std::function<int(FileUploadState_t, int, void *)> onState, void *userData);
void crealitycloud_stopload_log();
std::string crealitycloud_get_logid();
int crealitycloud_submit_picture(std::string &path, std::function<int(FileUploadState_t, int, void *)> onState, void *userData);
std::string crealitycloud_local_print(std::string &workId, std::string &fileName, const std::string &thumbnail);
void crealitycloud_set_printid(std::string &id);
std::string crealitycloud_get_printid();
int crealitycloud_download_userinfo();
void crealitycloud_get_userinfo(std::string &nickName, std::string &userId, std::string &avatar, std::string &avatarFile);
void crealitycloud_get_tbinfo(std::string &token, std::string &id, std::string &deviceName);
std::string crealitycloud_get_jwttoken();
std::string crealitycloud_get_cur_server();
std::string crealitycloud_get_user_server();
