/* Function/video.cpp of stock 1.1.8.0's app-server, 0x23144-0x24b88: uploads time-lapse videos to the cloud and tells
 * master-server to rename, remove or mark them. GPLv3. */
#include "video.h"

#include <json-c/json.h>
#include <string.h>
#include <unistd.h>

#include <iostream>

#include "FileManager.h"
#include "Information/printIdProc.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ServerMessage.h"
#include "SystemServer.pb-c.h"
#include "crealityCloud.h"
#include "logc.h"

enum { VIDEO_ADD_PRINT_ID = 1, VIDEO_RENAME, VIDEO_REMOVE, VIDEO_UPLOAD_STATE };

#define CLOUD_VIDEO_NAME "440x-upload-delay-image.mp4"
#define RESULT_NONE 255

static std::string GetPrintidByFilePath(std::string path)
{
    std::string printId = printIdProc::getPrintId();
    if (access(FileManagerGetDelayImageInfoPath(), F_OK) != 0) {
        return printId;
    }
    json_object *info = json_object_from_file(FileManagerGetDelayImageInfoPath());
    if (info == NULL) {
        return printId;
    }
    json_object *list = json_object_object_get(info, "list");
    if (list == NULL) {
        json_object_put(info);
        return printId;
    }
    int count = json_object_array_length(list);
    logcImpl(1, "Function/video.cpp:23", "imageSize = %d", count);
    for (int i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(list, i);
        json_object *video = json_object_object_get(item, "video");
        if (video && json_object_is_type(video, json_type_string)) {
            std::string file = json_object_get_string(video);
            if (file == path) {
                logcImpl(1, "Function/video.cpp:33", "GetPrintidByFilePath findfileinfo = %s", file.c_str());
                json_object *id = json_object_object_get(item, "printId");
                if (id && json_object_is_type(id, json_type_string)) {
                    printId = json_object_get_string(id);
                }
                break;
            }
        }
    }
    json_object_put(info);
    logcImpl(1, "Function/video.cpp:45", "GetPrintidByFilePath printid = %s", printId.c_str());
    return printId;
}

static int ProcVideoUploadState(std::string path, std::string videoId)
{
    logcImpl(1, "Function/video.cpp:51", "ProcVideoUploadState file = %s videoid = %s\n", path.c_str(), videoId.c_str());
    FileControl control = FILE_CONTROL__INIT;
    control.has_cmd = 1;
    control.cmd = VIDEO_UPLOAD_STATE;
    control.has_file = 1;
    control.file.data = (uint8_t *)path.c_str();
    control.file.len = path.length();
    control.has_param1 = 1;
    control.param1.data = (uint8_t *)videoId.c_str();
    control.param1.len = videoId.length();
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1139, file_control, &control);
    return SendToManager(&frame, size);
}

static int OnLocalUploadState(FileUploadState_t state, int progress, void *)
{
    GeneralRes res = GENERAL_RES__INIT;
    logcImpl(1, "Function/video.cpp:71", "local upload delay image state = %d progress = %d", state, progress);
    res.result = RESULT_NONE;
    if (state == FILE_UPLOAD_DONE) {
        res.result = 1;
        std::string path = crealitycloud_get_uploading_videopath();
        std::string videoId = crealitycloud_get_uploaded_videoid();
        ProcVideoUploadState(path, videoId);
    }
    if (state == FILE_UPLOAD_FAILED) {
        res.result = 0;
    }
    if (res.result != RESULT_NONE) {
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1134, general_res, &res);
        SendToManager(&frame, size);
    }
    return 0;
}

static int OnAppUploadState(FileUploadState_t state, int progress, void *)
{
    logcImpl(1, "Function/video.cpp:97", "APP upload delay image state = %d progress = %d", state, progress);
    if (state == FILE_UPLOAD_DONE) {
        std::string path = crealitycloud_get_uploading_videopath();
        std::string videoId = crealitycloud_get_uploaded_videoid();
        ProcVideoUploadState(path, videoId);
    } else if (state == FILE_UPLOAD_FAILED) {
        std::string path = crealitycloud_get_uploading_videopath();
        std::string videoId = "0";
        ProcVideoUploadState(path, videoId);
    }
    return 0;
}

int Video_Upload_Local(std::string &path)
{
    UploadVideoOptions_t options;
    options.path = path;
    if (path.size() != strlen(path.c_str())) {
        options.path = path.substr(0, strlen(path.c_str()));
    }
    options.name = CLOUD_VIDEO_NAME;
    options.printId = GetPrintidByFilePath(path);
    options.onState = OnLocalUploadState;
    options.userData = NULL;
    CLOUD_RESULT ret = crealitycloud_upload_video(options);
    logcImpl(1, "Function/video.cpp:127", "upload local ret %d path = %s", ret, path.c_str());
    return ret;
}

static int Video_Upload_App(const std::string &path, const std::string &printId)
{
    UploadVideoOptions_t options;
    options.path = path;
    if (path.size() != strlen(path.c_str())) {
        options.path = path.substr(0, strlen(path.c_str()));
    }
    options.name = CLOUD_VIDEO_NAME;
    options.printId = printId.size() > 0 ? printId : printIdProc::getPrintId();
    options.onState = OnAppUploadState;
    options.userData = NULL;
    std::string videoId = "2";
    ProcVideoUploadState(options.path, videoId);
    CLOUD_RESULT ret = crealitycloud_upload_video(options);
    logcImpl(1, "Function/video.cpp:145", "upload app ret %d  path = %s", ret, path.c_str());
    return 0;
}

int ProcVideoAddPrintid(std::string &path)
{
    std::string printId = printIdProc::getPrintId();
    logcImpl(1, "Function/video.cpp:152", "ProcVideoAddPrintid file = %s printId = %s\n", path.c_str(), printId.c_str());
    FileControl control = FILE_CONTROL__INIT;
    control.has_cmd = 1;
    control.cmd = VIDEO_ADD_PRINT_ID;
    control.has_printid = 1;
    control.printid.data = (uint8_t *)printId.c_str();
    control.printid.len = printId.size();
    control.has_file = 1;
    control.file.data = (uint8_t *)path.c_str();
    control.file.len = path.length();
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1139, file_control, &control);
    return SendToManager(&frame, size);
}

int ProcVideoRemove(const std::string &printId, const std::string &path)
{
    logcImpl(1, "Function/video.cpp:171", "ProcVideoRemove file = %s\n", path.c_str());
    FileControl control = FILE_CONTROL__INIT;
    control.has_cmd = 1;
    control.cmd = VIDEO_REMOVE;
    if (printId.length() > 0) {
        control.has_printid = 1;
        control.printid.data = (uint8_t *)printId.c_str();
        control.printid.len = printId.length();
    }
    control.has_file = 1;
    control.file.data = (uint8_t *)path.c_str();
    control.file.len = path.length();
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1139, file_control, &control);
    return SendToManager(&frame, size);
}

int ProcVideoRename(const std::string &printId, const std::string &path, const std::string &newPath)
{
    logcImpl(1, "Function/video.cpp:193", "ProcVideoRename file = %s to %s\n", path.c_str(), newPath.c_str());
    FileControl control = FILE_CONTROL__INIT;
    control.has_cmd = 1;
    control.cmd = VIDEO_RENAME;
    if (printId.length() > 0) {
        control.has_printid = 1;
        control.printid.data = (uint8_t *)printId.c_str();
        control.printid.len = printId.length();
    }
    control.has_file = 1;
    control.file.data = (uint8_t *)path.c_str();
    control.file.len = path.length();
    control.has_param1 = 1;
    control.param1.data = (uint8_t *)newPath.c_str();
    control.param1.len = newPath.length();
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1139, file_control, &control);
    return SendToManager(&frame, size);
}

int ProcVideoUpload(const std::string &printId, const std::string &path, const std::string &token)
{
    logcImpl(1, "Function/video.cpp:217", "ProcVideoUpload file = %s\n", path.c_str());
    if (token.size() > 0) {
        logcImpl(1, "Function/video.cpp:222", "ProcVideoUpload new token = %s\n", token.c_str());
    }
    if (access(FileManagerGetDelayImageInfoPath(), F_OK) != 0) {
        return -1;
    }
    json_object *info = json_object_from_file(FileManagerGetDelayImageInfoPath());
    if (info == NULL) {
        return -2;
    }
    json_object *list = json_object_object_get(info, "list");
    if (list == NULL) {
        json_object_put(info);
        return -3;
    }
    int count = json_object_array_length(list);
    logcImpl(1, "Function/video.cpp:240", "imageSize = %d", count);
    for (int i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(list, i);
        json_object *value = json_object_object_get(item, "printId");
        if (value && json_object_is_type(value, json_type_string)) {
            {
                std::string id = json_object_get_string(value);
                if (id != printId) {
                    continue;
                }
            }
            value = json_object_object_get(item, "videoname");
            json_object *video = json_object_object_get(item, "video");
            if (value && json_object_is_type(value, json_type_string) && video && json_object_is_type(video, json_type_string)) {
                std::string file = json_object_get_string(video);
                if (file == path) {
                    logcImpl(1, "Function/video.cpp:259", "ProcVideoUpload findfileinfo = %s", file.c_str());
                    std::string cloudPath = json_object_get_string(video);
                    int ret = Video_Upload_App(cloudPath, printId);
                    json_object_put(info);
                    return ret;
                }
            } else {
                continue;
            }
        } else {
            continue;
        }
    }
    json_object_put(info);
    return -4;
}
