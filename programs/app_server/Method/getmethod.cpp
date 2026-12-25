/* Method/getmethod.cpp of stock 1.1.8.0's app-server, 0x70b30-0x77b04: the answers to the cloud's questions: hours printed, lists of
 * gcode files and videos, the space on the disk and the objects of the print. GPLv3. */
#include "getmethod.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <iostream>
#include <string>
#include <vector>

/* The order of the includes is stock's: the constants and the inline functions of the headers lie in it. */
#include "JsonInter.h"
#include "crealityCloud.h"
#include "ServerMessage.h"
#include "Function/multiColor/materialInfo.h"
#include "Function/multiColor/idConversion.h"
#include "DiskInfo.h"
#include "FileManager.h"
#include "SystemCmd.h"
#include "deviceinfo.h"
#include "logc.h"
#include "objectsProto.h"
#include "systemconfig.h"

#define FILE_TYPE_FOLDER 4
#define FOLDER_OF_PLATES 3
#define BYTES_PER_MB 1048576.0
#define OBJECTS_SIZE 0x100000

const int VIDEOS_PER_PAGE = 10;

static SystemCmdShm objectsShm;

static int ReportTotalPrintTime(int id)
{
    json_object *answer = json_object_new_object();
    std::string total = std::to_string(GetTotalTime());
    json_object_object_add(answer, "allPrintTime", json_object_new_string(total.c_str()));
    std::string attributes = json_object_to_json_string(answer);
    crealitycloud_sendattr(attributes);
    json_object_object_add(answer, "code", json_object_new_int(0));
    json_object_object_add(answer, "msg", json_object_new_string("success"));
    std::string response = json_object_to_json_string(answer);
    crealitycloud_responsecmd(id, response);
    json_object_put(answer);
    return 0;
}

static void CopyFileInfo(json_object *file, json_object *result)
{
    JsonInter::add(result, "name", JsonInter::getstring(file, "name"));
    JsonInter::add(result, "path", JsonInter::getstring(file, "path"));
    JsonInter::add(result, "file_size", JsonInter::getint64(file, "file_size", 0));
    JsonInter::add(result, "file_create_time", JsonInter::getint64(file, "create_time", 0));
}

static std::vector<double> SplitWeights(const std::string &text, double &total)
{
    std::vector<double> result;
    std::vector<std::string> parts = idConversion::split(text, ", ");
    for (int i = 0; (size_t)i < parts.size(); i++) {
        if (parts[i].size() && isdigit(parts[i][0])) {
            double weight = std::stod(parts[i]);
            result.push_back(weight);
            total += weight;
        }
    }
    return result;
}

static void AddFile(json_object *file, json_object *list, bool isPlate)
{
    json_object *result = json_object_new_object();
    if (isPlate) {
        JsonInter::add(result, "name", JsonInter::getstring(file, "name"));
        JsonInter::add(result, "path", JsonInter::getstring(file, "path"));
        JsonInter::add(result, "print_time", JsonInter::getint64(file, "timeCost", 0));
        JsonInter::add(result, "thumbnail", JsonInter::getstring(file, "preview"));
        double total = 0;
        if (JsonInter::getstring(file, "materialColors").size()) {
            std::vector<std::string> types = idConversion::split(JsonInter::getstring(file, "material"), ";");
            std::vector<std::string> colors = idConversion::split(JsonInter::getstring(file, "materialColors"), ";");
            std::vector<double> weights = SplitWeights(JsonInter::getstring(file, "filamentWeight"), total);
            if (types.size() == colors.size() && colors.size() == weights.size()) {
                json_object *filaments = json_object_new_array();
                JsonInter::add(result, "colors", filaments);
                for (int i = 0; (size_t)i < types.size(); i++) {
                    json_object *filament = json_object_new_object();
                    JsonInter::add(filament, "type", types[i]);
                    JsonInter::add(filament, "color", toCloudColor(colors[i]));
                    JsonInter::add(filament, "use", rackMaterial::newDouble(weights[i], 2));
                    json_object_array_add(filaments, filament);
                }
            }
        }
        JsonInter::add(result, "use", rackMaterial::newDouble(total, 2));
    } else {
        CopyFileInfo(file, result);
        JsonInter::add(result, "thumbnail", JsonInter::getstring(file, "preview"));
    }
    json_object_array_add(list, result);
}

static void AddFiles(json_object *files, json_object *list, bool arePlates)
{
    if (!files) {
        return;
    }
    for (size_t i = 0; i < json_object_array_length(files); i++) {
        json_object *file = json_object_array_get_idx(files, i);
        if (JsonInter::getint(file, "type", 0) == FILE_TYPE_FOLDER) {
            if (JsonInter::getint(file, "custom_types", 0) == FOLDER_OF_PLATES) {
                json_object *folder = json_object_new_object();
                CopyFileInfo(file, folder);
                json_object *plates = json_object_new_array();
                JsonInter::add(folder, "plates", plates);
                json_object_array_add(list, folder);
                AddFiles(JsonInter::getarray(file, "file"), plates, true);
            } else {
                AddFiles(JsonInter::getarray(file, "file"), list, false);
            }
        } else {
            AddFile(file, list, arePlates);
        }
    }
}

static json_object *GetGcodeInfo(const char *path, json_object *list)
{
    json_object *files = json_object_from_file(path);
    if (files && json_object_is_type(files, json_type_array)) {
        AddFiles(files, list, false);
    }
    if (files) {
        json_object_put(files);
    }
    logcImpl(1, "Method/getmethod.cpp:120", "GetGcodeInfo : %s", json_object_to_json_string(list));
    return list;
}

static int ReportFiles(int id, int page, int fromUsb, int filesPerPage)
{
    int count = 0;
    int pages = 0;
    int left = 0;
    int size = 10;
    if (filesPerPage) {
        size = filesPerPage;
    }
    json_object *answer = json_object_new_object();
    json_object *files = json_object_new_array();
    json_object *shown = json_object_new_array();
    if (fromUsb) {
        files = GetGcodeInfo(FileManagerGetUdiskGcodeFileInfoPath(), files);
    } else {
        files = GetGcodeInfo(FileManagerGetLocalGcodeFileInfoPath(), files);
    }
    if (json_object_get_type(files) == json_type_array) {
        int total = json_object_array_length(files);
        int start = total < page * size ? total : page * size;
        int end = total < page * size + size ? total : page * size + size;
        for (int i = start; i < end; i++) {
            json_object *file = json_object_array_get_idx(files, i);
            json_object_array_add(shown, json_object_get(file));
            count++;
        }
        pages = total / size;
        left = total % size;
        if (left) {
            pages++;
        }
    }
    if (fromUsb) {
        json_object_object_add(answer, "uFileList", shown);
    } else {
        json_object_object_add(answer, "pFileList", shown);
    }
    json_object_object_add(answer, "total_page", json_object_new_int(pages));
    json_object_object_add(answer, "page_size", json_object_new_int(count));
    std::string attributes = json_object_to_json_string(answer);
    crealitycloud_sendattr(attributes);
    json_object_object_add(answer, "code", json_object_new_int(0));
    json_object_object_add(answer, "msg", json_object_new_string("success"));
    std::string response = json_object_to_json_string(answer);
    crealitycloud_responsecmd(id, response);
    json_object_put(answer);
    json_object_put(files);
    return 0;
}

static std::string GetFileName(const char *path)
{
    if (!path) {
        return "";
    }
    const char *slash = strrchr(path, '/');
    if (slash) {
        return slash + 1;
    }
    return "";
}

static int ReportVideoFilesInfo(int id, int page)
{
    json_object *answer = json_object_new_object();
    json_object *content = json_object_new_array();
    if (!page) {
        json_object_object_add(answer, "cmd", json_object_new_string("getVideoFiles"));
        json_object_object_add(answer, "sn", json_object_new_string("1"));
    } else {
        json_object_object_add(answer, "cmd", json_object_new_string("getElapseInfor"));
        json_object_object_add(answer, "sn", json_object_new_string("0"));
        json_object_object_add(answer, "pageNo", json_object_new_int(page));
    }
    json_object_object_add(answer, "content", content);
    if (access(FileManagerGetDelayImageInfoPath(), F_OK) == 0) {
        json_object *root = json_object_from_file(FileManagerGetDelayImageInfoPath());
        if (root) {
            json_object *list = json_object_object_get(root, "list");
            if (list) {
                int total = json_object_array_length(list);
                logcImpl(1, "Method/getmethod.cpp:211", "imageSize = %d", total);
                int start = 0;
                int end = total;
                if (page) {
                    int pages = total % VIDEOS_PER_PAGE == 0 ? total / VIDEOS_PER_PAGE : total / VIDEOS_PER_PAGE + 1;
                    json_object_object_add(answer, "total_pages", json_object_new_int(pages));
                    json_object_object_add(answer, "totalPrint", json_object_new_int(total));
                    if (page <= pages) {
                        start = VIDEOS_PER_PAGE * (page - 1);
                        end = total < VIDEOS_PER_PAGE * page ? total : VIDEOS_PER_PAGE * page;
                    } else {
                        start = end;
                    }
                }
                for (int i = start; i < end; i++) {
                    json_object *entry = json_object_new_object();
                    json_object_array_add(content, entry);
                    json_object *image = json_object_array_get_idx(list, i);
                    json_object *value = json_object_object_get(image, "printId");
                    if (value && json_object_is_type(value, json_type_string)) {
                        json_object_object_add(entry, "printId", json_object_new_string(json_object_get_string(value)));
                    }
                    value = json_object_object_get(image, "name");
                    if (value && json_object_is_type(value, json_type_string)) {
                        json_object_object_add(
                            entry, "gcodeFile",
                            json_object_new_string(GetFileName(json_object_get_string(value)).c_str()));
                    }
                    value = json_object_object_get(image, "gcodename");
                    if (value && json_object_is_type(value, json_type_string)) {
                        json_object_object_add(entry, "gcodeName",
                                               json_object_new_string(json_object_get_string(value)));
                    }
                    time_t time = 0;
                    char text[80];
                    value = json_object_object_get(image, "starttime");
                    if (value && json_object_is_type(value, json_type_int)) {
                        time = json_object_get_int64(value);
                        struct tm *local = localtime(&time);
                        memset(text, 0, sizeof(text));
                        strftime(text, sizeof(text), "%Y-%m-%d_%H-%M-%S", local);
                        json_object_object_add(entry, "start", json_object_new_string(text));
                    }
                    value = json_object_object_get(image, "printtime");
                    if (value && json_object_is_type(value, json_type_int)) {
                        time += json_object_get_int64(value);
                        struct tm *local = localtime(&time);
                        memset(text, 0, sizeof(text));
                        strftime(text, sizeof(text), "%Y-%m-%d_%H-%M-%S", local);
                        json_object_object_add(entry, "end", json_object_new_string(text));
                    }
                    json_object *videos = json_object_new_array();
                    json_object_object_add(entry, "elapsefiles", videos);
                    json_object *video = json_object_new_object();
                    json_object_array_add(videos, video);
                    value = json_object_object_get(image, "video");
                    if (value && json_object_is_type(value, json_type_string)) {
                        json_object_object_add(video, "file", json_object_new_string(json_object_get_string(value)));
                    }
                    value = json_object_object_get(image, "videoname");
                    if (value && json_object_is_type(value, json_type_string)) {
                        json_object_object_add(video, "name", json_object_new_string(json_object_get_string(value)));
                    }
                    value = json_object_object_get(image, "duration");
                    if (value && json_object_is_type(value, json_type_int)) {
                        json_object_object_add(video, "duration", json_object_new_int(json_object_get_int(value)));
                    }
                    value = json_object_object_get(image, "size");
                    if (value && json_object_is_type(value, json_type_int)) {
                        json_object_object_add(video, "size", json_object_new_int(json_object_get_int(value)));
                    }
                    value = json_object_object_get(image, "upload");
                    if (value && json_object_is_type(value, json_type_int)) {
                        json_object_object_add(video, "upload", json_object_new_int(json_object_get_int(value)));
                    }
                    value = json_object_object_get(image, "videoid");
                    if (value && json_object_is_type(value, json_type_int)) {
                        json_object_object_add(video, "cloudElapseVideold",
                                               json_object_new_int(json_object_get_int(value)));
                    }
                }
            }
            json_object_put(root);
        } else {
            logcImpl(2, "Method/getmethod.cpp:317", "read json object fail\n");
        }
    } else {
        logcImpl(2, "Method/getmethod.cpp:318", "no file\n");
    }
    std::string response = json_object_to_json_string(answer);
    logcImpl(1, "Method/getmethod.cpp:321", "ReportVideoFilesInfo response = %s", response.c_str());
    crealitycloud_responsecmd(id, response);
    json_object_put(answer);
    return 0;
}

static int ReportSpaceInfo(int id)
{
    DiskUsage usage = DiskInfoGetUserData(GetModel());
    double total = usage.totalSize;
    double freeSize = DiskInfoGetFreeSize(FileManagerGetMntUDISKPath()) / BYTES_PER_MB;
    double used = total - freeSize;
    double logs = DiskInfoGetFolderSize(FileManagerGetLogPath()) / BYTES_PER_MB;
    double videos = DiskInfoGetFolderSize(FileManagerGetDelayImagePath()) / BYTES_PER_MB;
    double gcode = DiskInfoGetFolderSize(GetSdPath()) / BYTES_PER_MB;
    double other = used - gcode - videos - logs;
    json_object *answer = json_object_new_object();
    char text[128];
    snprintf(text, sizeof(text), "%0.2f", total);
    json_object_object_add(answer, "totalSize", json_object_new_double_s(total, text));
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%0.2f", gcode);
    json_object_object_add(answer, "gcode", json_object_new_double_s(gcode, text));
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%0.2f", videos);
    json_object_object_add(answer, "video", json_object_new_double_s(videos, text));
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%0.2f", logs);
    json_object_object_add(answer, "log", json_object_new_double_s(logs, text));
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%0.2f", other);
    json_object_object_add(answer, "other", json_object_new_double_s(other, text));
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%0.2f", used);
    json_object_object_add(answer, "usedSize", json_object_new_double_s(used, text));
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%0.2f", freeSize);
    json_object_object_add(answer, "canUseSize", json_object_new_double_s(freeSize, text));
    json_object_object_add(answer, "code", json_object_new_int(0));
    json_object_object_add(answer, "msg", json_object_new_string("success"));
    std::string response = json_object_to_json_string(answer);
    crealitycloud_responsecmd(id, response);
    json_object_put(answer);
    return 0;
}

std::string CutPrintObjects(std::string &text, int number, int maxLength)
{
    json_object *root = json_tokener_parse(text.c_str());
    if (root == NULL) {
        return "";
    }
    json_object *objects = JsonInter::getarray(root, "objects");
    json_object *excluded = JsonInter::getarray(root, "excluded_objects");
    std::string current = JsonInter::getstring(root, "current_object");
    json_object *answer = json_object_new_object();
    JsonInter::add(answer, "current_object", current);
    JsonInter::add(answer, "excluded_objects", json_object_get(excluded));
    if (objects) {
        int total = json_object_array_length(objects);
        JsonInter::add(answer, "total_num", total);
        json_object *list = json_object_new_array();
        JsonInter::add(answer, "objects", list);
        logcImpl(1, "Method/getmethod.cpp:387", "total_num = %d,cur = %d", total, number);
        for (int i = number - 1; i < total; i++) {
            size_t length = 0;
            json_object_to_json_string_length(answer, JSON_C_TO_STRING_PLAIN, &length);
            json_object *object = json_object_array_get_idx(objects, i);
            size_t objectLength = 0;
            json_object_to_json_string_length(object, JSON_C_TO_STRING_PLAIN, &objectLength);
            logcImpl(1, "Method/getmethod.cpp:395", "curLen = %d,index = %d,objSize = %d", length, i, objectLength);
            if (length + objectLength < (size_t)maxLength) {
                json_object_array_add(list, json_object_get(object));
            } else {
                break;
            }
        }
    }
    std::string result = json_object_to_json_string(answer);
    json_object_put(root);
    json_object_put(answer);
    return result;
}

void UpdatePrintObjects()
{
    if (objectsShm.status != 1) {
        objectsShm = SystemCmdShmOpen("/print_object_sem", "/print_object_shm", 0, 0);
    }
    char text[OBJECTS_SIZE] = {0};
    SystemCmdShmRead(&objectsShm, text, sizeof(text));
    json_object *root = json_tokener_parse(text);
    if (root == NULL) {
        return;
    }
    std::string current = JsonInter::getstring(root, "current_object");
    crealitycloud_updateattr(ATTR_STATE, "current_object", &current);
    json_object *excluded = JsonInter::getarray(root, "excluded_objects");
    if (excluded) {
        std::string names = json_object_to_json_string(excluded);
        crealitycloud_updateattr(ATTR_STATE, "excluded_objects", &names);
    }
    json_object_put(root);
}

static int ReportPrintObjects(int id, int number)
{
    if (objectsShm.status != 1) {
        objectsShm = SystemCmdShmOpen("/print_object_sem", "/print_object_shm", 0, 0);
    }
    size_t maxLength = 4608;
    char text[OBJECTS_SIZE] = {0};
    SystemCmdShmRead(&objectsShm, text, sizeof(text));
    std::string objects = text;
    if (number == 1 && maxLength > objects.size()) {
        crealitycloud_responsecmd(id, objects);
    } else {
        std::string packed = PackPrintObjects(objects, number, maxLength);
        crealitycloud_responsecmd(id, packed);
    }
    return 0;
}

void GetMethod_Init()
{
    crealitycloud_registorcmd(
        CMD_GET, "allPrintTime",
        [](int id, json_object *json, void *) {
            int wanted = JsonInter::getint(json, "allPrintTime", 0);
            if (wanted == 1) {
                ReportTotalPrintTime(id);
            }
            return 0;
        },
        NULL);
    crealitycloud_registorcmd(
        CMD_GET, "pFileList",
        [](int id, json_object *json, void *) {
            int page = JsonInter::getint(json, "pFileList", 0);
            int filesPerPage = JsonInter::getint(json, "onePageNum", 0);
            if (page) {
                ReportFiles(id, page - 1, 0, filesPerPage);
            }
            return 0;
        },
        NULL);
    crealitycloud_registorcmd(
        CMD_GET, "uFileList",
        [](int id, json_object *json, void *) {
            int page = JsonInter::getint(json, "uFileList", 0);
            int filesPerPage = JsonInter::getint(json, "onePageNum", 0);
            if (page) {
                ReportFiles(id, page - 1, 1, filesPerPage);
            }
            return 0;
        },
        NULL);
    crealitycloud_registorcmd(
        CMD_GET, "getVideoFiles",
        [](int id, json_object *json, void *) {
            int wanted = JsonInter::getint(json, "getVideoFiles", -1);
            if (wanted != -1) {
                ReportVideoFilesInfo(id, 0);
            }
            return 0;
        },
        NULL);
    crealitycloud_registorcmd(
        CMD_GET, "getElapseInfor",
        [](int id, json_object *json, void *) {
            int page = JsonInter::getint(json, "pageNo", -1);
            if (page != -1) {
                ReportVideoFilesInfo(id, page);
            }
            return 0;
        },
        NULL);
    crealitycloud_registorcmd(
        CMD_GET, "pageNo",
        [](int id, json_object *json, void *) {
            int page = JsonInter::getint(json, "pageNo", -1);
            int wanted = JsonInter::getint(json, "getElapseInfor", -1);
            if (page != -1 && wanted != -1) {
                ReportVideoFilesInfo(id, page);
            }
            return 0;
        },
        NULL);
    crealitycloud_registorcmd(
        CMD_GET, "spaceInfo",
        [](int id, json_object *json, void *) {
            int wanted = JsonInter::getint(json, "spaceInfo", 0);
            logcImpl(0, "Method/getmethod.cpp:492", "property id: spaceInfo, value: %d\n", wanted);
            if (wanted == 1) {
                ReportSpaceInfo(id);
            }
            return 0;
        },
        NULL);
    crealitycloud_registorcmd(CMD_GET, "getRecDetail", [](int, json_object *, void *) { return 0; }, NULL);
    crealitycloud_registorcmd(CMD_GET, "getRecOutline", [](int, json_object *, void *) { return 0; }, NULL);
    crealitycloud_registorcmd(
        CMD_GET, "printObjects",
        [](int id, json_object *json, void *) {
            int number = JsonInter::getint(json, "printObjects", 0);
            if (number) {
                ReportPrintObjects(id, number);
            }
            return 0;
        },
        NULL);
    crealitycloud_registorcmd(CMD_GET, "cfsList", get_cfsList, NULL);
    crealitycloud_registorcmd(CMD_GET, "cfsInfo", get_cfsInfo, NULL);
    crealitycloud_registorcmd(CMD_GET, "queryParseGCode", get_queryParseGCode, NULL);
    crealitycloud_registorcmd(CMD_GET, "cId", get_cfsDetail, NULL);
    crealitycloud_registorattr(ATTR_STATE, "current_object", "", 3);
    crealitycloud_registorattr(ATTR_STATE, "excluded_objects", "", 3);
}

void ReleasePrintObjects()
{
    SystemCmdShmRelease(&objectsShm);
}
