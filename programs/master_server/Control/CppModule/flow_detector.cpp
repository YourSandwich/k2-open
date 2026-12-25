/* Stock never calls this file: only LaserFlowDetector uses it, and no code makes one. The base of a flow detector;
 * AppFuncModule.c does the same work in C, and that runs. master-server 1.1.8.0's Control/CppModule/flow_detector.cpp,
 * 1:1 reference. GPLv3. */
#include "flow_detector.hpp"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sys/ipc.h>
#include <unistd.h>

#include <json-c/json.h>

extern "C" {
#include "Controller.h"
#include "FileManager.h"
#include "MsgFrame.h"
#include "PrintControl.h"
#include "SystemCmd.h"
}
#include "logc.h"
#include "sscanf_c99.hpp"

#define APP_FUNC_SYNC_MTYPE 5001

FlowDetector::FlowDetector()
{
}

FlowDetector::~FlowDetector()
{
}

CmdSyncRecv_t FlowDetector::syncRecv()
{
    CmdSyncRecv_t msg = {};
    if (ControllerSyncRecv(&msg, APP_FUNC_SYNC_MTYPE, IPC_NOWAIT) <= 0) {
        __builtin_memset(&msg, 0, sizeof(msg));
    }
    if (msg.mtype != 0) {
        logcImpl(1, "Control/CppModule/flow_detector.cpp:35", "CmdSyncRecv_t; mtype = %d, buf = %s", msg.mtype,
                 msg.buf);
    }
    return msg;
}

int FlowDetector::syncWait()
{
    while (true) {
        CmdSyncRecv_t reply = syncRecv();
        if (reply.mtype != 0) {
            return 0;
        }
        usleep(10000);
    }
    return 0;
}

void FlowDetector::syncFlush()
{
    CmdSyncRecv_t msg = {};
    while (true) {
        if (ControllerSyncRecv(&msg, APP_FUNC_SYNC_MTYPE, IPC_NOWAIT) <= 0) {
            break;
        }
        __builtin_memset(&msg, 0, sizeof(msg));
    }
}

void FlowDetector::gcodeScript(const std::string &script)
{
    json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(script.c_str()));
    /* PrintControl.h takes char *; the call only copies it. */
    PrintControlQueueRequest(const_cast<char *>("gcode/script"), params, APP_FUNC_SYNC_MTYPE, MSG_ORIGIN_CONTROLLER);
}

void FlowDetector::trimLineEnd(char *line)
{
    char *crlf = strstr(line, "\r\n");
    char *lf = strstr(line, "\n");
    char *cr = strstr(line, "\r");
    if (crlf != NULL) {
        *crlf = 0;
    } else if (lf != NULL) {
        *lf = 0;
    } else if (cr != NULL) {
        *cr = 0;
    }
}

int FlowDetector::readFlowDetectInfo(FILE *file, FlowDetectInfo *info)
{
    char line[1024] = {0};
    fseek(file, 0, SEEK_SET);
    while (true) {
        if (fgets(line, 1024, file) == NULL && feof(file) == 0) {
            __builtin_memset(line, 0, sizeof(line));
            continue;
        }
        if (feof(file) != 0) {
            return -1;
        }
        if (strstr(line, "; Flow Detection Start x = ") != NULL) {
            trimLineEnd(line);
            info->startX = (float)atoi(&line[27]);
        }
        if (strstr(line, "; Flow Detection Start y = ") != NULL) {
            trimLineEnd(line);
            info->startY = (float)atoi(&line[27]);
        }
        if (strstr(line, "; Flow Detection End x = ") != NULL) {
            trimLineEnd(line);
            info->endX = (float)atoi(&line[25]);
        }
        if (strstr(line, "; Flow Detection End y = ") != NULL) {
            trimLineEnd(line);
            info->endY = (float)atoi(&line[25]);
        }
        if (strstr(line, "; Flow Detection interval = ") != NULL) {
            trimLineEnd(line);
            if (SscanfC99(line, "; Flow Detection interval =  %lf", &info->interval) == 1) {
                logcImpl(1, "Control/CppModule/flow_detector.cpp:129", "; Flow Detection interval = %lf\n",
                         info->interval);
            }
        }
        if (strstr(line, "; Flow Detection PointCount = ") != NULL) {
            trimLineEnd(line);
            info->pointCount = atoi(&line[30]);
        }
        if (strstr(line, "; Flow Detection Photo Start y = ") != NULL) {
            trimLineEnd(line);
            info->photoStartY = (float)atoi(&line[33]);
        }
        if (strstr(line, "; Flow Detection Photo Start x = ") != NULL) {
            trimLineEnd(line);
            info->photoStartX = (float)atoi(&line[33]);
        }
        if (strstr(line, "; Flow Detection xinterval = ") != NULL) {
            trimLineEnd(line);
            info->xInterval = (float)atoi(&line[29]);
        }
        if (strstr(line, "; Flow Detection yinterval = ") != NULL) {
            trimLineEnd(line);
            info->yInterval = (float)atoi(&line[29]);
        }
        __builtin_memset(line, 0, sizeof(line));
    }
    return 0;
}

ConfigAnlLaserOffset FlowDetector::readLaserOffset()
{
    ConfigAnlLaserOffset offset = {};
    json_object *saved = json_object_from_file(FileManagerGetLaserOffsetInfoPath());
    if (saved != NULL || json_object_is_type(saved, json_type_object)) {
        json_object *laserOffsetX = json_object_object_get(saved, "laser_offset_x");
        json_object *laserOffsetY = json_object_object_get(saved, "laser_offset_y");
        json_object *laserOffsetZ = json_object_object_get(saved, "laser_offset_z");
        if (laserOffsetX != NULL && json_object_is_type(laserOffsetX, json_type_double) && laserOffsetY != NULL &&
            json_object_is_type(laserOffsetY, json_type_double) && laserOffsetZ != NULL &&
            json_object_is_type(laserOffsetZ, json_type_double)) {
            offset.x = (float)json_object_get_double(laserOffsetX);
            offset.y = (float)json_object_get_double(laserOffsetY);
            offset.z = (float)json_object_get_double(laserOffsetZ);
            logcImpl(1, "Control/CppModule/flow_detector.cpp:183", "get laser offset; x = %f, y = %f, z = %f", offset.x,
                     offset.y, offset.z);
            if (saved != NULL) {
                json_object_put(saved);
            }
            return offset;
        }
    }
    if (saved != NULL) {
        json_object_put(saved);
    }
    json_object *defaults = json_object_from_file(FileManagerGetDeviceStructureConfigPath());
    if (defaults != NULL || json_object_is_type(defaults, json_type_object)) {
        json_object *laserOffset = json_object_object_get(defaults, "laser_offset");
        if (laserOffset != NULL || json_object_is_type(laserOffset, json_type_object)) {
            json_object *laserXOffset = json_object_object_get(laserOffset, "laser_x_offset");
            json_object *laserYOffset = json_object_object_get(laserOffset, "laser_y_offset");
            json_object *laserZOffset = json_object_object_get(laserOffset, "laser_z_offset");
            if (laserXOffset != NULL && json_object_is_type(laserXOffset, json_type_double) && laserYOffset != NULL &&
                json_object_is_type(laserYOffset, json_type_double) && laserZOffset != NULL &&
                json_object_is_type(laserZOffset, json_type_double)) {
                offset.x = (float)json_object_get_double(laserXOffset);
                offset.y = (float)json_object_get_double(laserYOffset);
                offset.z = (float)json_object_get_double(laserZOffset);
                logcImpl(1, "Control/CppModule/flow_detector.cpp:212",
                         "get default laser offset; x = %f, y = %f, z = %f", offset.x, offset.y, offset.z);
                json_object_put(defaults);
                return offset;
            }
        }
    }
    if (defaults != NULL) {
        json_object_put(defaults);
    }
    logcImpl(2, "Control/CppModule/flow_detector.cpp:222", "get laser offset info obj fail\n");
    offset = *ConfigAnlGetLaserOffset();
    return offset;
}

void FlowDetector::detectMoveXy(float x, float y, float speed)
{
    logcImpl(1, "Control/CppModule/flow_detector.cpp:229", "detect move x = %f, y = %f\n", x, y);
    char gcode[256] = {0};
    snprintf(gcode, sizeof(gcode), "G0 X%0.2f Y%0.2f F%0.2f\nM400", x, y, speed);
    gcodeScript(gcode);
}

void FlowDetector::detectMoveZ(float z, float speed)
{
    logcImpl(1, "Control/CppModule/flow_detector.cpp:243", "detect move z = %f\n", z);
    char gcode[256] = {0};
    snprintf(gcode, sizeof(gcode), "G0 Z%0.2f F%0.2f\nM400", z, speed);
    gcodeScript(gcode);
}

int FlowDetector::sendDrawFlowLineGcode(FILE *file)
{
    if (getFlowLineGcodeFromFile(file) != 0) {
        logcImpl(2, "Control/CppModule/flow_detector.cpp:253", "gcode file invalid\n");
        return -1;
    }
    return 0;
}

int FlowDetector::getFlowLineGcodeFromFile(FILE *file)
{
    char line[1024] = {0};
    int size = 0;
    if (fseek(file, 0, SEEK_END) != 0) {
        logcImpl(2, "Control/CppModule/flow_detector.cpp:267", "fseek failed !!\n");
        return -1;
    }
    size = ftell(file);
    if (size == -1) {
        logcImpl(2, "Control/CppModule/flow_detector.cpp:274", "ftell failed!!\n");
        return -1;
    }
    rewind(file);
    char text[size];
    if (size > 0) {
        __builtin_memset(text, 0, sizeof(text));
    } else {
        return -1;
    }
    while (true) {
        if (fgets(line, 1024, file) == NULL && feof(file) == 0) {
            __builtin_memset(line, 0, sizeof(line));
            continue;
        }
        if (feof(file) != 0) {
            break;
        }
        if (line[0] == ';' || line[0] == '\r' || line[0] == '\n') {
            __builtin_memset(line, 0, sizeof(line));
            continue;
        }
        strcat(text, line);
        __builtin_memset(line, 0, sizeof(line));
    }
    gcodeScript(text);
    logcImpl(1, "Control/CppModule/flow_detector.cpp:327", "GetFlowLineGcodeFromFile app_fun_module_run_ = %d",
             app_fun_module_run_);
    while (app_fun_module_run_) {
        CmdSyncRecv_t reply = syncRecv();
        if (reply.mtype != 0) {
            if (replyHasError(reply.buf)) {
                logcImpl(1, "Control/CppModule/flow_detector.cpp:335", "GetFlowLineGcodeFromFile abnormal");
                return -1;
            }
            break;
        }
        usleep(10000);
    }
    logcImpl(1, "Control/CppModule/flow_detector.cpp:342", "GetFlowLineGcodeFromFile app_fun_module_run_ end");
    return 0;
}

bool FlowDetector::replyHasError(const char *reply)
{
    bool hasError = false;
    json_object *root = json_tokener_parse(reply);
    if (root == NULL) {
        logcImpl(2, "Control/CppModule/flow_detector.cpp:352", "gcode cmd execute result to json fail\n");
    } else {
        json_object *error = SystemCmdJsonGet(root, "error", json_type_object);
        if (error != NULL) {
            hasError = true;
        }
        json_object_put(root);
    }
    return hasError;
}
