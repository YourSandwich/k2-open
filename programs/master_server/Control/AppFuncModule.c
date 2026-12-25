/* The gcode list runner, which loads and unloads filament, and the jobs of the laser and the nozzle camera: flow and
 * pressure advance calibration, laser calibration, bed scan, first layer check. master-server 1.1.8.0's
 * Control/AppFuncModule.c (0xb5bc0-0xdc028), 1:1 reference in stock's function order. GPLv3. */
#include "AppFuncModule.h"

#include <errno.h>
#include <json-c/json.h>
#include <malloc.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#include "AiDetectModule.h"
#include "AiMode.h"
#include "AppModeSdPrint.h"
#include "AppPrint.h"
#include "ConfigAnl.h"
#include "Controller.h"
#include "FileManager.h"
#include "MsgSend.h"
#include "PrintControl.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "SocketKlipper.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "TimeUtils.h"
#include "logc.h"
#include "ring.h"
#include "std_event_signal.h"
#include "std_thread_pool_task.h"
#include "../Base/PluginGcode/gcode_point.h"

#define APP_FUNC_SYNC_MTYPE 5001

/* Declared here: with _GNU_SOURCE, sscanf would be another symbol than stock calls. */
int pthread_setname_np(pthread_t thread, const char *name);

/* Waits for klippy's answer to the last command, or until the module is told to stop. */
#define APP_FUNC_WAIT_REPLY(us)                                                                                        \
    while (appFuncBusy != 0) {                                                                                         \
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();                                                                 \
        if (reply.mtype != 0) {                                                                                        \
            break;                                                                                                     \
        }                                                                                                              \
        usleep(us);                                                                                                    \
    }

typedef struct FlowDetectInfo {
    float startX;
    float startY;
    float endX;
    float endY;
    double interval;
    int hole18;
    int hole1c;
    int pointCount;
    float photoStartX;
    float photoStartY;
    float xInterval;
    float yInterval;
    int hole34;
} FlowDetectInfo;

typedef struct FlowNode {
    int label;
    float score;
    int index;
    float pressureAdvance;
} FlowNode;

typedef struct LaserXy {
    float x;
    float y;
} LaserXy;

typedef struct LaserConfidence {
    float confidence;
    float x;
    float y;
    float z;
} LaserConfidence;

typedef struct ScanXy {
    double x;
    double y;
} ScanXy;

typedef struct ScanInfo {
    float startX;
    float startY;
    float endY;
} ScanInfo;

typedef struct LaserTestInfo {
    float startX;
    float startY;
    float lenX;
    float lenY;
} LaserTestInfo;

typedef struct FlowImage {
    int index;
    float confidence;
    float x;
    float y;
    float w;
    float h;
    float value;
} FlowImage;

typedef struct GcodeMacro {
    struct json_object *gcodes;
    GcodeMacroCallback callback;
    struct ring_link list;
} GcodeMacro;
static bool appFuncBusy;
static bool gcodeMacroRunning;
static bool laserTestRunning;
static bool aiTestRunning;
static bool appFuncCancel;
static bool subCameraAbnormal;
static struct ring_link gcodeMacroList;
static pthread_rwlock_t gcodeMacroLock;
/* The pressure advance of each printed line: six blocks of six. */
static float flowPressureAdvances[6][6] = {
    {0.030f, 0.028f, 0.026f, 0.024f, 0.022f, 0.020f}, {0.042f, 0.040f, 0.038f, 0.036f, 0.034f, 0.032f},
    {0.054f, 0.052f, 0.050f, 0.048f, 0.046f, 0.044f}, {0.066f, 0.064f, 0.062f, 0.060f, 0.058f, 0.056f},
    {0.078f, 0.076f, 0.074f, 0.072f, 0.070f, 0.068f}, {0.090f, 0.088f, 0.086f, 0.084f, 0.082f, 0.080f},
};
static pthread_t laserTestThread = (pthread_t)-1;
static pthread_t aiTestThread = (pthread_t)-1;
static pthread_t gcodeMacroThread = (pthread_t)-1;

bool AppFuncModuleGetCancel(void)
{
    return appFuncCancel;
}

void AppFuncModuleSetCancel(bool cancel)
{
    appFuncCancel = cancel;
}

void AppFuncModuleSetMacroRunning(bool running)
{
    gcodeMacroRunning = running;
}

long long AppFuncModuleNowMs(void)
{
    struct timespec now = SystemCmdGetClock();
    long long ret = now.tv_sec * 1000 + now.tv_nsec / 1000000;
    return ret;
}

static void SaveFlowDetectPointCloudData(struct json_object *points)
{
    logcImpl(1, "Control/AppFuncModule.c:138", "saveFlowDetectPointCloudData\n");
    if (access("/tmp/pointCloud", F_OK) != 0) {
        char cmd[128] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", "/tmp/pointCloud");
        char output[512] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppFuncModule.c:148", "system fail! res = %s\n", output);
        }
    }
    char path[128] = {0};
    struct timeval now;
    gettimeofday(&now, NULL);
    time_t seconds = now.tv_sec;
    struct tm *local = localtime(&seconds);
    char stamp[80] = {0};
    int ms = now.tv_usec / 1000;
    strftime(stamp, 80, "%Y-%m-%d %H:%M:%S", local);
    snprintf(path, sizeof(path), "%s/%s.%03d.txt", "/tmp/pointCloud", stamp, ms);
    json_object_to_file_ext(path, points, 0);
}

static CmdSyncRecv_t AppFuncModuleSyncRecv(void)
{
    CmdSyncRecv_t msg = {0};
    if (ControllerSyncRecv(&msg, 5001, IPC_NOWAIT) <= 0) {
        __builtin_memset(&msg, 0, sizeof(msg));
    }
    if (msg.mtype != 0) {
        logcImpl(1, "Control/AppFuncModule.c:177", "CmdSyncRecv_t; mtype = %d, buf = %s", msg.mtype, msg.buf);
    }
    return msg;
}

static int AppFuncModuleSyncWait(void)
{
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            return 0;
        }
        usleep(10000);
    }
    return 0;
}

static void AppFuncModuleSyncFlush(void)
{
    CmdSyncRecv_t msg = {0};
    while (1) {
        if (ControllerSyncRecv(&msg, 5001, IPC_NOWAIT) <= 0) {
            break;
        }
        __builtin_memset(&msg, 0, sizeof(msg));
    }
}

static void AppFuncModuleGcodeScript(const char *script)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "script", json_object_new_string(script));
    PrintControlQueueRequest("gcode/script", params, 5001, MSG_ORIGIN_CONTROLLER);
}

static int AppFuncModuleConnectAiServer(void)
{
    unlink(FileManagerGetTmpAiClentUdsPath());
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        logcImpl(2, "Control/AppFuncModule.c:231", "create ai server socket fail\n");
        return -1;
    }
    struct sockaddr_un client;
    client.sun_family = AF_UNIX;
    strcpy(client.sun_path, FileManagerGetTmpAiClentUdsPath());
    if (bind(fd, (struct sockaddr *)&client, sizeof(client)) == -1) {
        logcImpl(2, "Control/AppFuncModule.c:240", "bind ai server socket fail,error: %s(errno: %d)\n", strerror(errno),
                 errno);
        return -1;
    }
    struct sockaddr_un server;
    server.sun_family = AF_UNIX;
    strcpy(server.sun_path, FileManagerGetTmpAiServerUdsPath());
    if (connect(fd, (struct sockaddr *)&server, sizeof(server)) == -1) {
        logcImpl(2, "Control/AppFuncModule.c:249", "connect ai server socket fail ,error: %s(errno: %d)\n",
                 strerror(errno), errno);
        return -1;
    }
    return fd;
}

static int AiServerSend(int fd, struct json_object *request)
{
    const char *text = json_object_to_json_string(request);
    ssize_t ret = send(fd, text, strlen(text), 0);
    char end[10] = {0};
    end[0] = 3;
    ret = send(fd, end, 1, 0);
    return ret;
}

static int AiServerRecv(int fd, char *buf, int size, int timeoutMs)
{
    int got = 0;
    while (1) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(fd, &readable);
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = timeoutMs * 1000;
        int ready = select(fd + 1, &readable, NULL, NULL, &timeout);
        if (ready != 0) {
            got += read(fd, &buf[got], size - got);
            if (buf[got - 1] == 3) {
                return got;
            }
            if (got >= size) {
                return -2;
            }
        } else {
            return -1;
        }
    }
}

static int AiServerOpenFlow(int fd)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("open_flow"));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:317", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:326", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:336", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:338", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:346", "set open flow res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:352", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:354", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:356", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerCloseFlow(int fd)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("close_flow"));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:373", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:382", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:392", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:394", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:402", "set close flow res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:408", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:410", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:412", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerGetPointCloud(int fd, char *points, int timeoutMs)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_point_cloud"));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:430", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[102400] = {0};
    if (AiServerRecv(fd, reply, 102400, timeoutMs) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:439", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:449", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:451", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:460", "get point cloud res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    struct json_object *pointCloud = json_object_object_get(result, "point_cloud");
                    if (pointCloud != NULL && json_object_is_type(pointCloud, json_type_array)) {
                        strcat(points, json_object_to_json_string(pointCloud));
                        json_object_put(root);
                        return 0;
                    }
                    logcImpl(2, "Control/AppFuncModule.c:468", "get result json fail\n");
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:471", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:473", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:475", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

int AiServerGetFlowDetection(int fd, float *width, float *width2, float *width3)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_flow_detection"));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:493", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[102400] = {0};
    if (AiServerRecv(fd, reply, 102400, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:502", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:512", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:514", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:524", "get flow result code = %d", res);
                if (res == 0) {
                    struct json_object *pointCloud = json_object_object_get(result, "point_cloud");
                    if (pointCloud != NULL && json_object_is_type(pointCloud, json_type_array)) {
                        SaveFlowDetectPointCloudData(pointCloud);
                    }
                    struct json_object *node1Width = json_object_object_get(result, "node1_width");
                    struct json_object *node2Width = json_object_object_get(result, "node2_width");
                    struct json_object *node3Width = json_object_object_get(result, "node3_width");
                    if (node1Width != NULL && json_object_is_type(node1Width, json_type_double) && node2Width != NULL &&
                        json_object_is_type(node2Width, json_type_double) && node3Width != NULL &&
                        json_object_is_type(node3Width, json_type_double)) {
                        *width = (float)json_object_get_double(node1Width);
                        *width2 = (float)json_object_get_double(node2Width);
                        *width3 = (float)json_object_get_double(node3Width);
                    }
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:548", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:550", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:552", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

int AiServerGetFirstFloorDetect(int fd, struct json_object *layer, char *layer3, struct json_object *layer2)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_first_floor_detect"));
    json_object_object_add(params, "layer1", layer);
    json_object_object_add(params, "layer2", layer2);
    json_object_object_add(params, "layer3", json_object_new_string(layer3));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:575", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 3000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:584", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:587", "aiRecv=%s\n", reply);
    int ret = -1;
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:595", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:597", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:607", "get first layer res = %d\n", res);
                if (res == 0) {
                    struct json_object *resultObj = json_object_object_get(result, "result");
                    if (resultObj != NULL && json_object_is_type(resultObj, json_type_int)) {
                        ret = json_object_get_int(resultObj);
                    }
                    json_object_put(root);
                    return ret;
                }
                logcImpl(2, "Control/AppFuncModule.c:616", "code =%d\n", res);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:618", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:620", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:622", "get result json fail\n");
    }
    json_object_put(root);
    return ret;
}

static int AiServerGetFirstFloorDetectNew(int fd, char *scan1Path, char *scan2Path, char *gcodePath, int *level)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_first_floor_detect_new"));
    json_object_object_add(params, "scan1_path", json_object_new_string(scan1Path));
    json_object_object_add(params, "scan2_path", json_object_new_string(scan2Path));
    json_object_object_add(params, "gcode_path", json_object_new_string(gcodePath));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:646", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 600000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:655", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:665", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:667", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:677", "get first layer res = %d\n", res);
                if (res == 0) {
                    struct json_object *resultObj = json_object_object_get(result, "result");
                    if (resultObj != NULL && json_object_is_type(resultObj, json_type_int)) {
                        *level = json_object_get_int(resultObj);
                        json_object_put(root);
                        return 0;
                    }
                } else {
                    logcImpl(2, "Control/AppFuncModule.c:686", "code =%d\n", res);
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:688", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:690", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:692", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

int AiServerGetSelectLine(int fd, unsigned int count, float *line, float *line2, float *line3, char *bestLine)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_select_line"));
    struct json_object *line1Array = json_object_new_array();
    struct json_object *line2Array = json_object_new_array();
    struct json_object *line3Array = json_object_new_array();
    for (int i = 0; count > (size_t)i; i++) {
        json_object_array_add(line1Array, json_object_new_double(line[i]));
        json_object_array_add(line2Array, json_object_new_double(line2[i]));
        json_object_array_add(line3Array, json_object_new_double(line3[i]));
    }
    json_object_object_add(params, "line1", line1Array);
    json_object_object_add(params, "line2", line2Array);
    json_object_object_add(params, "line3", line3Array);
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:726", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:735", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:745", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:747", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:757", "get level value res = %d", res);
                if (res == 0) {
                    struct json_object *bestLineObj = json_object_object_get(result, "best_line");
                    if (bestLineObj != NULL && json_object_is_type(bestLineObj, json_type_string)) {
                        const char *text = json_object_get_string(bestLineObj);
                        snprintf(bestLine, 64, "%s", text);
                    }
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:771", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:773", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:775", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerGetFlowDetectionNew(int fd, char *flowTablePath, char *flowLinePath, double *bestLine)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_flow_detection_new"));
    json_object_object_add(params, "flow_table_path", json_object_new_string(flowTablePath));
    json_object_object_add(params, "flow_line_path", json_object_new_string(flowLinePath));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:791", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 40000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:800", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:810", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:812", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:822", "get flow detect new res = %d", res);
                if (res == 0) {
                    struct json_object *bestLineObj = json_object_object_get(result, "best_line");
                    if (bestLineObj != NULL && json_object_is_type(bestLineObj, json_type_string)) {
                        const char *text = json_object_get_string(bestLineObj);
                        char *end;
                        *bestLine = strtod(text, &end);
                        if (*end != 0) {
                            logcImpl(2, "Control/AppFuncModule.c:833", "Conversion error, invalid number: %s\n", text);
                            json_object_put(root);
                            return -1;
                        }
                    }
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:843", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:845", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:847", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

int AiServerGetLaserAutoTestResult(int fd, char *scan1Path, char *scan2Path, int *testResult)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_laser_auto_test_result"));
    json_object_object_add(params, "scan1_path", json_object_new_string(scan1Path));
    json_object_object_add(params, "scan2_path", json_object_new_string(scan2Path));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:869", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 40000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:878", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:888", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:890", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:900", "get laser auto test respone code = %d", res);
                if (res == 0) {
                    struct json_object *resultObj = json_object_object_get(result, "result");
                    if (resultObj != NULL && json_object_is_type(resultObj, json_type_int)) {
                        *testResult = json_object_get_int(resultObj);
                    }
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:914", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:916", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:918", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerSetLaserExposure(int fd, int exposure)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("set_laser_exposure"));
    json_object_object_add(params, "exposure", json_object_new_int(exposure));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:934", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:943", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:953", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:955", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:963", "set exposure res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:969", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:971", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:973", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

int AiServerGetLaserExposure(int fd, int *exposure)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_laser_exposure"));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:988", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:997", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1007", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1009", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int) && json_object_get_int(code) == 0) {
                struct json_object *exposureObj = json_object_object_get(result, "exposure");
                if (exposureObj != NULL && json_object_is_type(exposureObj, json_type_int)) {
                    *exposure = json_object_get_int(exposureObj);
                    logcImpl(1, "Control/AppFuncModule.c:1021", "get laser exposure = %d", exposure);
                } else {
                    logcImpl(2, "Control/AppFuncModule.c:1023", "get exposure json fail\n");
                }
                json_object_put(root);
                return 0;
            }
            logcImpl(2, "Control/AppFuncModule.c:1028", "get result json fail\n");
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1030", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1032", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerSetLaserGain(int fd, int gain)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("set_laser_gain"));
    json_object_object_add(params, "gain", json_object_new_int(gain));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1048", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1057", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1067", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1069", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:1077", "set gain res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:1083", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1085", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1087", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

int AiServerGetLaserGain(int fd, int *gain)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_laser_gain"));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1102", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1111", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1121", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1123", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int) && json_object_get_int(code) == 0) {
                struct json_object *gainObj = json_object_object_get(result, "gain");
                if (gainObj != NULL && json_object_is_type(gainObj, json_type_int)) {
                    *gain = json_object_get_int(gainObj);
                    logcImpl(1, "Control/AppFuncModule.c:1135", "get laser gain = %d", gain);
                } else {
                    logcImpl(2, "Control/AppFuncModule.c:1137", "get gain json fail\n");
                }
                json_object_put(root);
                return 0;
            }
            logcImpl(2, "Control/AppFuncModule.c:1142", "get result json fail\n");
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1144", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1146", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerGetLaserVersion(int fd, char *version)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_laser_version"));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1161", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 3000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1170", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1180", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1182", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int) && json_object_get_int(code) == 0) {
                struct json_object *versionObj = json_object_object_get(result, "version");
                if (versionObj != NULL && json_object_is_type(versionObj, json_type_string)) {
                    const char *text = json_object_get_string(versionObj);
                    if (text != NULL) {
                        memcpy(version, text, strlen(text));
                        logcImpl(1, "Control/AppFuncModule.c:1196", "get laser version = %s\n", text);
                    } else {
                        logcImpl(2, "Control/AppFuncModule.c:1198", "get laser version fail !!!");
                    }
                } else {
                    logcImpl(2, "Control/AppFuncModule.c:1201", "get version json fail\n");
                }
                json_object_put(root);
                return 0;
            }
            logcImpl(2, "Control/AppFuncModule.c:1206", "get result json fail\n");
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1208", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1210", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerSetLaserCoor(int fd, int coor)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("set_laser_coor"));
    json_object_object_add(params, "coor", json_object_new_int(coor));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1226", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1235", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1245", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1247", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:1255", "set coor res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:1261", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1263", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1265", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerSetTakeOverModel(int fd, int model)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("set_take_over_model"));
    json_object_object_add(params, "takeOverModel", json_object_new_int(model));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1282", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1291", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1301", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1303", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:1311", "set take over res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:1317", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1319", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1321", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerSwitchLaser(int fd, char on)
{
    struct json_object *params = json_object_new_object();
    if (on != 0) {
        json_object_object_add(params, "control", json_object_new_string("set_laser_open"));
    } else {
        json_object_object_add(params, "control", json_object_new_string("set_laser_close"));
    }
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1343", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[128] = {0};
    if (AiServerRecv(fd, reply, 128, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1352", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1362", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1364", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                if (on != 0) {
                    logcImpl(1, "Control/AppFuncModule.c:1374", "set laser open res = %d", json_object_get_int(code));
                } else {
                    logcImpl(1, "Control/AppFuncModule.c:1376", "get laser close res = %d", json_object_get_int(code));
                }
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:1383", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1385", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1387", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerSwitchFillLight(int fd, char on)
{
    struct json_object *params = json_object_new_object();
    if (on != 0) {
        json_object_object_add(params, "control", json_object_new_string("set_fill_light_open"));
    } else {
        json_object_object_add(params, "control", json_object_new_string("set_fill_light_close"));
    }
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1413", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[128] = {0};
    if (AiServerRecv(fd, reply, 128, 2000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1422", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1432", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1434", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                if (on != 0) {
                    logcImpl(1, "Control/AppFuncModule.c:1444", "set laser open light res = %d",
                             json_object_get_int(code));
                } else {
                    logcImpl(1, "Control/AppFuncModule.c:1446", "set laser close light res = %d",
                             json_object_get_int(code));
                }
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:1453", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1455", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1457", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerCreateIrImage(int fd, int type, int resolution, int *fileSize)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("create_ir_image"));
    json_object_object_add(params, "type", json_object_new_int(type));
    json_object_object_add(params, "resolution", json_object_new_int(resolution));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1476", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 15000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1485", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1495", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1497", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:1505", "capture ir image res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    struct json_object *fileSizeObj = json_object_object_get(result, "file_size");
                    int size = json_object_get_int(fileSizeObj);
                    logcImpl(1, "Control/AppFuncModule.c:1509", "IR image file_size=%d", size);
                    *fileSize = size;
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:1515", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1517", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1519", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerGetIrImage(int fd, char *path, int size)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_an_ir_image"));
    json_object_object_add(params, "file_path", json_object_new_string(path));
    json_object_object_add(params, "file_size", json_object_new_int(size));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1539", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[256] = {0};
    if (AiServerRecv(fd, reply, 256, 15000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1548", "recv json from ai server fail\n");
        return -1;
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1558", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1560", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:1568", "get ir image res = %d", json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    logcImpl(1, "Control/AppFuncModule.c:1570", "get image success :%s\n", path);
                    json_object_put(root);
                    return 0;
                }
                json_object_put(root);
                logcImpl(1, "Control/AppFuncModule.c:1577", "get image fail\n");
                return -1;
            }
            logcImpl(2, "Control/AppFuncModule.c:1581", "get result json fail\n");
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1583", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1585", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int GetGcodeLine(FILE *file, char *line)
{
    char text[1024] = {0};
    while (1) {
        if (fgets(text, 1024, file) == NULL && feof(file) == 0) {
            __builtin_memset(text, 0, sizeof(text));
            continue;
        }
        if (feof(file) != 0) {
            return -1;
        }
        if (text[0] == ';' || text[0] == '\r' || text[0] == '\n') {
            __builtin_memset(text, 0, sizeof(text));
            continue;
        }
        char *comment = strchr(text, ';');
        if (comment != NULL) {
            *comment = 0;
        } else {
            char *crlf = strstr(text, "\r\n");
            char *lf = strchr(text, '\n');
            char *cr = strchr(text, '\r');
            if (crlf != NULL) {
                *crlf = 0;
            } else if (lf != NULL) {
                *lf = 0;
            } else if (cr != NULL) {
                *cr = 0;
            }
        }
        strcat(line, text);
        return 0;
    }
    return 0;
}

static int GetFlowLineGcodeFromFile(FILE *file)
{
    char line[1024] = {0};
    int size = 0;
    if (fseek(file, 0, SEEK_END) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:1653", "fseek failed !!\n");
        return -1;
    }
    size = ftell(file);
    if (size == -1) {
        logcImpl(2, "Control/AppFuncModule.c:1659", "ftell failed!!\n");
        return -1;
    }
    rewind(file);
    char text[size];
    if (size > 0) {
        __builtin_memset(text, 0, sizeof(text));
    } else {
        return -1;
    }
    while (1) {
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
    AppFuncModuleGcodeScript(text);
    logcImpl(1, "Control/AppFuncModule.c:1706", "GetFlowLineGcodeFromFile appFunModuleRun = %d", appFuncBusy);
    while (appFuncBusy) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            if (AppFuncModuleReplyHasError(reply.buf) == 0) {
                break;
            }
            logcImpl(1, "Control/AppFuncModule.c:1713", "GetFlowLineGcodeFromFile abnormal");
            return -1;
        }
        usleep(10000);
    }
    logcImpl(1, "Control/AppFuncModule.c:1720", "GetFlowLineGcodeFromFile appFunModuleRun end");
    return 0;
}

static int AiServerSetLaserCaliStep(int fd, int step)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("set_laser_cali_step"));
    json_object_object_add(params, "step", json_object_new_int(step));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(1, "Control/AppFuncModule.c:1737", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    int tries = 0;
    char reply[256] = {0};
    while (1) {
        if (AiServerRecv(fd, reply, 256, 3000) >= 0) {
            break;
        }
        if (tries++ > 5) {
            logcImpl(1, "Control/AppFuncModule.c:1752", "recv json from ai server fail\n");
            return -1;
        }
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1762", "control cmd = %s\n", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1764", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:1772", "set laser calibration step %d res = %d\n", step,
                         json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:1778", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1780", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1782", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static int AiServerSetPointCloudLevel(int fd, int level)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("set_point_cloud_level"));
    json_object_object_add(params, "level", json_object_new_int(level));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(1, "Control/AppFuncModule.c:1800", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    int tries = 0;
    char reply[256] = {0};
    while (1) {
        if (AiServerRecv(fd, reply, 256, 3000) >= 0) {
            break;
        }
        if (tries++ > 5) {
            logcImpl(1, "Control/AppFuncModule.c:1815", "recv json from ai server fail\n");
            return -1;
        }
    }
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:1825", "control cmd = %s\n", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1827", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                logcImpl(1, "Control/AppFuncModule.c:1835", "set laser point cloud level %d res = %d\n", level,
                         json_object_get_int(code));
                if (json_object_get_int(code) == 0) {
                    json_object_put(root);
                    return 0;
                }
            } else {
                logcImpl(2, "Control/AppFuncModule.c:1841", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:1843", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:1845", "get result json fail\n");
    }
    json_object_put(root);
    return -1;
}

static ConfigAnlLaserOffset AppFuncModuleReadLaserOffset(void)
{
    ConfigAnlLaserOffset offset = {0};
    struct json_object *saved = json_object_from_file(FileManagerGetLaserOffsetInfoPath());
    if (saved != NULL || json_object_is_type(saved, json_type_object)) {
        struct json_object *laserOffsetX = json_object_object_get(saved, "laser_offset_x");
        struct json_object *laserOffsetY = json_object_object_get(saved, "laser_offset_y");
        struct json_object *laserOffsetZ = json_object_object_get(saved, "laser_offset_z");
        if (laserOffsetX != NULL && json_object_is_type(laserOffsetX, json_type_double) && laserOffsetY != NULL &&
            json_object_is_type(laserOffsetY, json_type_double) && laserOffsetZ != NULL &&
            json_object_is_type(laserOffsetZ, json_type_double)) {
            offset.x = (float)json_object_get_double(laserOffsetX);
            offset.y = (float)json_object_get_double(laserOffsetY);
            offset.z = (float)json_object_get_double(laserOffsetZ);
            logcImpl(1, "Control/AppFuncModule.c:1873", "get laser offset; x = %f, y = %f, z = %f", offset.x, offset.y,
                     offset.z);
            if (saved != NULL) {
                json_object_put(saved);
            }
            return offset;
        }
    }
    if (saved != NULL) {
        json_object_put(saved);
    }
    struct json_object *defaults = json_object_from_file(FileManagerGetDeviceStructureConfigPath());
    if (defaults != NULL || json_object_is_type(defaults, json_type_object)) {
        struct json_object *laserOffset = json_object_object_get(defaults, "laser_offset");
        if (laserOffset != NULL || json_object_is_type(laserOffset, json_type_object)) {
            struct json_object *laserXOffset = json_object_object_get(laserOffset, "laser_x_offset");
            struct json_object *laserYOffset = json_object_object_get(laserOffset, "laser_y_offset");
            struct json_object *laserZOffset = json_object_object_get(laserOffset, "laser_z_offset");
            if (laserXOffset != NULL && json_object_is_type(laserXOffset, json_type_double) && laserYOffset != NULL &&
                json_object_is_type(laserYOffset, json_type_double) && laserZOffset != NULL &&
                json_object_is_type(laserZOffset, json_type_double)) {
                offset.x = (float)json_object_get_double(laserXOffset);
                offset.y = (float)json_object_get_double(laserYOffset);
                offset.z = (float)json_object_get_double(laserZOffset);
                logcImpl(1, "Control/AppFuncModule.c:1900", "get default laser offset; x = %f, y = %f, z = %f",
                         offset.x, offset.y, offset.z);
                json_object_put(defaults);
                return offset;
            }
        }
    }
    if (defaults != NULL) {
        json_object_put(defaults);
    }
    logcImpl(2, "Control/AppFuncModule.c:1909", "get laser offset info obj fail\n");
    offset = *ConfigAnlGetLaserOffset();
    return offset;
}

void AppFuncModuleGetLaserOffset(float *x, float *y, float *z)
{
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x == 0.0f || offset.y == 0.0f) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    logcImpl(1, "Control/AppFuncModule.c:1924", "laserCfg, x_offset = %f, y_offset = %f, z_offset = %f\n", offset.x,
             offset.y, offset.z);
    *x = offset.x;
    *y = offset.y;
    *z = offset.z;
}

static ConfigAnlLaserOffset AppFuncModuleReadStickerOffset(void)
{
    ConfigAnlLaserOffset offset = {0};
    struct json_object *defaults = json_object_from_file(FileManagerGetDeviceStructureConfigPath());
    if (defaults != NULL || json_object_is_type(defaults, json_type_object)) {
        struct json_object *laserOffset = json_object_object_get(defaults, "laser_offset");
        if (laserOffset != NULL || json_object_is_type(laserOffset, json_type_object)) {
            struct json_object *caliXOffset = json_object_object_get(laserOffset, "cali_x_offset");
            struct json_object *caliYOffset = json_object_object_get(laserOffset, "cali_y_offset");
            struct json_object *caliZOffset = json_object_object_get(laserOffset, "cali_z_offset");
            if (caliXOffset != NULL && json_object_is_type(caliXOffset, json_type_double) && caliYOffset != NULL &&
                json_object_is_type(caliYOffset, json_type_double) && caliZOffset != NULL &&
                json_object_is_type(caliZOffset, json_type_double)) {
                offset.x = (float)json_object_get_double(caliXOffset);
                offset.y = (float)json_object_get_double(caliYOffset);
                offset.z = (float)json_object_get_double(caliZOffset);
                logcImpl(1, "Control/AppFuncModule.c:1956", "get default sticker offset; x = %f, y = %f, z = %f",
                         offset.x, offset.y, offset.z);
                json_object_put(defaults);
                return offset;
            }
        }
    }
    if (defaults != NULL) {
        json_object_put(defaults);
    }
    logcImpl(2, "Control/AppFuncModule.c:1965", "get sticker offset info obj fail\n");
    return offset;
}

static int AiServerGetLaserOffset(int fd, struct json_object *scanPoint, char *gcodePoint, ConfigAnlLaserOffset *offset)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_laser_offset"));
    json_object_object_add(params, "scan_point", scanPoint);
    json_object_object_add(params, "gcode_point", json_object_new_string(gcodePoint));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1985", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 3000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:1994", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:1997", "aiRecv=%s\n", reply);
    int ret = -1;
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:2006", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2008", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:2018", "get first layer res = %d\n", res);
                if (res == 0) {
                    struct json_object *xOffset = json_object_object_get(result, "x_offset");
                    struct json_object *yOffset = json_object_object_get(result, "y_offset");
                    if (xOffset != NULL && json_object_is_type(xOffset, json_type_double) && yOffset != NULL &&
                        json_object_is_type(yOffset, json_type_double)) {
                        offset->x = (float)json_object_get_double(xOffset);
                        offset->y = (float)json_object_get_double(yOffset);
                    }
                    json_object_put(root);
                    return 0;
                }
                logcImpl(2, "Control/AppFuncModule.c:2031", "code =%d\n", res);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:2033", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2035", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:2037", "get result json fail\n");
    }
    json_object_put(root);
    return ret;
}

static int AiServerGetLaserOffsetTwoPoint(int fd, struct json_object *cloudExp1000, struct json_object *cloudExp2000,
                                          ConfigAnlLaserOffset *offset)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_laser_offset_two_point"));
    json_object_object_add(params, "pcExp1000", cloudExp1000);
    json_object_object_add(params, "pcExp2000", cloudExp2000);
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:2058", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 15000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:2067", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:2070", "aiRecv=%s\n", reply);
    int ret = -1;
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:2079", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2081", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:2091", "get first layer res = %d\n", res);
                if (res == 0) {
                    struct json_object *xOffset = json_object_object_get(result, "x_offset");
                    struct json_object *yOffset = json_object_object_get(result, "y_offset");
                    if (xOffset != NULL && json_object_is_type(xOffset, json_type_double) && yOffset != NULL &&
                        json_object_is_type(yOffset, json_type_double)) {
                        offset->x = (float)json_object_get_double(xOffset);
                        offset->y = (float)json_object_get_double(yOffset);
                    }
                    json_object_put(root);
                    return 0;
                }
                logcImpl(2, "Control/AppFuncModule.c:2104", "code =%d\n", res);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:2106", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2108", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:2110", "get result json fail\n");
    }
    json_object_put(root);
    return ret;
}

static int AiServerGetLaserOffsetFine(int fd, struct json_object *tablePoint, struct json_object *scanPoint,
                                      double localCx, double localCy, LaserConfidence *offset)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_laser_offset_0.2mm"));
    json_object_object_add(params, "table_point", tablePoint);
    json_object_object_add(params, "scan_point", scanPoint);
    json_object_object_add(params, "local_cx", json_object_new_double(localCx));
    json_object_object_add(params, "local_cy", json_object_new_double(localCy));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:2132", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 3000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:2141", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:2144", "aiRecv=%s\n", reply);
    int ret = -1;
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:2153", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2155", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:2165", "get first layer res = %d\n", res);
                if (res == 0) {
                    struct json_object *confidence = json_object_object_get(result, "confidence");
                    struct json_object *xOffset = json_object_object_get(result, "x_offset");
                    struct json_object *yOffset = json_object_object_get(result, "y_offset");
                    if (confidence != NULL && json_object_is_type(confidence, json_type_double) && xOffset != NULL &&
                        json_object_is_type(xOffset, json_type_double) && yOffset != NULL &&
                        json_object_is_type(yOffset, json_type_double)) {
                        offset->confidence = (float)json_object_get_double(confidence);
                        offset->x = (float)json_object_get_double(xOffset);
                        offset->y = (float)json_object_get_double(yOffset);
                    }
                    json_object_put(root);
                    return 0;
                }
                logcImpl(2, "Control/AppFuncModule.c:2181", "code =%d\n", res);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:2183", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2185", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:2187", "get result json fail\n");
    }
    json_object_put(root);
    return ret;
}

static int AiServerGetLaserOffsetByFile(int fd, char *scanPath, char *tablePath, double *x, double *y)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_laser_offset_0.2mm_new"));
    json_object_object_add(params, "table_pc_path", json_object_new_string(tablePath));
    json_object_object_add(params, "scan_pc_path", json_object_new_string(scanPath));
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:2201", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 300000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:2210", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:2213", "aiRecv=%s\n", reply);
    int ret = -1;
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:2222", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2224", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                if (res == 0) {
                    struct json_object *xOffset = json_object_object_get(result, "x_offset");
                    struct json_object *yOffset = json_object_object_get(result, "y_offset");
                    if (xOffset != NULL && json_object_is_type(xOffset, json_type_double) && yOffset != NULL &&
                        json_object_is_type(yOffset, json_type_double)) {
                        *x = json_object_get_double(xOffset);
                        *y = json_object_get_double(yOffset);
                        logcImpl(1, "Control/AppFuncModule.c:2243", "x_offset=%lf  y_offset=%lf\n", *x, *y);
                    }
                    json_object_put(root);
                    return 0;
                }
                logcImpl(2, "Control/AppFuncModule.c:2247", "code =%d\n", res);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:2249", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2251", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:2253", "get result json fail\n");
    }
    json_object_put(root);
    return ret;
}

int AiServerGetLevelValue(int fd, struct json_object *pointCloud, double *value)
{
    struct json_object *params = json_object_new_object();
    json_object_object_add(params, "control", json_object_new_string("get_level_value"));
    json_object_object_add(params, "point_cloud", pointCloud);
    if (AiServerSend(fd, params) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:2273", "send json to ai server fail\n");
        json_object_put(params);
        return -1;
    }
    json_object_put(params);
    char reply[1024] = {0};
    if (AiServerRecv(fd, reply, 1024, 3000) < 0) {
        logcImpl(2, "Control/AppFuncModule.c:2282", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:2285", "aiRecv=%s\n", reply);
    int ret = -1;
    struct json_object *root = json_tokener_parse(reply);
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *control = json_object_object_get(root, "control");
        if (control != NULL && json_object_is_type(control, json_type_string)) {
            logcImpl(1, "Control/AppFuncModule.c:2294", "control cmd = %s", json_object_get_string(control));
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2296", "get result json fail\n");
        }
        struct json_object *result = json_object_object_get(root, "result");
        if (result != NULL && json_object_is_type(result, json_type_object)) {
            struct json_object *code = json_object_object_get(result, "code");
            if (code != NULL && json_object_is_type(code, json_type_int)) {
                int res = json_object_get_int(code);
                logcImpl(1, "Control/AppFuncModule.c:2306", "get first layer res = %d\n", res);
                if (res == 0) {
                    struct json_object *valueObj = json_object_object_get(result, "value");
                    if (valueObj != NULL && json_object_is_type(valueObj, json_type_double)) {
                        *value = json_object_get_double(valueObj);
                    }
                    json_object_put(root);
                    return 0;
                }
                logcImpl(2, "Control/AppFuncModule.c:2316", "code =%d\n", res);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:2318", "get result json fail\n");
            }
        } else {
            logcImpl(2, "Control/AppFuncModule.c:2320", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/AppFuncModule.c:2322", "get result json fail\n");
    }
    json_object_put(root);
    return ret;
}

static int SendGcodeLine(FILE *file)
{
    char line[1024] = {0};
    if (GetGcodeLine(file, line) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:2342", "gcode file invalid\n");
        return -1;
    }
    AppFuncModuleGcodeScript(line);
    return 0;
}

static int SendDrawFlowLineGcode(FILE *file)
{
    if (GetFlowLineGcodeFromFile(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:2352", "gcode file invalid\n");
        return -1;
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:2358", "SendDrawFlowLineGcode canceled by user");
        return -1;
    }
    return 0;
}

void SetLight(float value)
{
    char gcode[256] = {0};
    snprintf(gcode, sizeof(gcode), "SET_PIN PIN=LED VALUE=%.2f", value);
    AppFuncModuleGcodeScript(gcode);
}

void DetectMoveXyz(float x, float y, float z, float speed)
{
    logcImpl(1, "Control/AppFuncModule.c:2386", "detect move x = %f, y = %f, z = %f\n", x, y, z);
    char gcode[256] = {0};
    snprintf(gcode, sizeof(gcode), "G0 X%0.2f Y%0.2f Z%0.2f F%0.2f\nM400", x, y, z, speed);
    AppFuncModuleGcodeScript(gcode);
}

static void DetectMoveXy(float x, float y, float speed)
{
    logcImpl(1, "Control/AppFuncModule.c:2399", "detect move x = %f, y = %f\n", x, y);
    char gcode[256] = {0};
    snprintf(gcode, sizeof(gcode), "G0 X%0.2f Y%0.2f F%0.2f\nM400", x, y, speed);
    AppFuncModuleGcodeScript(gcode);
}

static void DetectMoveZ(float z, float speed)
{
    logcImpl(1, "Control/AppFuncModule.c:2413", "detect move z = %f\n", z);
    char gcode[256] = {0};
    snprintf(gcode, sizeof(gcode), "G0 Z%0.2f F%0.2f\nM400", z, speed);
    AppFuncModuleGcodeScript(gcode);
}

static void MoveToSafePos(void)
{
    AppFuncModuleGcodeScript("BOX_MOVE_TO_SAFE_POS\nM400");
}

static void MoveToExtrudePos(void)
{
    AppFuncModuleGcodeScript("BOX_GO_TO_EXTRUDE_POS\nM400");
}

void SetPressureAdvanceSwitch(int on)
{
    char gcode[256] = {0};
    snprintf(gcode, sizeof(gcode), "ENABLE_PRESSURE_ADVANCE VALUE=%d", on);
    AppFuncModuleGcodeScript(gcode);
}

static void FlushAndCleanNozzle(int temp)
{
    MoveToExtrudePos();
    APP_FUNC_WAIT_REPLY(10000);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:2472", "FlushAndCleanNozzle move to extrude position canceled by user");
        return;
    }
    char gcode[256];
    snprintf(gcode, sizeof(gcode), "BOX_MATERIAL_FLUSH LEN=140 VELOCITY=360 TEMP=%d", temp);
    AppFuncModuleGcodeScript(gcode);
    logcImpl(1, "Control/AppFuncModule.c:2479", "Executing: %s", gcode);
    APP_FUNC_WAIT_REPLY(10000);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:2492", "FlushAndCleanNozzle BOX_MATERIAL_FLUSH canceled by user");
        return;
    }
    while (1) {
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:2500",
                     "FlushAndCleanNozzle wait nozzle temperature stabilized canceled by user");
            return;
        }
        if (ShareStateGetDeviceState().nozzleTarget[0] / 100 <= ShareStateGetDeviceState().nozzleTemp[0] / 100 &&
            ShareStateGetDeviceState().nozzleTarget[0] / 100 >= ShareStateGetDeviceState().nozzleTemp[0] / 100) {
            logcImpl(1, "Control/AppFuncModule.c:2508",
                     "FlushAndCleanNozzle running nozzleCurTemp=%d nozzleTargetTemp=%d",
                     ShareStateGetDeviceState().nozzleTemp[0] / 100, ShareStateGetDeviceState().nozzleTarget[0] / 100);
            break;
        }
        usleep(10000);
    }
    snprintf(gcode, sizeof(gcode), "BOX_NOZZLE_CLEAN");
    AppFuncModuleGcodeScript(gcode);
    logcImpl(1, "Control/AppFuncModule.c:2517", "Executing: %s", gcode);
    APP_FUNC_WAIT_REPLY(10000);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:2530", "FlushAndCleanNozzle BOX_NOZZLE_CLEAN canceled by user");
        return;
    }
    logcImpl(1, "Control/AppFuncModule.c:2534", "Flush and clean nozzle process completed");
}

void SwitchBedMesh(char open)
{
    logcImpl(1, "Control/AppFuncModule.c:2545", "switch bed mesh isOpen = %d\n", open);
    char gcode[256] = {0};
    if (open != 0) {
        snprintf(gcode, sizeof(gcode), "BED_MESH_PROFILE LOAD=default");
    } else {
        snprintf(gcode, sizeof(gcode), "BED_MESH_CLEAR");
    }
    AppFuncModuleGcodeScript(gcode);
}

static void TrimLineEnd(char *line)
{
    char *crlf = strstr(line, "\r\n");
    char *lf = strchr(line, '\n');
    char *cr = strchr(line, '\r');
    if (crlf != NULL) {
        *crlf = 0;
    } else if (lf != NULL) {
        *lf = 0;
    } else if (cr != NULL) {
        *cr = 0;
    }
}

static int ReadFlowDetectInfo(FILE *file, FlowDetectInfo *info)
{
    char line[1024] = {0};
    fseek(file, 0, SEEK_SET);
    while (1) {
        if (fgets(line, 1024, file) == NULL && feof(file) == 0) {
            __builtin_memset(line, 0, sizeof(line));
            continue;
        }
        if (feof(file) != 0) {
            return -1;
        }
        if (strstr(line, "; Flow Detection Start x = ") != NULL) {
            TrimLineEnd(line);
            info->startX = (float)atoi(&line[27]);
        }
        if (strstr(line, "; Flow Detection Start y = ") != NULL) {
            TrimLineEnd(line);
            info->startY = (float)atoi(&line[27]);
        }
        if (strstr(line, "; Flow Detection End x = ") != NULL) {
            TrimLineEnd(line);
            info->endX = (float)atoi(&line[25]);
        }
        if (strstr(line, "; Flow Detection End y = ") != NULL) {
            TrimLineEnd(line);
            info->endY = (float)atoi(&line[25]);
        }
        if (strstr(line, "; Flow Detection interval = ") != NULL) {
            TrimLineEnd(line);
            if (sscanf(line, "; Flow Detection interval =  %lf", &info->interval) == 1) {
                logcImpl(1, "Control/AppFuncModule.c:2618", "; Flow Detection interval = %lf\n", info->interval);
            }
        }
        if (strstr(line, "; Flow Detection PointCount = ") != NULL) {
            TrimLineEnd(line);
            info->pointCount = atoi(&line[30]);
        }
        if (strstr(line, "; Flow Detection Photo Start y = ") != NULL) {
            TrimLineEnd(line);
            info->photoStartY = (float)atoi(&line[33]);
        }
        if (strstr(line, "; Flow Detection Photo Start x = ") != NULL) {
            TrimLineEnd(line);
            info->photoStartX = (float)atoi(&line[33]);
        }
        if (strstr(line, "; Flow Detection xinterval = ") != NULL) {
            TrimLineEnd(line);
            info->xInterval = (float)atoi(&line[29]);
        }
        if (strstr(line, "; Flow Detection yinterval = ") != NULL) {
            TrimLineEnd(line);
            info->yInterval = (float)atoi(&line[29]);
        }
        __builtin_memset(line, 0, sizeof(line));
    }
    return 0;
}

static void FansControl(char on)
{
    if (on != 0) {
        AppFuncModuleGcodeScript("M106 P0 S255");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("M106 P2 S255");
        APP_FUNC_WAIT_REPLY(10000);
    } else {
        logcImpl(1, "Control/AppFuncModule.c:2680", "M106 P0 fan appFunModuleRun = %d", appFuncBusy);
        AppFuncModuleGcodeScript("M106 P0 S0");
        APP_FUNC_WAIT_REPLY(10000);
        logcImpl(1, "Control/AppFuncModule.c:2689", "M106 P2 fan appFunModuleRun end");
        logcImpl(1, "Control/AppFuncModule.c:2691", "M106 fan appFunModuleRun = %d", appFuncBusy);
        AppFuncModuleGcodeScript("M106 P2 S0");
        APP_FUNC_WAIT_REPLY(10000);
        logcImpl(1, "Control/AppFuncModule.c:2700", "M106 fan appFunModuleRun end");
    }
}

char AppFuncModuleReplyHasError(char *reply)
{
    char hasError = 0;
    struct json_object *root = json_tokener_parse(reply);
    if (root == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:2714", "gcode cmd execute result to json fail\n");
        goto end;
    }
    struct json_object *error = SystemCmdJsonGet(root, "error", json_type_object);
    if (error != NULL) {
        hasError = 1;
        goto end;
    }
end:
    if (root != NULL) {
        json_object_put(root);
    }
    return hasError;
}

static int RapidToTargetTemp(int nozzleTemp, int bedTemp)
{
    logcImpl(1, "Control/AppFuncModule.c:2728", "RapidToTargetTemp start nozzleTargetTemp=%d bedTargetTemp=%d",
             nozzleTemp, bedTemp);
    if (nozzleTemp <= 0 || bedTemp <= 0) {
        return -2;
    }
    int nozzleNow = ShareStateGetDeviceState().nozzleTemp[0] / 100;
    int bedNow = ShareStateGetDeviceState().bedTemp[0] / 100;
    char gcode[64] = {0};
    snprintf(gcode, sizeof(gcode), "M104 S%d", nozzleTemp);
    logcImpl(1, "Control/AppFuncModule.c:2740", "RapidToTargetTemp klipper_cmd=%s", gcode);
    AppFuncModuleGcodeScript(gcode);
    APP_FUNC_WAIT_REPLY(10000);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:2752", "RapidToTargetTemp set nozzle temp (M104) canceled by user");
        return -1;
    }
    snprintf(gcode, sizeof(gcode), "M140 S%d", bedTemp);
    logcImpl(1, "Control/AppFuncModule.c:2758", "RapidToTargetTemp klipper_cmd=%s", gcode);
    AppFuncModuleGcodeScript(gcode);
    APP_FUNC_WAIT_REPLY(10000);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:2770", "RapidToTargetTemp set bed temp (M140) canceled by user");
        return -1;
    }
    if (nozzleNow > nozzleTemp + 4) {
        logcImpl(1, "Control/AppFuncModule.c:2778",
                 "RapidToTargetTemp FansControl(true) currentNozzleTemp=%d, nozzleTargetTemp=%d", nozzleNow,
                 nozzleTemp);
        FansControl(1);
    }
    sleep(1);
    while (1) {
        if (ShareStateGetDeviceState().nozzleTarget[0] / 100 - 4 <= ShareStateGetDeviceState().nozzleTemp[0] / 100 &&
            ShareStateGetDeviceState().nozzleTarget[0] / 100 + 4 >= ShareStateGetDeviceState().nozzleTemp[0] / 100) {
            logcImpl(1, "Control/AppFuncModule.c:2791",
                     "RapidToTargetTemp running nozzleCurTemp=%d nozzleTargetTemp=%d",
                     ShareStateGetDeviceState().nozzleTemp[0] / 100, ShareStateGetDeviceState().nozzleTarget[0] / 100);
            break;
        }
        if (AppFuncModuleGetCancel()) {
            FansControl(0);
            return -1;
        }
        usleep(10000);
    }
    if (bedNow > bedTemp + 1) {
        logcImpl(1, "Control/AppFuncModule.c:2807",
                 "RapidToTargetTemp FansControl(true) currentBedTemp=%d, bedTargetTemp=%d", bedNow, bedNow);
        FansControl(1);
    }
    while (1) {
        if (ShareStateGetDeviceState().bedTemp[0] / 100 >= ShareStateGetDeviceState().bedTarget[0] / 100 - 1 &&
            ShareStateGetDeviceState().bedTemp[0] / 100 <= ShareStateGetDeviceState().bedTarget[0] / 100 + 1) {
            logcImpl(1, "Control/AppFuncModule.c:2818", "RapidToTargetTemp running bedCurTemp=%d bedTargetTemp=%d",
                     ShareStateGetDeviceState().bedTemp[0] / 100, ShareStateGetDeviceState().bedTarget[0] / 100);
            break;
        }
        if (AppFuncModuleGetCancel()) {
            FansControl(0);
            return -1;
        }
        usleep(10000);
    }
    FansControl(0);
    logcImpl(1, "Control/AppFuncModule.c:2832", "RapidToTargetTemp end FansControl(false)");
    return 0;
}

int AiFlowDetectTestStep1(void)
{
    logcImpl(1, "Control/AppFuncModule.c:2839", "ai flow detect test step1 run");
    int ret = -1;
    int fd = -1;
    int speed = 800;
    int interval = 80;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:2848", "laser no exists!!!\n");
        return ret;
    }
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    char *path = FileManagerGetDefaultAutoPressureAdvanceTestpadvancePath();
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:2881", "gcode file open failed = %s\n", path);
        goto end;
    }
    FlowDetectInfo info = {0};
    ReadFlowDetectInfo(file, &info);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x == 0.0f || offset.y == 0.0f) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    x = info.startX - offset.x;
    y = info.startY - offset.y;
    z = offset.z;
    if (appFuncBusy) {
        fd = AppFuncModuleConnectAiServer();
        if (fd <= 0) {
            logcImpl(2, "Control/AppFuncModule.c:2907", "connect ai server fail\n");
            goto end;
        }
        if (AiServerCloseFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:2912", "set laser flow close fail\n");
            goto end;
        }
        if (AiServerSetLaserCoor(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:2918", "set laser coor fail\n");
            goto end;
        }
        if (AiServerSetPointCloudLevel(fd, 2) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:2923", "set laser point cloud level fail\n");
            goto end;
        }
        if (AiServerSetTakeOverModel(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:2929", "set laser coor fail\n");
            goto end;
        }
    }
    int scans = 0;
    char key[64] = {0};
    unsigned long long lastMs = 0;
    struct json_object *tableScan = json_object_new_object();
    DetectMoveZ(z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveXy(x, y, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    char gcode[64] = {0};
    snprintf(gcode, sizeof(gcode), "M190 S%0.1f", 60.0);
    AppFuncModuleGcodeScript(gcode);
    APP_FUNC_WAIT_REPLY(500);
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:2974", "set ai server open flow fail\n");
        goto end;
    }
    usleep(500000);
    char firstPoints[10240] = {0};
    AiServerGetPointCloud(fd, firstPoints, 2000);
    DetectMoveXy(x, info.endY - offset.y, (float)speed);
    struct timeval startTime;
    gettimeofday(&startTime, NULL);
    unsigned long long startMs = 0;
    startMs = (startTime.tv_sec * 1000000 + startTime.tv_usec) / 1000;
    while (appFuncBusy) {
        struct timeval now;
        gettimeofday(&now, NULL);
        unsigned long long nowMs = 0;
        nowMs = (now.tv_sec * 1000000 + now.tv_usec) / 1000;
        if (nowMs - lastMs >= (unsigned long long)interval) {
            lastMs = nowMs;
            char points[102400] = {0};
            struct timeval readTime;
            gettimeofday(&readTime, NULL);
            unsigned long long readMs = 0;
            readMs = (readTime.tv_sec * 1000000 + readTime.tv_usec) / 1000;
            if (AiServerGetPointCloud(fd, points, 2000) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:3011", "get point cloud fail\n");
                struct json_object *emptyCloud = json_object_new_array();
                snprintf(key, sizeof(key), "table%d", scans);
                scans++;
                json_object_object_add(tableScan, key, emptyCloud);
            } else {
                struct json_object *cloud = json_tokener_parse(points);
                for (int i = 0; json_object_array_length(cloud) > (size_t)i; i++) {
                    struct json_object *point = json_object_array_get_idx(cloud, i);
                    struct json_object *pointY = json_object_array_get_idx(point, 1);
                    int bedY = 0;
                    bedY = (int)(info.startY * 1000.0f + (float)((readMs - startMs) * speed / 60) +
                                 (float)json_object_get_int(pointY));
                    json_object_set_int(pointY, bedY);
                }
                snprintf(key, sizeof(key), "table%d", scans);
                json_object_object_add(tableScan, key, cloud);
                scans++;
            }
        } else {
            usleep(500);
        }
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
    }
    if (appFuncBusy) {
        json_object_to_file_ext(FileManagerGetPointCloudScanFlowTablePointPath(), tableScan, 0);
    }
    json_object_put(tableScan);
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3055", "set ai server close flow fail\n");
        goto end;
    }
    DetectMoveXy(0.0f, 0.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(0.1f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    fseek(file, 0, SEEK_SET);
    if (SendDrawFlowLineGcode(file) != 0) {
        /* As in stock: the C library's function tmpfile, where the path was meant. */
        logcImpl(2, "Control/AppFuncModule.c:3082", "gcode file invalid = %s\n", tmpfile);
        goto end;
    }
    AppFuncModuleGcodeScript("M104 S170");
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(0.1f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
end:
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3117", "set ai server close flow fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:3123", "ai flow detect test step1 end\n");
    return ret;
}

int AiFlowDetectTestStep2(int round)
{
    logcImpl(1, "Control/AppFuncModule.c:3129", "ai flow detect test step2 run");
    int ret = -1;
    int fd = -1;
    int speed = 800;
    int interval = 80;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:3138", "laser no exists!!!\n");
        return ret;
    }
    char *path = FileManagerGetDefaultAutoPressureAdvanceTestpadvancePath();
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:3147", "gcode file open failed = %s\n", path);
        goto failed;
    }
    FlowDetectInfo info = {0};
    ReadFlowDetectInfo(file, &info);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x == 0.0f || offset.y == 0.0f) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    x = info.startX - offset.x;
    y = info.startY - offset.y;
    z = offset.z;
    if (appFuncBusy) {
        fd = AppFuncModuleConnectAiServer();
        if (fd <= 0) {
            logcImpl(2, "Control/AppFuncModule.c:3173", "connect ai server fail\n");
            goto failed;
        }
        if (AiServerCloseFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:3178", "set laser flow close fail\n");
            goto failed;
        }
        if (AiServerSetLaserCoor(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:3184", "set laser coor fail\n");
            goto failed;
        }
        if (AiServerSetPointCloudLevel(fd, 2) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:3189", "set laser point cloud level fail\n");
            goto failed;
        }
        if (AiServerSetTakeOverModel(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:3195", "set laser coor fail\n");
            goto failed;
        }
    }
    int scans = 0;
    int len = 0;
    char key[64] = {0};
    char text[256] = {0};
    unsigned long long lastMs = 0;
    struct json_object *lineScan = json_object_new_object();
    DetectMoveZ(z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveXy(x, y, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3228", "set ai server open flow fail\n");
        goto failed;
    }
    usleep(500000);
    char firstPoints[10240] = {0};
    AiServerGetPointCloud(fd, firstPoints, 2000);
    DetectMoveXy(x, info.endY - offset.y, (float)speed);
    struct timeval startTime;
    gettimeofday(&startTime, NULL);
    unsigned long long startMs = 0;
    startMs = (startTime.tv_sec * 1000000 + startTime.tv_usec) / 1000;
    while (appFuncBusy) {
        struct timeval now;
        gettimeofday(&now, NULL);
        unsigned long long nowMs = 0;
        nowMs = (now.tv_sec * 1000000 + now.tv_usec) / 1000;
        if (nowMs - lastMs >= (unsigned long long)interval) {
            lastMs = nowMs;
            char points[102400] = {0};
            struct timeval readTime;
            gettimeofday(&readTime, NULL);
            unsigned long long readMs = 0;
            readMs = (readTime.tv_sec * 1000000 + readTime.tv_usec) / 1000;
            if (AiServerGetPointCloud(fd, points, 2000) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:3262", "get point cloud fail\n");
                struct json_object *emptyCloud = json_object_new_array();
                snprintf(key, sizeof(key), "scan%d", scans);
                scans++;
                json_object_object_add(lineScan, key, emptyCloud);
            } else {
                struct json_object *cloud = json_tokener_parse(points);
                logcImpl(1, "Control/AppFuncModule.c:3270", "pointCloud length =%d\n", json_object_array_length(cloud));
                for (int i = 0; json_object_array_length(cloud) > (size_t)i; i++) {
                    struct json_object *point = json_object_array_get_idx(cloud, i);
                    struct json_object *pointY = json_object_array_get_idx(point, 1);
                    int bedY = 0;
                    bedY = (int)(info.startY * 1000.0f + (float)((readMs - startMs) * speed / 60) +
                                 (float)json_object_get_int(pointY));
                    json_object_set_int(pointY, bedY);
                }
                snprintf(key, sizeof(key), "scan%d", scans);
                json_object_object_add(lineScan, key, cloud);
                scans++;
            }
        } else {
            usleep(500);
        }
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
    }
    char linePath[256] = {0};
    snprintf(linePath, sizeof(linePath), "%s%d", FileManagerGetPointCloudScanFlowLinePointPath(), round);
    if (appFuncBusy) {
        json_object_to_file_ext(linePath, lineScan, 0);
    }
    json_object_put(lineScan);
    char cmd[128] = {0};
    snprintf(cmd, sizeof(cmd), "sync");
    char output[512] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:3312", "system fail! res = %s\n", output);
    }
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3316", "set ai server close flow fail\n");
    }
    DetectMoveXy(0.0f, 0.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(0.1f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    double bestLine = 0.0;
    if (appFuncBusy) {
        if (AiServerGetFlowDetectionNew(fd, FileManagerGetPointCloudScanFlowTablePointPath(), linePath, &bestLine) !=
            0) {
            logcImpl(1, "Control/AppFuncModule.c:3344", "get select line fail\n");
            goto failed;
        }
        logcImpl(1, "Control/AppFuncModule.c:3348", "best_line = %lf\n", bestLine);
        char resultText[256] = {0};
        snprintf(resultText, sizeof(resultText), "5 %d %lf", round, bestLine);
        int resultLen = strlen(resultText);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, resultText, resultLen);
        size_t size = resultLen + 16;
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
        ret = 0;
        goto end;
    }
failed:
    snprintf(text, sizeof(text), "5 %d %s", round, "error");
    len = strlen(text);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
    size_t size = len + 16;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
end:
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3368", "set ai server close flow fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:3374", "ai flow detect test end\n");
    return ret;
}

static int AiFlowDetectQuick(AiControlPrefer *prefer, char showStages, double *result)
{
    logcImpl(1, "Control/AppFuncModule.c:3384", "ai flow detect run quick");
    int ret = -1;
    int fd = -1;
    double bedTemp = 0.0;
    int speed = 800;
    int interval = 80;
    FILE *file = NULL;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:3394", "laser no exists!!!\n");
        return ret;
    }
    AppFuncModuleSyncFlush();
    if (showStages != 0) {
        ShareStateSetPrepareStage(21);
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:3414", "flow_pa quick G28 homing canceled by user");
            ret = -4;
            goto end;
        }
    }
    char *path = ShareStateGetPrintInfo()->filePath;
    int tool = -1;
    TimeUtils *utils = TimeUtilsCreate();
    unsigned long long start = utils->nowMs(utils);
    char materialName[50];
    char colorValue[50];
    double filePressureAdvance;
    ret = FlowPa_ExtractAndSetGcodeParams(prefer, path, 0.0f, 0.0f, &bedTemp, &tool, materialName, colorValue,
                                          &filePressureAdvance);
    unsigned long long end = utils->nowMs(utils);
    logcImpl(1, "Control/AppFuncModule.c:3431", "FlowPa_ExtractAndSetGcodeParams cost_time = %lld ms", end - start);
    TimeUtilsDestroy(utils);
    *result = filePressureAdvance;
    if (ret != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3437", "flow_pa parse gcode fail res=%d !!!\n", ret);
        goto end;
    }
    char gcode[64] = {0};
    snprintf(gcode, sizeof(gcode), "M109 S%0.1lf", ShareStateGetPrintInfo()->fileExtruderTemp);
    AppFuncModuleGcodeScript(gcode);
    logcImpl(1, "Control/AppFuncModule.c:3445", "FlowPa M109 up_temp appFunModuleRun = %d", appFuncBusy);
    APP_FUNC_WAIT_REPLY(10000);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:3458", "flow_pa quick wait nozzle heat (M109) canceled by user");
        ret = -4;
        goto end;
    }
    logcImpl(1, "Control/AppFuncModule.c:3462", "FlowPa M109 up_temp appFunModuleRun end");
    if (tool != -1) {
        snprintf(gcode, sizeof(gcode), "T%d", tool);
        AppFuncModuleGcodeScript(gcode);
        logcImpl(1, "Control/AppFuncModule.c:3468", "FlowPa T command appFunModuleRun = %d", appFuncBusy);
        APP_FUNC_WAIT_REPLY(10000);
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:3481", "flow_pa quick T command step canceled by user");
            ret = -4;
            goto end;
        }
        logcImpl(1, "Control/AppFuncModule.c:3485", "FlowPa T command appFunModuleRun end");
    }
    int fault = ShareStateGetDeviceState().fault.code;
    if (fault > 2830 && fault <= 2931) {
        logcImpl(2, "Control/AppFuncModule.c:3490", "FlowPa T command execution abnormal\n");
        ControllerSetPhase(3);
        AppPrintSetDevState(2);
        while (1) {
            if (AppFuncModuleGetCancel()) {
                logcImpl(2, "Control/AppFuncModule.c:3498", "FlowPa T command execution abnormal, cancel print");
                goto end;
            }
            if (ControllerGetPhase() == 4) {
                logcImpl(2, "Control/AppFuncModule.c:3503", "FlowPa T command execution abnormal, resume print");
                AppPrintSetDevState(1);
                ControllerSetPhase(1);
                break;
            }
            usleep(10000);
        }
    }
    logcImpl(2, "Control/AppFuncModule.c:3511", "FlowPa T command execution success\n");
    char tmpPath[256] = {0};
    snprintf(tmpPath, sizeof(tmpPath), "/tmp/%s.tmp", "Auto_pressure_advance_mode.gcode");
    file = fopen(tmpPath, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:3518", "gcode file open failed = %s\n", tmpPath);
        goto end;
    }
    FlowDetectInfo info = {0};
    ReadFlowDetectInfo(file, &info);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x == 0.0f || offset.y == 0.0f) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    x = info.startX - offset.x;
    y = info.startY - offset.y;
    z = offset.z;
    if (appFuncBusy) {
        fd = AppFuncModuleConnectAiServer();
        if (fd <= 0) {
            logcImpl(2, "Control/AppFuncModule.c:3544", "connect ai server fail\n");
            goto end;
        }
        if (AiServerCloseFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:3549", "set laser flow close fail\n");
            goto end;
        }
        if (AiServerSetLaserCoor(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:3555", "set laser coor fail\n");
            goto end;
        }
        if (AiServerSetPointCloudLevel(fd, 2) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:3560", "set laser point cloud level fail\n");
            goto end;
        }
        if (AiServerSetTakeOverModel(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:3566", "set laser coor fail\n");
            goto end;
        }
    }
    int tableCount = 0;
    char tableKey[64] = {0};
    unsigned long long tableLastMs = 0;
    struct json_object *tableScan = json_object_new_object();
    DetectMoveZ(z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveXy(x, y, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    char bedGcode[64] = {0};
    snprintf(bedGcode, sizeof(bedGcode), "M190 S%0.1lf", bedTemp);
    AppFuncModuleGcodeScript(bedGcode);
    APP_FUNC_WAIT_REPLY(500);
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3611", "set ai server open flow fail\n");
        goto end;
    }
    usleep(500000);
    char tableFirstPoints[10240] = {0};
    AiServerGetPointCloud(fd, tableFirstPoints, 2000);
    DetectMoveXy(x, info.endY - offset.y, (float)speed);
    struct timeval tableStartTime;
    gettimeofday(&tableStartTime, NULL);
    unsigned long long tableStartMs = 0;
    tableStartMs = (tableStartTime.tv_sec * 1000000 + tableStartTime.tv_usec) / 1000;
    while (appFuncBusy) {
        struct timeval now;
        gettimeofday(&now, NULL);
        unsigned long long nowMs = 0;
        nowMs = (now.tv_sec * 1000000 + now.tv_usec) / 1000;
        if (nowMs - tableLastMs >= (unsigned long long)interval) {
            tableLastMs = nowMs;
            char points[102400] = {0};
            struct timeval readTime;
            gettimeofday(&readTime, NULL);
            unsigned long long readMs = 0;
            readMs = (readTime.tv_sec * 1000000 + readTime.tv_usec) / 1000;
            if (AiServerGetPointCloud(fd, points, 2000) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:3648", "get point cloud fail\n");
                struct json_object *emptyCloud = json_object_new_array();
                snprintf(tableKey, sizeof(tableKey), "table%d", tableCount);
                tableCount++;
                json_object_object_add(tableScan, tableKey, emptyCloud);
            } else {
                struct json_object *cloud = json_tokener_parse(points);
                for (int i = 0; json_object_array_length(cloud) > (size_t)i; i++) {
                    struct json_object *point = json_object_array_get_idx(cloud, i);
                    struct json_object *pointY = json_object_array_get_idx(point, 1);
                    int bedY = 0;
                    bedY = (int)(info.startY * 1000.0f + (float)((readMs - tableStartMs) * speed / 60) +
                                 (float)json_object_get_int(pointY));
                    json_object_set_int(pointY, bedY);
                }
                snprintf(tableKey, sizeof(tableKey), "table%d", tableCount);
                json_object_object_add(tableScan, tableKey, cloud);
                tableCount++;
            }
        } else {
            usleep(500);
        }
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
    }
    if (appFuncBusy) {
        json_object_to_file_ext(FileManagerGetPointCloudScanFlowTablePointPath(), tableScan, 0);
    }
    json_object_put(tableScan);
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3692", "set ai server close flow fail\n");
        goto end;
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(22);
    }
    DetectMoveXy(0.0f, 0.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(0.2f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    fseek(file, 0, SEEK_SET);
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3720", "gcode file invalid = %s\n", tmpPath);
        goto end;
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(23);
    }
    int nozzleTargets[3] = {0};
    int fanStates[6] = {0};
    for (int i = 0; i <= 2; i++) {
        nozzleTargets[i] = ShareStateGetDeviceState().nozzleTarget[i];
        logcImpl(1, "Control/AppFuncModule.c:3751", "nozzleTargetTemp[%d] = %d", i, nozzleTargets[i]);
    }
    for (int i = 0; i <= 5; i++) {
        fanStates[i] = ShareStateGetDeviceState().fanState[i];
        logcImpl(1, "Control/AppFuncModule.c:3755", "fanState[%d] = %d", i, fanStates[i]);
    }
    logcImpl(1, "Control/AppFuncModule.c:3757", "Save parameters complete\n");
    AppFuncModuleGcodeScript("M106 P0 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P2 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("FIRST_FLOOR_PAUSE_POSITION");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    sleep(1);
    while (1) {
        if (ShareStateGetDeviceState().nozzleTarget[0] / 100 - 4 <= ShareStateGetDeviceState().nozzleTemp[0] / 100 &&
            ShareStateGetDeviceState().nozzleTarget[0] / 100 + 4 >= ShareStateGetDeviceState().nozzleTemp[0] / 100) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P0 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P2 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(24);
    }
    int lineCount = 0;
    char lineKey[64] = {0};
    unsigned long long lineLastMs = 0;
    struct json_object *lineScan = json_object_new_object();
    DetectMoveXy(x, y, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3837", "set ai server open flow fail\n");
        goto end;
    }
    usleep(500000);
    char lineFirstPoints[10240] = {0};
    AiServerGetPointCloud(fd, lineFirstPoints, 2000);
    DetectMoveXy(x, info.endY - offset.y, (float)speed);
    struct timeval lineStartTime;
    gettimeofday(&lineStartTime, NULL);
    unsigned long long lineStartMs = 0;
    lineStartMs = (lineStartTime.tv_sec * 1000000 + lineStartTime.tv_usec) / 1000;
    while (appFuncBusy) {
        struct timeval now;
        gettimeofday(&now, NULL);
        unsigned long long nowMs = 0;
        nowMs = (now.tv_sec * 1000000 + now.tv_usec) / 1000;
        if (nowMs - lineLastMs >= (unsigned long long)interval) {
            lineLastMs = nowMs;
            char points[102400] = {0};
            struct timeval readTime;
            gettimeofday(&readTime, NULL);
            unsigned long long readMs = 0;
            readMs = (readTime.tv_sec * 1000000 + readTime.tv_usec) / 1000;
            if (AiServerGetPointCloud(fd, points, 2000) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:3870", "get point cloud fail\n");
                struct json_object *emptyCloud = json_object_new_array();
                snprintf(lineKey, sizeof(lineKey), "scan%d", lineCount);
                lineCount++;
                json_object_object_add(lineScan, lineKey, emptyCloud);
            } else {
                struct json_object *cloud = json_tokener_parse(points);
                logcImpl(1, "Control/AppFuncModule.c:3878", "pointCloud length =%d\n", json_object_array_length(cloud));
                for (int i = 0; json_object_array_length(cloud) > (size_t)i; i++) {
                    struct json_object *point = json_object_array_get_idx(cloud, i);
                    struct json_object *pointY = json_object_array_get_idx(point, 1);
                    int bedY = 0;
                    bedY = (int)(info.startY * 1000.0f + (float)((readMs - lineStartMs) * speed / 60) +
                                 (float)json_object_get_int(pointY));
                    json_object_set_int(pointY, bedY);
                }
                snprintf(lineKey, sizeof(lineKey), "scan%d", lineCount);
                json_object_object_add(lineScan, lineKey, cloud);
                lineCount++;
            }
        } else {
            usleep(500);
        }
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
    }
    if (appFuncBusy) {
        json_object_to_file_ext(FileManagerGetPointCloudScanFlowLinePointPath(), lineScan, 0);
    }
    json_object_put(lineScan);
    char cmd[128] = {0};
    snprintf(cmd, sizeof(cmd), "sync");
    char output[512] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:3918", "system fail! res = %s\n", output);
    }
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3922", "set ai server close flow fail\n");
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(25);
    }
    DetectMoveXy(0.0f, 0.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(0.2f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (appFuncBusy) {
        if (AiServerGetFlowDetectionNew(fd, FileManagerGetPointCloudScanFlowTablePointPath(),
                                        FileManagerGetPointCloudScanFlowLinePointPath(), result) != 0) {
            logcImpl(1, "Control/AppFuncModule.c:3950", "get select line fail\n");
            ret = 0;
            goto end;
        }
        ret = 0;
        goto end;
    }
end:
    if (AiServerSetPointCloudLevel(fd, 0) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3959", "set laser point cloud level fail\n");
    }
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3963", "set ai server close flow fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:3969", "ai flow detect quick end\n");
    return ret;
}

static int AiFlowImageDetect(char *imagePath, char *outPath, int wanted, FlowImage *images)
{
    logcImpl(1, "Control/AppFuncModule.c:3976", "ai flow detect img path = %s ,out img path = %s\n", imagePath,
             outPath);
    char output[2048];
    memset(output, 0, sizeof(output));
    char cmd[1024];
    memset(cmd, 0, sizeof(cmd));
    if (access(imagePath, F_OK) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:3984", "ai flow img %s no exist!!!\n", imagePath);
        return -1;
    }
    snprintf(cmd, sizeof(cmd), "%s %s %s",
             "yolo_attention --devicepath=%s --type=%s --user_data_dir=%s --result=%d --debug=%d", imagePath, outPath);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:3991", "ai flow detect cmd fail !!\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:3997", "ai flow detect res = \n%s\n", output);
    char *head = strstr(output, "Detect over");
    if (head == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:4000", "ai flow img detect result fail\n");
        return -1;
    }
    char *countText = strtok(&head[19], "\n");
    if (countText == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:4007", "get ai flow img detect result cnt error!!!\n");
        return -1;
    }
    int found = atoi(countText);
    if (found < 0) {
        logcImpl(2, "Control/AppFuncModule.c:4014", "ai flow detect no valid value\n");
        return -1;
    }
    char lines[found][512];
    __builtin_memset(lines, 0, sizeof(lines));
    for (int i = 0; i < found; i++) {
        char *line = strtok(NULL, "\n");
        if (line != NULL) {
            strcat(lines[i], line);
        } else {
            continue;
        }
    }
    int ret = found < wanted ? found : wanted;
    for (int i = 0; i < ret; i++) {
        int column = 0;
        char words[10][64];
        memset(words, 0, sizeof(words));
        char *word = strtok(lines[i], "\t");
        while (word != NULL) {
            strcat(words[column++], word);
            word = strtok(NULL, "\t");
        }
        images[i].index = atoi(words[1]);
        images[i].confidence = (float)atof(words[2]);
        images[i].x = (float)atof(words[3]);
        images[i].y = (float)atof(words[4]);
        images[i].w = (float)atof(words[5]);
        images[i].h = (float)atof(words[6]);
        images[i].value = (float)atof(words[7]);
    }
    return ret;
}

void SortFlowImages(FlowImage *images, int count)
{
    for (int end = count; end > 0; end--) {
        for (int i = 1; i < end; i++) {
            if (images[i - 1].y < images[i].y) {
                FlowImage image = {0};
                memcpy(&image, &images[i], sizeof(FlowImage));
                memcpy(&images[i], &images[i - 1], sizeof(FlowImage));
                memcpy(&images[i - 1], &image, sizeof(FlowImage));
            }
        }
    }
}

static int AdjustFlowPaGcodeParams(char *inputFilePath, char *outputFilePath, float originX, float originY, int tool)
{
    char line[1024] = {0};
    char changed[1024] = {0};
    char head[256] = {0};
    FILE *in = NULL;
    FILE *out = NULL;
    logcImpl(1, "Control/AppFuncModule.c:4090", "AdjustFlowPaGcodeParams inputFilePath=%s", inputFilePath);
    if (inputFilePath == NULL) {
        return -1;
    }
    in = fopen(inputFilePath, "r");
    if (in == NULL) {
        logcImpl(1, "Control/AppFuncModule.c:4099", "Error opening filePath=%s", inputFilePath);
        goto end;
    }
    char path[256] = {0};
    snprintf(path, sizeof(path), "/tmp/%s.tmp", "Auto_pressure_advance_mode.gcode");
    strncpy(outputFilePath, path, strlen(path));
    out = fopen(path, "w");
    if (in != NULL && out != NULL) {
        while (fgets(line, 1024, in) != NULL) {
            if (strstr(line, "M109 S") != NULL) {
                snprintf(changed, sizeof(changed), "M109 S%0.1lf\r\n", 220.0);
            } else if (strstr(line, "M190 S") != NULL) {
                snprintf(changed, sizeof(changed), "M190 S%0.1lf\r\n", 50.0);
            } else if (strstr(line, "M140 S") != NULL) {
                snprintf(changed, sizeof(changed), "M140 S%0.1lf\r\n", 50.0);
            } else if (strstr(line, "SET_VELOCITY_LIMIT ACCEL=") != NULL) {
                snprintf(changed, sizeof(changed), "SET_VELOCITY_LIMIT ACCEL=%0.0lf\r\n", 5000.0);
            } else if (strstr(line, "SET_VELOCITY_LIMIT ACCEL_TO_DECEL=") != NULL) {
                snprintf(changed, sizeof(changed), "SET_VELOCITY_LIMIT ACCEL_TO_DECEL=%0.0lf\r\n", 5000.0);
            } else if (strstr(line, ";TNumber") != NULL) {
                snprintf(changed, sizeof(changed), "T%d\r\n", tool);
            } else if (strstr(line, "; Flow Detection Photo Start x = ") != NULL) {
                float photoX;
                sscanf(line, "; Flow Detection Photo Start x = %f", &photoX);
                photoX += originX;
                snprintf(changed, sizeof(changed), "; Flow Detection Photo Start x = %.1f\r\n", photoX);
            } else if (strstr(line, "; Flow Detection Photo Start y = ") != NULL) {
                float photoY;
                sscanf(line, "; Flow Detection Photo Start y = %f", &photoY);
                photoY += originY;
                snprintf(changed, sizeof(changed), "; Flow Detection Photo Start y = %.1f\r\n", photoY);
            } else if (strstr(line, "; Flow Detection End y = ") != NULL) {
                float endY;
                sscanf(line, "; Flow Detection End y = %f", &endY);
                endY += originY;
                snprintf(changed, sizeof(changed), "; Flow Detection End y = %.1f\r\n", endY);
            } else if (strstr(line, ";G0 originX originY F30000") != NULL) {
                snprintf(changed, sizeof(changed), "G0 X%.1f Y%.1f F30000\r\n", originX, originY);
            } else if (strstr(line, ";G92 originX originY") != NULL) {
                snprintf(changed, sizeof(changed), "G92 X%.1f Y%.1f\r\n", originX, originY);
            } else {
                char *speed = strstr(line, "F10800");
                if (speed != NULL) {
                    int headLen = speed - line;
                    memcpy(head, line, headLen);
                    snprintf(changed, sizeof(changed), "%s F%d\r\n", head, 12000);
                } else {
                    strcpy(changed, line);
                }
            }
            fputs(changed, out);
            __builtin_memset(line, 0, sizeof(line));
            __builtin_memset(head, 0, sizeof(head));
            __builtin_memset(changed, 0, sizeof(changed));
        }
        if (in != NULL) {
            fclose(in);
        }
        if (out != NULL) {
            fclose(out);
        }
        return 0;
    }
end:
    if (in != NULL) {
        fclose(in);
    }
    if (out != NULL) {
        fclose(out);
    }
    return -1;
}

static int AiFlowDetectTakePhotoStep1(void)
{
    logcImpl(1, "Control/AppFuncModule.c:4177", "ai flow detect take photo step1 run");
    int ret = 0;
    FILE *file = NULL;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:4184", "laser no exists!!!\n");
        return ret;
    }
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    char *path = FileManagerGetDefaultAutoPressureAdvanceTestpadvancePath();
    file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:4217", "gcode file open failed = %s\n", path);
        goto end;
    }
    fseek(file, 0, SEEK_SET);
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:4225", "gcode file invalid = %s\n", path);
        goto end;
    }
end:
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:4232", "ai flow detect take photo step1 end\n");
    return ret;
}

static int AiFlowDetectTakePhotoStep2(int step)
{
    logcImpl(1, "Control/AppFuncModule.c:4243", "ai flow detect take photo step2 run");
    int ret = 0;
    int fd = -1;
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    char imagePath[256] = {0};
    int photo = 0;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:4255", "laser no exists!!!\n");
        return ret;
    }
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
    }
    char *path = FileManagerGetDefaultAutoPressureAdvanceTestpadvancePath();
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:4276", "gcode file open failed = %s\n", path);
        goto end;
    }
    FlowDetectInfo info = {0};
    ReadFlowDetectInfo(file, &info);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    x = (info.photoStartX - offset.x);
    y = (info.photoStartY - offset.y);
    z = offset.z;
    if (appFuncBusy) {
        fd = AppFuncModuleConnectAiServer();
        if (fd <= 0) {
            logcImpl(2, "Control/AppFuncModule.c:4305", "connect ai server fail\n");
            goto end;
        }
        if (AiServerSetLaserCoor(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:4311", "set laser coor fail\n");
            goto end;
        }
        AiServerSetLaserExposure(fd, 9000);
        AiServerSetLaserGain(fd, 1000);
    }
    DetectMoveZ((float)z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    while (appFuncBusy) {
        logcImpl(1, "Control/AppFuncModule.c:4333", "curLocationY=%lf\n", y);
        DetectMoveXy((float)x, (float)y, 12000.0f);
        APP_FUNC_WAIT_REPLY(500);
        y += info.interval;
        int fileSize = 0;
        if (appFuncBusy) {
            ret = AiServerSwitchFillLight(fd, 1);
            if (ret != 0) {
                logcImpl(2, "Control/AppFuncModule.c:4350", "open light fail\n");
                goto end;
            }
            ret = AiServerCreateIrImage(fd, 2, 3, &fileSize);
            if (ret != 0) {
                logcImpl(2, "Control/AppFuncModule.c:4356", "capture image fail\n");
                goto end;
            }
        }
        if (fileSize > 0 && appFuncBusy) {
            if (access(FileManagerGetAiImagePath(), F_OK) != 0) {
                char cmd[128] = {0};
                snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", FileManagerGetAiImagePath());
                char output[512] = {0};
                if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                    logcImpl(2, "Control/AppFuncModule.c:4370", "system fail! res = %s\n", output);
                }
            }
            snprintf(imagePath, sizeof(imagePath), "%s/%d-%s%d.jpg", FileManagerGetAiImagePath(), step, "FlowIrImage",
                     photo);
            logcImpl(1, "Control/AppFuncModule.c:4375", "%s\n", imagePath);
            ret = AiServerGetIrImage(fd, imagePath, fileSize);
            if (ret != 0) {
                logcImpl(1, "Control/AppFuncModule.c:4378", "get image fail\n");
                goto end;
            }
        }
        ret = AiServerSwitchFillLight(fd, 0);
        if (ret != 0) {
            logcImpl(2, "Control/AppFuncModule.c:4387", "open light fail\n");
            goto end;
        }
        photo++;
        if (y >= (info.endY - offset.y)) {
            break;
        }
    }
    DetectMoveXy(10.0f, 10.0f, 6000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(0.1f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    FlowImage images[6][15] = {0};
    FlowImage found[6][15] = {0};
    FlowNode nodes[6] = {0};
    long long start = AppFuncModuleNowMs();
    for (int i = 0; i <= 5; i++) {
        int count = 0;
        char output[256] = {0};
        __builtin_memset(imagePath, 0, sizeof(imagePath));
        snprintf(imagePath, sizeof(imagePath), "%s/%d-%s%d.jpg", FileManagerGetAiImagePath(), step, "FlowIrImage", i);
        snprintf(output, sizeof(output), "%s/%d-FlowDrawRect%d.jpg", FileManagerGetAiImagePath(), step, i);
        count = AiFlowImageDetect(imagePath, output, 10, images[i]);
        if (count > 0) {
            int kept = 0;
            for (int j = 0; j < count; j++) {
                logcImpl(1, "Control/AppFuncModule.c:4428", "[Flow]label:%d  scores:%0.5f  x:%0.2f\n",
                         images[i][j].index, images[i][j].confidence, images[i][j].y);
                memcpy(&found[i][kept], &images[i][j], sizeof(FlowImage));
                kept++;
            }
            float confidence = found[i][0].confidence;
            int best = 0;
            int bestIndex = found[i][0].index;
            for (int j = 0; j <= 5; j++) {
                if (found[i][j].index == 1) {
                    if (confidence <= found[i][j].confidence) {
                        confidence = found[i][j].confidence;
                        best = j;
                        bestIndex = 1;
                    }
                } else if (found[i][j].index == 0 && bestIndex != 1 && confidence <= found[i][j].confidence) {
                    confidence = found[i][j].confidence;
                    best = j;
                    bestIndex = 0;
                }
                logcImpl(1, "Control/AppFuncModule.c:4453", "[Flow][filter %d]label:%d  scores:%0.5f  x:%0.2f", i,
                         found[i][j].index, found[i][j].confidence, found[i][j].y);
            }
            nodes[i].index = best;
            nodes[i].score = confidence;
            nodes[i].label = bestIndex;
            continue;
        } else {
            continue;
        }
    }
    long long end = AppFuncModuleNowMs();
    logcImpl(1, "Control/AppFuncModule.c:4460", "[Flow]ai flow detect time = %lld ms", end - start);
    FlowNode best = {0};
    best.label = nodes[0].label;
    best.index = 0;
    best.score = nodes[0].score;
    int bestRow = 0;
    for (int i = 0; i <= 5; i++) {
        logcImpl(1, "Control/AppFuncModule.c:4468", "[Flow][best_node %d]index:%d  label:%d  scores:%0.5f \n", i,
                 nodes[i].index, nodes[i].label, nodes[i].score);
        if (nodes[i].label == 1) {
            if (nodes[i].score >= best.score) {
                best.score = nodes[i].score;
                best.index = nodes[i].index;
                bestRow = i;
                best.label = 1;
            }
        } else if (nodes[i].label == 0 && best.label != 1 && nodes[i].score >= best.score) {
            best.score = nodes[i].score;
            best.index = nodes[i].index;
            bestRow = i;
            best.label = 0;
        }
    }
    if (best.index <= 5) {
        best.pressureAdvance = flowPressureAdvances[bestRow][best.index];
    }
    logcImpl(1, "Control/AppFuncModule.c:4491", "[Flow]beset node_index=%d ,index=%d\n", bestRow, best.index);
    logcImpl(1, "Control/AppFuncModule.c:4492", "[Flow]beset pressure advance = %f\n", best.pressureAdvance);
    char text[256] = {0};
    snprintf(text, sizeof(text), "5 %d %0.3f", step, best.pressureAdvance);
    int len = strlen(text);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
    size_t size = len + 16;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
end:
    AiServerSetLaserExposure(fd, 1000);
    AiServerSetLaserGain(fd, 1000);
    ret = AiServerSwitchFillLight(fd, 0);
    if (ret != 0) {
        logcImpl(2, "Control/AppFuncModule.c:4507", "[machine test]open light fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:4512", "ai flow detect take photo single end\n");
    return ret;
}

static int AiFlowDetectNozzleCamStep1(void)
{
    logcImpl(1, "Control/AppFuncModule.c:4523", "ai flow detect take photo step1 run");
    int model = SaveFileGetSystemConfig().model;
    int ret = 0;
    FILE *file = NULL;
    if (model != 1013 && model != 1014 && model != 1016 && model != 1017 && model != 1018) {
        logcImpl(2, "Control/AppFuncModule.c:4531", "Not F008 machine, don't support nozzle cam flow detect !!!\n");
        return -1;
    }
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
    }
    DetectMoveZ(3.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveXy(160.0f, 350.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    char *path = FileManagerGetDefaultAutoPressureAdvanceTestpadvanceProductTestPath();
    char tmpPath[256] = {0};
    if (AdjustFlowPaGcodeParams(path, tmpPath, 8.0f, 5.0f, 0) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:4570", "AdjustFlowPaGcodeParams fail!!!\n");
        return ret;
    }
    file = fopen(tmpPath, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:4577", "gcode file open failed = %s\n", tmpPath);
        goto end;
    }
    fseek(file, 0, SEEK_SET);
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:4585", "gcode file invalid = %s\n", tmpPath);
        goto end;
    }
end:
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:4592", "ai flow detect take photo step1 end\n");
    return ret;
}

static int AiFlowDetectNozzleCamStep2(int step)
{
    logcImpl(1, "Control/AppFuncModule.c:4603", "ai flow detect take photo step2 run");
    int ret = 0;
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    int captured = 0;
    char cmd[256] = {0};
    char output[512] = {0};
    int tries = 0;
    char unusedPath[256] __attribute__((unused)) = {0};
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
    }
    logcImpl(1, "Control/AppFuncModule.c:4628", "AiFlowDetectTakePhotoRun BOX_NOZZLE_CLEAN 1");
    AppFuncModuleGcodeScript("BOX_NOZZLE_CLEAN");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P0 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P2 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    char gcode[64] = {0};
    snprintf(gcode, sizeof(gcode), "M109 S%d", 170);
    AppFuncModuleGcodeScript(gcode);
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M106 P0 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P2 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    logcImpl(1, "Control/AppFuncModule.c:4675", "AiFlowDetectTakePhotoRun BOX_NOZZLE_CLEAN 2");
    AppFuncModuleGcodeScript("BOX_NOZZLE_CLEAN");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    char tmpPath[256];
    snprintf(tmpPath, sizeof(tmpPath), "/tmp/%s.tmp", "Auto_pressure_advance_mode.gcode");
    FILE *file = fopen(tmpPath, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:4689", "gcode file open failed = %s\n", tmpPath);
        goto end;
    }
    FlowDetectInfo info = {0};
    ReadFlowDetectInfo(file, &info);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    x = (info.photoStartX - offset.x);
    y = (info.photoStartY - offset.y);
    z = offset.z;
    DetectMoveZ((float)z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    char rmCmd[128] = {0};
    snprintf(rmCmd, sizeof(rmCmd), "rm -rf %s/%s/*", FileManagerGetAiImagePath(), "flowdetect_img");
    char fileOutput[512] = {0};
    if (!SystemCmdGetOutput(rmCmd, fileOutput, sizeof(fileOutput))) {
        logcImpl(2, "Control/AppFuncModule.c:4729", "system fail! res = %s\n", fileOutput);
    }
    while (appFuncBusy) {
        printf("curLocationY=%lf\n", y);
        DetectMoveXy((float)x, (float)y, 12000.0f);
        APP_FUNC_WAIT_REPLY(500);
        y += info.interval;
        if (appFuncBusy) {
            if (captured == 0) {
                __builtin_memset(cmd, 0, sizeof(cmd));
                snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh on");
                if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                    logcImpl(2, "Control/AppFuncModule.c:4752", "nozzle cam power on fail !!\n");
                    goto end;
                }
            }
        retry:
            if (captured == 0) {
                sleep(5);
            } else {
                sleep(1);
            }
            char dir[512] = {0};
            snprintf(dir, sizeof(dir), "%s/%s/%s", FileManagerGetAiImagePath(), "flowdetect_img", "labels");
            if (access(dir, F_OK) != 0) {
                char mkdirCmd[128] = {0};
                snprintf(mkdirCmd, sizeof(mkdirCmd), "mkdir -p '%s/%s/%s'", FileManagerGetAiImagePath(),
                         "flowdetect_img", "labels");
                char mkdirOutput[512] = {0};
                if (!SystemCmdGetOutput(mkdirCmd, mkdirOutput, sizeof(mkdirOutput))) {
                    logcImpl(2, "Control/AppFuncModule.c:4776", "system fail! res = %s\n", mkdirOutput);
                }
                snprintf(mkdirCmd, sizeof(mkdirCmd), "mkdir -p '%s/%s/%s'", FileManagerGetAiImagePath(),
                         "flowdetect_img", "draw");
                if (!SystemCmdGetOutput(mkdirCmd, mkdirOutput, sizeof(mkdirOutput))) {
                    logcImpl(2, "Control/AppFuncModule.c:4781", "system fail! res = %s\n", mkdirOutput);
                }
            }
            __builtin_memset(cmd, 0, sizeof(cmd));
            snprintf(cmd, sizeof(cmd), "%s", "ai_capture 1");
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppFuncModule.c:4788", "ai capture cmd fail !! recount=%d\n", tries);
                if (tries++ > 3) {
                    goto end;
                }
                goto retry;
            }
            if (strstr(output, "flag = 0") != NULL) {
                logcImpl(1, "Control/AppFuncModule.c:4794", "ai capture get img success num=%d recount=%d\n", captured,
                         tries);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:4797", "ai capture return error !! recount=%d\n", tries);
                if (tries++ > 3) {
                    goto end;
                }
                goto retry;
            }
        }
        captured++;
        if (y >= (info.endY - offset.y)) {
            break;
        }
    }
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:4815", "nozzle cam power off fail !!\n");
    }
    DetectMoveXy(10.0f, 10.0f, 6000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(3.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    char mvCmd[256] = {0};
    snprintf(mvCmd, sizeof(mvCmd), "mkdir -p %s/flow_pa_test%d && mv %s/flowdetect_img/* %s/flow_pa_test%d",
             FileManagerGetAiImagePath(), step, FileManagerGetAiImagePath(), FileManagerGetAiImagePath(), step);
    logcImpl(1, "Control/AppFuncModule.c:4842", "ai mv_cmd=%s", mvCmd);
    if (!SystemCmdGetOutput(mvCmd, fileOutput, sizeof(fileOutput))) {
        logcImpl(2, "Control/AppFuncModule.c:4845", "system fail! res = %s\n", fileOutput);
    }
    long long start = AppFuncModuleNowMs();
    char imageDir[256] = {0};
    snprintf(imageDir, sizeof(imageDir), "%s/flow_pa_test%d/", FileManagerGetAiImagePath(), step);
    double pressureAdvance = AiDetectFlowImage(imageDir, "F008", FileManagerGetMntUDISKPath(), 1, 1);
    if (pressureAdvance > 0.0) {
        ret = 0;
        logcImpl(1, "Control/AppFuncModule.c:4854", "flowImgAiDetect2 result: pressureAdvance=%lf\n", pressureAdvance);
    } else {
        ret = -1;
        logcImpl(2, "Control/AppFuncModule.c:4858", "flowImgAiDetect2 fail:  pressureAdvance=%lf\n", pressureAdvance);
    }
    long long end = AppFuncModuleNowMs();
    logcImpl(1, "Control/AppFuncModule.c:4861", "[Flow]ai flow detect time = %lld ms", end - start);
    snprintf(output, sizeof(output), "1 %d %0.3f", step, pressureAdvance);
    int len = strlen(output);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6152, output, len);
    size_t size = len + 16;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
end:
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:4873", "nozzle cam power off fail !!\n");
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:4877", "ai flow detect take photo single end\n");
    return ret;
}

static int AiFlowRatioDetectTakePhotoStep1(double ratio)
{
    (void)ratio;
    logcImpl(1, "Control/AppFuncModule.c:4888", "AiFlowRatioDetectTakePhoto_step1 run");
    int ret = 0;
    return ret;
}

static int AiFlowRatioDetectTakePhotoStep2(int step)
{
    (void)step;
    logcImpl(1, "Control/AppFuncModule.c:4899", "AiFlowRatioDetectTakePhoto_step2 run");
    int ret = 0;
    return ret;
}

static int AiFlowEmDetect(char *imagePath, char *outPath, double flowRatio, int layers, char *materialName,
                          char *colorValue)
{
    logcImpl(1, "Control/AppFuncModule.c:4906", "ai flow EM detect img path = %s \n", imagePath);
    char output[3000] = {0};
    char cmd[1024] = {0};
    double ret = 0.0;
    if (access(imagePath, F_OK) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:4913", "ai flow EM img %s no exist!!!\n", imagePath);
        return -1;
    }
    long long start = AppFuncModuleNowMs();
    snprintf(
        cmd, sizeof(cmd),
        "EMdetection --path=%s --output=%s --model_gcode_flow_ratio=%f --model_gcode_layers=%d --material_name=%s --color_value=%s",
        imagePath, outPath, flowRatio, layers, materialName, colorValue);
    logcImpl(1, "Control/AppFuncModule.c:4918", "EM_detection detect_cmd=%s", cmd);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:4921", "ai flow EM detect cmd fail !!\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:4926", "ai flow EM detect res = \n%s\n", output);
    char *text = strstr(output, "em_value:");
    if (text == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:4930", "ai flow EM img detect result fail\n");
        return -1;
    }
    if (sscanf(text, "em_value: %lf", &ret) == 1) {
        logcImpl(1, "Control/AppFuncModule.c:4934", "em_value: %lf\n", ret);
    }
    long long end = AppFuncModuleNowMs();
    logcImpl(1, "Control/AppFuncModule.c:4937", "[Flow]ai flow EM detect time = %lld ms\n", end - start);
    return (int)ret;
}

static void *EmptyShotThread(void *arg)
{
    pthread_setname_np(pthread_self(), "AvoidOver");
    EventSignal *stop = arg;
    char cmd[256] = {0};
    char output[512] = {0};
    int fails = 0;
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "ai_capture 1");
    usleep(5000000);
    int photo = 0;
    subCameraAbnormal = 0;
    while (1) {
        if (appFuncBusy) {
            logcImpl(1, "Control/AppFuncModule.c:4958",
                     "[flow_pa][flow_em]AI_CAPTURE_CMD EmptyShotThread cmd=%s num=%d", cmd, photo);
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppFuncModule.c:4962",
                         "[flow_pa][flow_em]AvoidOverexposure Taking photo fail !! num=%d", photo);
                fails++;
            } else if (strstr(output, "flag = 0") != NULL) {
                logcImpl(1, "Control/AppFuncModule.c:4967",
                         "[flow_pa][flow_em]AvoidOverexposure Taking photo success !! num=%d", photo);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:4971",
                         "[flow_pa][flow_em]AvoidOverexposure Taking photo return error !! num=%d", photo);
                fails++;
            }
        }
        int event = stop->wait(stop, 2000);
        if (event != -1) {
            if (fails > 5) {
                subCameraAbnormal = 1;
            }
            logcImpl(
                1, "Control/AppFuncModule.c:4988",
                "[flow_pa][flow_em]AvoidOverexposureByEmptyShotThread received event: %d, fail_count: %d, subCameraAbnormal: %d",
                event, fails, subCameraAbnormal);
            break;
        }
        photo++;
    }
    return NULL;
}

static int AiFlowEmDetectRun(char showStages, double *result)
{
    logcImpl(1, "Control/AppFuncModule.c:5010", "ai flow Em detect take photo run");
    int model = SaveFileGetSystemConfig().model;
    int ret = -1;
    double flowRatio = 0.0;
    int layers = 0;
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    int photo = 0;
    char cmd[256] = {0};
    char output[512] = {0};
    int tries = 0;
    char emptyShotRunning = 0;
    EventSignal stop;
    pthread_t emptyShot;
    UpdataPara para = ShareStateGetUpdataPara();
    double maxX = (double)(para.stepperXMax / 100);
    double maxY __attribute__((unused)) = (double)(para.stepperYMax / 100);
    double maxZ __attribute__((unused)) = (double)(para.stepperZMax / 100);
    if (model != 1013 && model != 1014 && model != 1016 && model != 1017 && model != 1018) {
        logcImpl(2, "Control/AppFuncModule.c:5035",
                 "Not F008 machine, don't support nozzle cam flow detect !!!, model is %d\n", model);
        return -1;
    }
    AppFuncModuleSyncFlush();
    if (showStages != 0) {
        ShareStateSetPrepareStage(21);
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:5054", "flow_em detect G28 homing canceled by user");
            ret = -5;
            goto end;
        }
    }
    DetectMoveZ(5.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5072", "flow_em detect initial Z move (5mm) canceled by user");
        ret = -5;
        goto end;
    }
    MoveToExtrudePos();
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5116", "flow_em detect move to extrude position canceled by user");
        ret = -5;
        goto end;
    }
    if (RapidToTargetTemp((int)ShareStateGetPrintInfo()->fileExtruderTemp,
                          (int)ShareStateGetPrintInfo()->fileBedTemp) == -1) {
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:5127", "flow_em detect RapidToTargetTemp canceled by user");
            ret = -5;
            goto end;
        }
        logcImpl(2, "Control/AppFuncModule.c:5132", "flow_em detect RapidToTargetTemp failed");
        goto end;
    }
    char *path = ShareStateGetPrintInfo()->filePath;
    int tool = -1;
    TimeUtils *utils = TimeUtilsCreate();
    unsigned long long start = utils->nowMs(utils);
    char materialName[50];
    char colorValue[50];
    double value;
    ret = FlowEm_ExtractAndSetGcodeParams(path, (float)(maxX - 14.0), 4.0f, &flowRatio, &layers, &tool, materialName,
                                          colorValue, &value);
    unsigned long long end = utils->nowMs(utils);
    logcImpl(1, "Control/AppFuncModule.c:5147", "FlowEm_ExtractAndSetGcodeParams cost_time = %lld ms", end - start);
    TimeUtilsDestroy(utils);
    if (ret != 0) {
        logcImpl(2, "Control/AppFuncModule.c:5151", "flow_em parse gcode fail res=%d !!!\n", ret);
        goto end;
    }
    char gcode[64] = {0};
    if (tool != -1) {
        snprintf(gcode, sizeof(gcode), "T%d", tool);
        AppFuncModuleGcodeScript(gcode);
        logcImpl(1, "Control/AppFuncModule.c:5175", "FlowEm T command appFunModuleRun = %d", appFuncBusy);
        APP_FUNC_WAIT_REPLY(10000);
        logcImpl(1, "Control/AppFuncModule.c:5185", "FlowEm T command appFunModuleRun end");
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:5189", "flow_em detect T command step canceled by user");
            ret = -5;
            goto end;
        }
    }
    int fault = ShareStateGetDeviceState().fault.code;
    if (fault > 2830 && fault <= 2931) {
        logcImpl(2, "Control/AppFuncModule.c:5197", "FlowEm T command execution abnormal\n");
        ControllerSetPhase(3);
        AppPrintSetDevState(2);
        while (1) {
            if (AppFuncModuleGetCancel()) {
                logcImpl(2, "Control/AppFuncModule.c:5205", "FlowEm T command execution abnormal, cancel print");
                goto end;
            }
            if (ControllerGetPhase() == 4) {
                logcImpl(2, "Control/AppFuncModule.c:5210", "FlowEm T command execution abnormal, resume print");
                AppPrintSetDevState(1);
                ControllerSetPhase(1);
                break;
            }
            usleep(10000);
        }
    }
    logcImpl(2, "Control/AppFuncModule.c:5218", "FlowEm T command execution success\n");
    FlushAndCleanNozzle((int)ShareStateGetPrintInfo()->fileExtruderTemp);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5224", "flow_em detect FlushAndCleanNozzle canceled by user");
        ret = -5;
        goto end;
    }
    char tmpPath[256] = {0};
    snprintf(tmpPath, sizeof(tmpPath), "/tmp/%s.tmp", "Auto_Em.gcode");
    FILE *file = fopen(tmpPath, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:5235", "gcode file open failed = %s\n", tmpPath);
        goto end;
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(22);
    }
    fseek(file, 0, SEEK_SET);
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:5243", "gcode file invalid = %s\n", tmpPath);
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:5246", "flow_em detect draw flow line canceled by user");
            ret = -5;
        }
        goto end;
    }
    logcImpl(1, "Control/AppFuncModule.c:5252", "nozzle_cam_power appFunModuleRun = %d", appFuncBusy);
    if (appFuncBusy) {
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
        logcImpl(1, "Control/AppFuncModule.c:5257", "[flow_em]NOZ_CAM_PWR_OFF_CMD cmd=%s", cmd);
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppFuncModule.c:5261", "nozzle cam power off fail !!\n");
        }
        sleep(2);
        snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh on");
        logcImpl(1, "Control/AppFuncModule.c:5266", "[flow_em]NOZ_CAM_PWR_ON_CMD cmd=%s", cmd);
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppFuncModule.c:5270", "nozzle cam power on fail !!\n");
            goto end;
        }
    }
    logcImpl(1, "Control/AppFuncModule.c:5275", "nozzle_cam_power appFunModuleRun end");
    EventSignalInit(&stop);
    if (pthread_create(&emptyShot, NULL, EmptyShotThread, &stop) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:5281", "create AvoidOverexposureByEmptyShotThread error!");
        ret = -1;
        goto end;
    }
    emptyShotRunning = 1;
    logcImpl(1, "Control/AppFuncModule.c:5290", "AiFlowEmDetectTakePhotoRun BOX_NOZZLE_CLEAN 1");
    AppFuncModuleGcodeScript("BOX_NOZZLE_CLEAN");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5302", "flow_em detect first BOX_NOZZLE_CLEAN canceled by user");
        ret = -5;
        goto end;
    }
    AppFuncModuleGcodeScript("M106 P0 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5317", "flow_em detect open fan0 for cooldown canceled by user");
        ret = -5;
        goto end;
    }
    AppFuncModuleGcodeScript("M106 P2 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5331", "flow_em detect open fan2 for cooldown canceled by user");
        ret = -5;
        goto end;
    }
    char cooldownGcode[64] = {0};
    if (ShareStateGetPrintInfo()->fileExtruderTemp > 0.0) {
        snprintf(cooldownGcode, sizeof(cooldownGcode), "M109 S%0.1lf", 140.0);
    }
    AppFuncModuleGcodeScript(cooldownGcode);
    logcImpl(1, "Control/AppFuncModule.c:5343", "M109 down_temp appFunModuleRun = %d", appFuncBusy);
    APP_FUNC_WAIT_REPLY(10000);
    logcImpl(1, "Control/AppFuncModule.c:5351", "M109 down_temp appFunModuleRun end");
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5355", "flow_em detect wait nozzle cooldown (M109) canceled by user");
        ret = -5;
        goto end;
    }
    AppFuncModuleGcodeScript("M106 P0 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5369", "flow_em detect close fan0 after cooldown canceled by user");
        ret = -5;
        goto end;
    }
    AppFuncModuleGcodeScript("M106 P2 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5383", "flow_em detect close fan2 after cooldown canceled by user");
        ret = -5;
        goto end;
    }
    logcImpl(1, "Control/AppFuncModule.c:5389", "AiFlowEmDetectTakePhotoRun BOX_NOZZLE_CLEAN 2");
    AppFuncModuleGcodeScript("BOX_NOZZLE_CLEAN");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5401", "flow_em detect second BOX_NOZZLE_CLEAN canceled by user");
        ret = -5;
        goto end;
    }
    if (emptyShotRunning != 0) {
        stop.raise(&stop);
        logcImpl(1, "Control/AppFuncModule.c:5409", "[flow_em]signaling to exit emptyShotThread...");
        pthread_join(emptyShot, NULL);
        stop.destroy(&stop);
        emptyShotRunning = 0;
    }
    FlowDetectInfo info = {0};
    ReadFlowDetectInfo(file, &info);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    x = (info.photoStartX - offset.x);
    y = (info.photoStartY - offset.y);
    z = offset.z;
    DetectMoveZ((float)z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    char rmCmd[128] = {0};
    snprintf(rmCmd, sizeof(rmCmd), "rm -rf %s/%s/*", FileManagerGetAiImagePath(), "flowdetect_img");
    char fileOutput[512] = {0};
    if (!SystemCmdGetOutput(rmCmd, fileOutput, sizeof(fileOutput))) {
        logcImpl(2, "Control/AppFuncModule.c:5460", "system fail! res = %s\n", fileOutput);
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(24);
    }
    while (appFuncBusy) {
        printf("curLocationY=%lf\n", y);
        DetectMoveXy((float)x, (float)y, 12000.0f);
        APP_FUNC_WAIT_REPLY(500);
        y += info.interval;
        if (appFuncBusy) {
        retry:
            if (AppFuncModuleGetCancel()) {
                logcImpl(2, "Control/AppFuncModule.c:5485",
                         "flow_em detect AI_CAPTURE_CMD capture loop canceled by user");
                ret = -5;
                goto end;
            }
            sleep(2);
            char dir[512] = {0};
            snprintf(dir, sizeof(dir), "%s/%s/%s", FileManagerGetAiImagePath(), "flowdetect_img", "em_out");
            if (access(dir, F_OK) != 0) {
                char mkdirCmd[128] = {0};
                snprintf(mkdirCmd, sizeof(mkdirCmd), "mkdir -p '%s/%s/%s'", FileManagerGetAiImagePath(),
                         "flowdetect_img", "em_out");
                char mkdirOutput[512] = {0};
                if (!SystemCmdGetOutput(mkdirCmd, mkdirOutput, sizeof(mkdirOutput))) {
                    logcImpl(2, "Control/AppFuncModule.c:5500", "system fail! res = %s\n", mkdirOutput);
                }
            }
            __builtin_memset(cmd, 0, sizeof(cmd));
            snprintf(cmd, sizeof(cmd), "%s", "ai_capture 1");
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppFuncModule.c:5508", "[flow_em]ai capture cmd fail !! num=%d recount=%d\n",
                         photo, tries);
                snprintf(rmCmd, sizeof(rmCmd), "rm -rf %s/flowdetect_img/FlowIrImage%d.jpg",
                         FileManagerGetAiImagePath(), photo);
                logcImpl(1, "Control/AppFuncModule.c:5511", "[flow_em] rm_cmd=%s", rmCmd);
                if (!SystemCmdGetOutput(rmCmd, fileOutput, sizeof(fileOutput))) {
                    logcImpl(2, "Control/AppFuncModule.c:5515", "system fail! res = %s\n", fileOutput);
                }
                if (tries++ > 3) {
                    ret = -3;
                } else if (!subCameraAbnormal) {
                    goto retry;
                }
            } else if (strstr(output, "flag = 0") != NULL) {
                logcImpl(1, "Control/AppFuncModule.c:5530", "[flow_em]ai capture get img success num=%d recount=%d\n",
                         photo, tries);
            } else {
                logcImpl(2, "Control/AppFuncModule.c:5534", "[flow_em]ai capture return error !! num=%d recount=%d\n",
                         photo, tries);
                snprintf(rmCmd, sizeof(rmCmd), "rm -rf %s/flowdetect_img/FlowIrImage%d.jpg",
                         FileManagerGetAiImagePath(), photo);
                logcImpl(1, "Control/AppFuncModule.c:5537", "[flow_em] rm_cmd=%s", rmCmd);
                if (!SystemCmdGetOutput(rmCmd, fileOutput, sizeof(fileOutput))) {
                    logcImpl(2, "Control/AppFuncModule.c:5541", "system fail! res = %s\n", fileOutput);
                }
                if (tries++ > 3) {
                    ret = -3;
                } else if (!subCameraAbnormal) {
                    goto retry;
                }
            }
        }
        photo++;
        if (y >= (info.endY - offset.y)) {
            break;
        }
    }
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:5566", "nozzle cam power off fail !!\n");
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(25);
    }
    MoveToSafePos();
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5585", "flow_em detect MoveToSafePos canceled by user");
        ret = -5;
        goto end;
    }
    DetectMoveZ(3.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5601", "flow_em detect SendDetectMoveZGcode(3) canceled by user");
        ret = -5;
        goto end;
    }
    char mvCmd[256] = {0};
    snprintf(mvCmd, sizeof(mvCmd), "mkdir -p %s/flow_em_img && mv %s/flowdetect_img/* %s/flow_em_img",
             FileManagerGetAiImagePath(), FileManagerGetAiImagePath(), FileManagerGetAiImagePath());
    logcImpl(1, "Control/AppFuncModule.c:5610", "ai flow_em_img mv_cmd=%s", mvCmd);
    if (!SystemCmdGetOutput(mvCmd, fileOutput, sizeof(fileOutput))) {
        logcImpl(2, "Control/AppFuncModule.c:5613", "system fail! res = %s\n", fileOutput);
    }
    char imageDir[256] = {0};
    char outDir[256] = {0};
    snprintf(imageDir, sizeof(imageDir), "%s/%s/", FileManagerGetAiImagePath(), "flow_em_img");
    snprintf(outDir, sizeof(outDir), "%s/%s/%s/", FileManagerGetAiImagePath(), "flow_em_img", "em_out");
    double ratio = (double)AiFlowEmDetect(imageDir, outDir, flowRatio, layers, materialName, colorValue);
    if (ratio > 0.0) {
        *result = ratio;
        ret = 0;
        logcImpl(1, "Control/AppFuncModule.c:5626", "EM_detection result: em value=%lf\n", ratio);
        goto end;
    }
    if (ret != -3) {
        ret = -4;
    }
    logcImpl(2, "Control/AppFuncModule.c:5634", "EM_detection fail ret=%lf\n", ratio);
    goto end;
end:
    if (emptyShotRunning != 0) {
        stop.raise(&stop);
        logcImpl(1, "Control/AppFuncModule.c:5642",
                 "[flow_em]signaling to exit emptyShotThread from THREAD_RUN_CANCEL...");
        pthread_join(emptyShot, NULL);
        stop.destroy(&stop);
        emptyShotRunning = 0;
    }
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:5651", "nozzle cam power off fail !!\n");
    }
    logcImpl(1, "Control/AppFuncModule.c:5665", "ai flow detect take photo end\n");
    return ret;
}

static int AiFlowDetectCollect(AiControlPrefer *prefer, char showStages, double *result)
{
    logcImpl(1, "Control/AppFuncModule.c:5672", "ai flow detect take photo run collect img");
    int model = SaveFileGetSystemConfig().model;
    int ret = -1;
    double bedTemp = 0.0;
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    int photo = 0;
    char cmd[256] = {0};
    char output[512] = {0};
    int tries = 0;
    if (model != 1013 && model != 1014 && model != 1016 && model != 1017 && model != 1018) {
        logcImpl(2, "Control/AppFuncModule.c:5688", "Not F008 machine, don't support nozzle cam flow detect !!!\n");
        return -1;
    }
    AppFuncModuleSyncFlush();
    if (showStages != 0) {
        ShareStateSetPrepareStage(21);
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:5707", "flow_pa collect_img G28 homing canceled by user");
            ret = -4;
            goto end;
        }
    }
    DetectMoveZ(5.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5724", "flow_pa collect_img initial Z move (5mm) canceled by user");
        ret = -4;
        goto end;
    }
    DetectMoveXy(0.0f, 0.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5740", "flow_pa collect_img move to origin canceled by user");
        ret = -4;
        goto end;
    }
    DetectMoveZ(0.2f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5756", "flow_pa collect_img move to safe Z height canceled by user");
        ret = -4;
        goto end;
    }
    if (appFuncBusy) {
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh on");
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppFuncModule.c:5765", "nozzle cam power on fail !!\n");
            goto end;
        }
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5773", "flow_pa collect_img nozzle camera power-on canceled by user");
        ret = -4;
        goto end;
    }
    char *path = ShareStateGetPrintInfo()->filePath;
    int tool = -1;
    TimeUtils *utils = TimeUtilsCreate();
    unsigned long long start = utils->nowMs(utils);
    char materialName[50];
    char colorValue[50];
    double filePressureAdvance;
    ret = FlowPa_ExtractAndSetGcodeParams(prefer, path, 0.0f, 0.0f, &bedTemp, &tool, materialName, colorValue,
                                          &filePressureAdvance);
    unsigned long long end = utils->nowMs(utils);
    logcImpl(1, "Control/AppFuncModule.c:5787", "FlowPa_ExtractAndSetGcodeParams cost_time = %lld ms", end - start);
    TimeUtilsDestroy(utils);
    *result = filePressureAdvance;
    if (ret != 0) {
        logcImpl(2, "Control/AppFuncModule.c:5793", "flow_pa parse gcode fail res=%d !!!\n", ret);
        goto end;
    }
    char gcode[64] = {0};
    snprintf(gcode, sizeof(gcode), "M109 S%0.1lf", ShareStateGetPrintInfo()->fileExtruderTemp);
    AppFuncModuleGcodeScript(gcode);
    logcImpl(1, "Control/AppFuncModule.c:5801", "FlowPa M109 up_temp appFunModuleRun = %d", appFuncBusy);
    APP_FUNC_WAIT_REPLY(10000);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5814", "flow_pa collect_img wait nozzle heat (M109) canceled by user");
        ret = -4;
        goto end;
    }
    logcImpl(1, "Control/AppFuncModule.c:5818", "FlowPa M109 up_temp appFunModuleRun end");
    if (tool != -1) {
        snprintf(gcode, sizeof(gcode), "T%d", tool);
        AppFuncModuleGcodeScript(gcode);
        logcImpl(1, "Control/AppFuncModule.c:5824", "FlowPa T command appFunModuleRun = %d", appFuncBusy);
        APP_FUNC_WAIT_REPLY(10000);
        logcImpl(1, "Control/AppFuncModule.c:5834", "FlowPa T command appFunModuleRun end");
    }
    int fault = ShareStateGetDeviceState().fault.code;
    if (fault > 2830 && fault <= 2931) {
        logcImpl(2, "Control/AppFuncModule.c:5839", "FlowPa T command execution abnormal\n");
        ControllerSetPhase(3);
        AppPrintSetDevState(2);
        while (1) {
            if (AppFuncModuleGetCancel()) {
                logcImpl(2, "Control/AppFuncModule.c:5847", "FlowPa T command execution abnormal, cancel print");
                goto end;
            }
            if (ControllerGetPhase() == 4) {
                logcImpl(2, "Control/AppFuncModule.c:5852", "FlowPa T command execution abnormal, resume print");
                AppPrintSetDevState(1);
                ControllerSetPhase(1);
                break;
            }
            usleep(10000);
        }
    }
    logcImpl(2, "Control/AppFuncModule.c:5860", "FlowPa T command execution success\n");
    char tmpPath[256] = {0};
    snprintf(tmpPath, sizeof(tmpPath), "/tmp/%s.tmp", "Auto_pressure_advance_mode.gcode");
    FILE *file = fopen(tmpPath, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:5867", "gcode file open failed = %s\n", tmpPath);
        goto end;
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(22);
    }
    fseek(file, 0, SEEK_SET);
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:5875", "gcode file invalid = %s\n", tmpPath);
        goto end;
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5881", "flow_pa collect_img draw flow line canceled by user");
        ret = -4;
        goto end;
    }
    FlowDetectInfo info = {0};
    ReadFlowDetectInfo(file, &info);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    x = (info.photoStartX - offset.x);
    y = (info.photoStartY - offset.y);
    z = offset.z;
    DetectMoveZ((float)z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:5919", "flow_pa collect_img move to start Z height canceled by user");
        ret = -4;
        goto end;
    }
    char rmCmd[128] = {0};
    snprintf(rmCmd, sizeof(rmCmd), "rm -rf %s/%s/*", FileManagerGetAiImagePath(), "flowdetect_img");
    char rmOutput[512] = {0};
    if (!SystemCmdGetOutput(rmCmd, rmOutput, sizeof(rmOutput))) {
        logcImpl(2, "Control/AppFuncModule.c:5929", "system fail! res = %s\n", rmOutput);
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(24);
    }
    for (int i = 0; i <= 9; i++) {
        x = (info.photoStartX - offset.x);
        x += (info.xInterval * (float)i);
        y = (info.photoStartY - offset.y);
        while (appFuncBusy) {
            printf("curLocationY=%lf\n", y);
            DetectMoveXy((float)x, (float)y, 12000.0f);
            APP_FUNC_WAIT_REPLY(500);
            y += info.interval;
            if (appFuncBusy) {
            retryFirstPass:
                if (AppFuncModuleGetCancel()) {
                    logcImpl(2, "Control/AppFuncModule.c:5958",
                             "flow_pa collect_img AI_CAPTURE_CMD (first pass) canceled by user");
                    ret = -4;
                    goto end;
                }
                sleep(3);
                char dir[512] = {0};
                snprintf(dir, sizeof(dir), "%s/%s/%s", FileManagerGetAiImagePath(), "flowdetect_img", "labels");
                if (access(dir, F_OK) != 0) {
                    char mkdirCmd[128] = {0};
                    snprintf(mkdirCmd, sizeof(mkdirCmd), "mkdir -p '%s/%s/%s'", FileManagerGetAiImagePath(),
                             "flowdetect_img", "labels");
                    char mkdirOutput[512] = {0};
                    if (!SystemCmdGetOutput(mkdirCmd, mkdirOutput, sizeof(mkdirOutput))) {
                        logcImpl(2, "Control/AppFuncModule.c:5973", "system fail! res = %s\n", mkdirOutput);
                    }
                }
                __builtin_memset(cmd, 0, sizeof(cmd));
                snprintf(cmd, sizeof(cmd), "%s", "ai_capture 1");
                if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                    logcImpl(2, "Control/AppFuncModule.c:5980", "ai capture cmd fail !!\n");
                    if (tries++ > 3) {
                        goto end;
                    }
                    goto retryFirstPass;
                }
                if (strstr(output, "flag = 0") != NULL) {
                    logcImpl(1, "Control/AppFuncModule.c:5986", "ai capture get img success num=%d\n", photo);
                } else {
                    logcImpl(2, "Control/AppFuncModule.c:5989", "ai capture return error !!\n");
                    if (tries++ > 3) {
                        goto end;
                    }
                    goto retryFirstPass;
                }
            }
            photo++;
            if (y >= (info.endY - offset.y)) {
                break;
            }
        }
    }
    x = (info.photoStartX - offset.x);
    for (int i = 0; i <= 9; i++) {
        y = (info.photoStartY - offset.y);
        y += info.yInterval;
        x = (info.photoStartX - offset.x);
        x += (info.xInterval * (float)i);
        while (appFuncBusy) {
            printf("curLocationY=%lf\n", y);
            DetectMoveXy((float)x, (float)y, 12000.0f);
            APP_FUNC_WAIT_REPLY(500);
            y += info.interval;
            if (appFuncBusy) {
            retrySecondPass:
                sleep(3);
                char dir[512] = {0};
                snprintf(dir, sizeof(dir), "%s/%s/%s", FileManagerGetAiImagePath(), "flowdetect_img", "labels");
                if (access(dir, F_OK) != 0) {
                    char mkdirCmd[128] = {0};
                    snprintf(mkdirCmd, sizeof(mkdirCmd), "mkdir -p '%s/%s/%s'", FileManagerGetAiImagePath(),
                             "flowdetect_img", "labels");
                    char mkdirOutput[512] = {0};
                    if (!SystemCmdGetOutput(mkdirCmd, mkdirOutput, sizeof(mkdirOutput))) {
                        logcImpl(2, "Control/AppFuncModule.c:6039", "system fail! res = %s\n", mkdirOutput);
                    }
                }
                __builtin_memset(cmd, 0, sizeof(cmd));
                snprintf(cmd, sizeof(cmd), "%s", "ai_capture 1");
                if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                    logcImpl(2, "Control/AppFuncModule.c:6046", "ai capture cmd fail !!\n");
                    if (tries++ > 3) {
                        goto end;
                    }
                    goto retrySecondPass;
                }
                if (strstr(output, "flag = 0") != NULL) {
                    logcImpl(1, "Control/AppFuncModule.c:6052", "ai capture get img success num=%d\n", photo);
                } else {
                    logcImpl(2, "Control/AppFuncModule.c:6055", "ai capture return error !!\n");
                    if (tries++ > 3) {
                        goto end;
                    }
                    goto retrySecondPass;
                }
            }
            photo++;
            if (y >= (info.endY - offset.y + info.yInterval)) {
                break;
            }
        }
    }
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:6075", "nozzle cam power off fail !!\n");
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(25);
    }
    DetectMoveXy(10.0f, 10.0f, 6000.0f);
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(0.1f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
end:
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:6119", "nozzle cam power off fail !!\n");
    }
    logcImpl(1, "Control/AppFuncModule.c:6122", "ai flow detect take photo end\n");
    return ret;
}

int AppFuncModuleIsNozzleCameraExist(void)
{
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:6147", "nozzle camera homing (G28) canceled by user");
            return -2;
        }
    }
    MoveToExtrudePos();
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6163", "nozzle camera move to extrude position canceled by user");
        return -2;
    }
    char cmd[128];
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    logcImpl(1, "Control/AppFuncModule.c:6170", "IsNozzleCameraExist cmd=%s", cmd);
    char output[128];
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:6173", "nozzle cam power off fail !!\n");
        return -1;
    }
    sleep(2);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6179", "nozzle camera power-off wait canceled by user");
        return -2;
    }
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh on");
    logcImpl(1, "Control/AppFuncModule.c:6183", "IsNozzleCameraExist cmd=%s", cmd);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:6186", "nozzle cam power on fail !!\n");
        return -1;
    }
    sleep(2);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6194", "nozzle camera power-on wait canceled by user");
        return -2;
    }
    int ret = ShareStateGetDeviceState().cameraIsExist[1];
    logcImpl(1, "Control/AppFuncModule.c:6198", "IsNozzleCameraExist nozzle_camera_is_exist=%d", ret);
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    logcImpl(1, "Control/AppFuncModule.c:6202", "IsNozzleCameraExist cmd=%s", cmd);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:6205", "nozzle cam power off fail !!\n");
        return -1;
    }
    return ret;
}

static int AiFlowDetectRun(AiControlPrefer *prefer, char showStages, double *result)
{
    logcImpl(1, "Control/AppFuncModule.c:6216", "ai flow detect take photo run");
    int model = SaveFileGetSystemConfig().model;
    int ret = -1;
    double bedTemp = 0.0;
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    int photo = 0;
    char cmd[256] = {0};
    char output[512] = {0};
    int tries = 0;
    double pressureAdvance = -1.0;
    ThreadPool *pool = ThreadPoolCreate(4);
    ThreadTask **tasks = calloc(5, 4);
    char emptyShotRunning = 0;
    if (model != 1013 && model != 1014 && model != 1016 && model != 1017 && model != 1018) {
        logcImpl(2, "Control/AppFuncModule.c:6237",
                 "Not F008 machine, don't support nozzle cam flow detect !!!, model is %d\n",
                 SaveFileGetSystemConfig().model);
        free(tasks);
        return -1;
    }
    AppFuncModuleSyncFlush();
    if (showStages != 0) {
        ShareStateSetPrepareStage(21);
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:6256", "flow_pa detect G28 homing canceled by user");
            ret = -4;
            goto end;
        }
    }
    DetectMoveZ(5.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6273", "flow_pa detect initial Z move (5mm) canceled by user");
        ret = -4;
        goto end;
    }
    MoveToExtrudePos();
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6317", "flow_pa detect move to extrude position canceled by user");
        ret = -4;
        goto end;
    }
    if (RapidToTargetTemp((int)ShareStateGetPrintInfo()->fileExtruderTemp,
                          (int)ShareStateGetPrintInfo()->fileBedTemp) == -1) {
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:6328", "flow_pa detect RapidToTargetTemp canceled by user");
            ret = -4;
            goto end;
        }
        logcImpl(2, "Control/AppFuncModule.c:6333", "flow_pa detect RapidToTargetTemp failed");
        goto end;
    }
    char *path = ShareStateGetPrintInfo()->filePath;
    EventSignal stop;
    pthread_t emptyShot;
    int tool = -1;
    TimeUtils *utils = TimeUtilsCreate();
    unsigned long long start = utils->nowMs(utils);
    char materialName[50];
    char colorValue[50];
    double filePressureAdvance;
    ret = FlowPa_ExtractAndSetGcodeParams(prefer, path, -4.0f, -4.0f, &bedTemp, &tool, materialName, colorValue,
                                          &filePressureAdvance);
    unsigned long long end = utils->nowMs(utils);
    logcImpl(1, "Control/AppFuncModule.c:6348", "FlowPa_ExtractAndSetGcodeParams cost_time = %lld ms", end - start);
    TimeUtilsDestroy(utils);
    *result = filePressureAdvance;
    if (ret != 0) {
        logcImpl(2, "Control/AppFuncModule.c:6354", "flow_pa parse gcode fail res=%d !!!\n", ret);
        goto end;
    }
    char gcode[64] = {0};
    if (tool != -1) {
        snprintf(gcode, sizeof(gcode), "T%d", tool);
        AppFuncModuleGcodeScript(gcode);
        logcImpl(1, "Control/AppFuncModule.c:6378", "FlowPa T command appFunModuleRun = %d", appFuncBusy);
        APP_FUNC_WAIT_REPLY(10000);
        logcImpl(1, "Control/AppFuncModule.c:6388", "FlowPa T command appFunModuleRun end");
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:6391", "flow_pa detect T command step canceled by user");
            ret = -4;
            goto end;
        }
    }
    int fault = ShareStateGetDeviceState().fault.code;
    if (fault > 2830 && fault <= 2931) {
        logcImpl(2, "Control/AppFuncModule.c:6399", "FlowPa T command execution abnormal\n");
        ControllerSetPhase(3);
        AppPrintSetDevState(2);
        while (1) {
            if (AppFuncModuleGetCancel()) {
                logcImpl(2, "Control/AppFuncModule.c:6407", "FlowPa T command execution abnormal, cancel print");
                goto end;
            }
            if (ControllerGetPhase() == 4) {
                logcImpl(2, "Control/AppFuncModule.c:6412", "FlowPa T command execution abnormal, resume print");
                AppPrintSetDevState(1);
                ControllerSetPhase(1);
                break;
            }
            usleep(10000);
        }
    }
    logcImpl(2, "Control/AppFuncModule.c:6420", "FlowPa T command execution success\n");
    FlushAndCleanNozzle((int)ShareStateGetPrintInfo()->fileExtruderTemp);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6426", "flow_pa detect FlushAndCleanNozzle canceled by user");
        ret = -4;
        goto end;
    }
    char tmpPath[256] = {0};
    snprintf(tmpPath, sizeof(tmpPath), "/tmp/%s.tmp", "Auto_pressure_advance_mode.gcode");
    FILE *file = fopen(tmpPath, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:6436", "gcode file open failed = %s\n", tmpPath);
        goto end;
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(22);
    }
    fseek(file, 0, SEEK_SET);
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:6444", "gcode file invalid = %s\n", tmpPath);
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:6448", "flow_pa detect draw flow line canceled by user");
            ret = -4;
        }
        goto end;
    }
    if (appFuncBusy) {
        __builtin_memset(cmd, 0, sizeof(cmd));
        snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
        logcImpl(1, "Control/AppFuncModule.c:6458", "[flow_pa]NOZ_CAM_PWR_OFF_CMD cmd=%s", cmd);
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppFuncModule.c:6462", "nozzle cam power off fail !!\n");
        }
        sleep(2);
        snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh on");
        logcImpl(1, "Control/AppFuncModule.c:6467", "[flow_pa]NOZ_CAM_PWR_ON_CMD cmd=%s", cmd);
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/AppFuncModule.c:6471", "nozzle cam power on fail !!\n");
            goto end;
        }
    }
    EventSignalInit(&stop);
    if (pthread_create(&emptyShot, NULL, EmptyShotThread, &stop) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:6481", "create AvoidOverexposureByEmptyShotThread error!");
        ret = -1;
        goto end;
    }
    emptyShotRunning = 1;
    logcImpl(1, "Control/AppFuncModule.c:6490", "AiFlowDetectTakePhotoRun BOX_NOZZLE_CLEAN 1");
    AppFuncModuleGcodeScript("BOX_NOZZLE_CLEAN");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6502", "flow_pa detect first BOX_NOZZLE_CLEAN canceled by user");
        ret = -4;
        goto end;
    }
    AppFuncModuleGcodeScript("M106 P0 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6517", "flow_pa detect open fan0 for cooldown canceled by user");
        ret = -4;
        goto end;
    }
    AppFuncModuleGcodeScript("M106 P2 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6531", "flow_pa detect open fan2 for cooldown canceled by user");
        ret = -4;
        goto end;
    }
    char cooldownGcode[64] = {0};
    if (ShareStateGetPrintInfo()->fileExtruderTemp > 0.0) {
        snprintf(cooldownGcode, sizeof(cooldownGcode), "M109 S%0.1lf", 140.0);
    }
    AppFuncModuleGcodeScript(cooldownGcode);
    APP_FUNC_WAIT_REPLY(10000);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6552", "flow_pa detect wait nozzle cooldown (M109) canceled by user");
        ret = -4;
        goto end;
    }
    AppFuncModuleGcodeScript("M106 P0 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6566", "flow_pa detect close fan0 after cooldown canceled by user");
        ret = -4;
        goto end;
    }
    AppFuncModuleGcodeScript("M106 P2 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6580", "flow_pa detect close fan2 after cooldown canceled by user");
        ret = -4;
        goto end;
    }
    logcImpl(1, "Control/AppFuncModule.c:6586", "AiFlowDetectTakePhotoRun BOX_NOZZLE_CLEAN 2");
    AppFuncModuleGcodeScript("BOX_NOZZLE_CLEAN");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6598", "flow_pa detect second BOX_NOZZLE_CLEAN canceled by user");
        ret = -4;
        goto end;
    }
    if (emptyShotRunning != 0) {
        stop.raise(&stop);
        logcImpl(1, "Control/AppFuncModule.c:6606", "signaling to exit emptyShotThread...");
        pthread_join(emptyShot, NULL);
        stop.destroy(&stop);
        emptyShotRunning = 0;
    }
    FlowDetectInfo info = {0};
    ReadFlowDetectInfo(file, &info);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    x = (info.photoStartX - offset.x);
    y = (info.photoStartY - offset.y);
    z = offset.z;
    DetectMoveZ((float)z, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (AppFuncModuleGetCancel()) {
        logcImpl(2, "Control/AppFuncModule.c:6644", "flow_pa detect move to start Z height canceled by user");
        ret = -4;
        goto end;
    }
    char rmCmd[128] = {0};
    snprintf(rmCmd, sizeof(rmCmd), "rm -rf %s/%s/*", FileManagerGetAiImagePath(), "flowdetect_img");
    char fileOutput[512] = {0};
    if (!SystemCmdGetOutput(rmCmd, fileOutput, sizeof(fileOutput))) {
        logcImpl(2, "Control/AppFuncModule.c:6654", "system fail! res = %s\n", fileOutput);
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(24);
    }
    while (appFuncBusy) {
        if (AppFuncModuleGetCancel()) {
            logcImpl(2, "Control/AppFuncModule.c:6662", "flow_pa detect scanning model canceled by user");
            ret = -4;
            goto end;
        }
        logcImpl(1, "Control/AppFuncModule.c:6667", "[flow_pa]ai capture num=%d curLocationX=%lf curLocationY=%lf",
                 photo, x, y);
        DetectMoveXy((float)x, (float)y, 12000.0f);
        APP_FUNC_WAIT_REPLY(500);
        y += info.interval;
        if (appFuncBusy) {
            if (!subCameraAbnormal) {
            retry:
                if (photo == 0 && tries == 0) {
                    snprintf(cmd, sizeof(cmd), "%s", "ai_capture 1");
                    logcImpl(1, "Control/AppFuncModule.c:6687", "[flow_pa]AI_CAPTURE_CMD empty cmd=%s num=%d", cmd,
                             photo);
                    for (int i = 0; i <= 2; i++) {
                        SystemCmdGetOutput(cmd, output, sizeof(output));
                    }
                    snprintf(cmd, sizeof(cmd), "rm -rf %s/%s/*", FileManagerGetAiImagePath(), "flowdetect_img");
                    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                        logcImpl(2, "Control/AppFuncModule.c:6693", "system fail! res = %s\n", output);
                    }
                }
                char dir[512] = {0};
                snprintf(dir, sizeof(dir), "%s/%s/%s", FileManagerGetAiImagePath(), "flowdetect_img", "labels");
                if (access(dir, F_OK) != 0) {
                    char mkdirCmd[128] = {0};
                    snprintf(mkdirCmd, sizeof(mkdirCmd), "mkdir -p '%s/%s/%s'", FileManagerGetAiImagePath(),
                             "flowdetect_img", "labels");
                    char mkdirOutput[512] = {0};
                    if (!SystemCmdGetOutput(mkdirCmd, mkdirOutput, sizeof(mkdirOutput))) {
                        logcImpl(2, "Control/AppFuncModule.c:6709", "system fail! res = %s\n", mkdirOutput);
                    }
                    snprintf(mkdirCmd, sizeof(mkdirCmd), "mkdir -p '%s/%s/%s'", FileManagerGetAiImagePath(),
                             "flowdetect_img", "draw");
                    if (!SystemCmdGetOutput(mkdirCmd, mkdirOutput, sizeof(mkdirOutput))) {
                        logcImpl(2, "Control/AppFuncModule.c:6714", "system fail! res = %s\n", mkdirOutput);
                    }
                }
                __builtin_memset(cmd, 0, sizeof(cmd));
                snprintf(cmd, sizeof(cmd), "%s", "ai_capture 1");
                logcImpl(1, "Control/AppFuncModule.c:6719", "[flow_pa]AI_CAPTURE_CMD cmd=%s num=%d", cmd, photo);
                if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                    logcImpl(2, "Control/AppFuncModule.c:6722", "[flow_pa]ai capture cmd fail !! num=%d recount=%d\n",
                             photo, tries);
                    snprintf(rmCmd, sizeof(rmCmd), "rm -rf %s/flowdetect_img/FlowIrImage%d.jpg",
                             FileManagerGetAiImagePath(), photo);
                    logcImpl(1, "Control/AppFuncModule.c:6725", "[flow_pa] rm_cmd=%s", rmCmd);
                    if (!SystemCmdGetOutput(rmCmd, fileOutput, sizeof(fileOutput))) {
                        logcImpl(2, "Control/AppFuncModule.c:6728", "system fail! res = %s\n", fileOutput);
                    }
                    tries++;
                    if (tries > 2) {
                        ret = -2;
                        if (tasks[photo] != NULL) {
                            free(tasks[photo]);
                            tasks[photo] = NULL;
                        }
                    } else {
                        goto retry;
                    }
                } else if (strstr(output, "flag = 0") != NULL) {
                    logcImpl(1, "Control/AppFuncModule.c:6744",
                             "[flow_pa]ai capture get img success num=%d recount=%d\n", photo, tries);
                    char captureDir[256] = {0};
                    snprintf(captureDir, sizeof(captureDir), "%s/flowdetect_img", FileManagerGetAiImagePath());
                    int number = SystemCmdGetLastFileNumber(captureDir);
                    char mvCmd[256] = {0};
                    snprintf(
                        mvCmd, sizeof(mvCmd),
                        "mkdir -p %s/flow_pa_img/labels && mv %s/flowdetect_img/FlowIrImage%d.jpg %s/flow_pa_img/FlowIrImage%d.jpg",
                        FileManagerGetAiImagePath(), FileManagerGetAiImagePath(), number, FileManagerGetAiImagePath(),
                        photo);
                    logcImpl(1, "Control/AppFuncModule.c:6752", "ai flow_pa_img mv_cmd=%s", mvCmd);
                    if (!SystemCmdGetOutput(mvCmd, fileOutput, sizeof(fileOutput))) {
                        logcImpl(2, "Control/AppFuncModule.c:6755", "system fail! res = %s\n", fileOutput);
                    }
                    tasks[photo] = ThreadTaskCreate();
                    FlowImageJob *job = malloc(sizeof(FlowImageJob));
                    snprintf(job->imagePath, 256, "%s/%s/FlowIrImage%d.jpg", FileManagerGetAiImagePath(), "flow_pa_img",
                             photo);
                    strcpy(job->type, "F008");
                    strcpy(job->userDataDir, FileManagerGetMntUDISKPath());
                    job->result = 0;
                    job->debug = 0;
                    if (photo != 4) {
                        pool->submit(pool, AiDetectFlowImageJob, job, photo, tasks[photo]);
                    } else {
                        job->result = 1;
                        pool->submit(pool, AiDetectFlowImageJob, job, photo, tasks[photo]);
                    }
                } else {
                    logcImpl(2, "Control/AppFuncModule.c:6774",
                             "[flow_pa]ai capture return error !! num=%d recount=%d\n", photo, tries);
                    snprintf(rmCmd, sizeof(rmCmd), "rm -rf %s/flowdetect_img/FlowIrImage%d.jpg",
                             FileManagerGetAiImagePath(), photo);
                    logcImpl(1, "Control/AppFuncModule.c:6777", "[flow_pa] rm_cmd=%s", rmCmd);
                    if (!SystemCmdGetOutput(rmCmd, fileOutput, sizeof(fileOutput))) {
                        logcImpl(2, "Control/AppFuncModule.c:6780", "system fail! res = %s\n", fileOutput);
                    }
                    tries++;
                    if (tries > 2) {
                        ret = -2;
                        if (tasks[photo] != NULL) {
                            free(tasks[photo]);
                            tasks[photo] = NULL;
                        }
                    } else {
                        goto retry;
                    }
                }
            } else {
                ret = -2;
                logcImpl(1, "Control/AppFuncModule.c:6799", "[flow_pa] subCameraAbnormal=%d", subCameraAbnormal);
            }
        }
        photo++;
        if (y >= (info.endY - offset.y)) {
            break;
        }
    }
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:6811", "nozzle cam power off fail !!\n");
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(25);
    }
    MoveToSafePos();
    APP_FUNC_WAIT_REPLY(500);
    DetectMoveZ(3.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(500);
    if (ret != -2) {
        for (int k = 0; k <= 4; k++) {
            if (tasks[k] == NULL) {
                logcImpl(2, "Control/AppFuncModule.c:6856", "[flow_pa]Promise %d is NULL, skipping...", k);
            } else {
                double *detected = tasks[k]->get(tasks[k]);
                logcImpl(1, "Control/AppFuncModule.c:6860", "[flow_pa]Result for pressureAdvance task %d: %f", k,
                         *detected);
                if (k == 4 && *detected >= 0.0) {
                    pressureAdvance = *detected;
                }
                free(detected);
                free(tasks[k]);
                tasks[k] = NULL;
            }
        }
    }
    if (pressureAdvance > 0.0) {
        *result = pressureAdvance;
        ret = 0;
        logcImpl(1, "Control/AppFuncModule.c:6876", "flow_pa result: pressureAdvance=%lf\n", pressureAdvance);
        goto end;
    }
    if (ret != -2) {
        ret = -3;
    }
    logcImpl(2, "Control/AppFuncModule.c:6884", "flow_pa fail ret=%lf\n", pressureAdvance);
    goto end;
end:
    if (emptyShotRunning != 0) {
        stop.raise(&stop);
        logcImpl(1, "Control/AppFuncModule.c:6892", "signaling to exit emptyShotThread from THREAD_RUN_CANCEL...");
        pthread_join(emptyShot, NULL);
        stop.destroy(&stop);
        emptyShotRunning = 0;
    }
    if (tasks != NULL) {
        logcImpl(1, "Control/AppFuncModule.c:6899", "flow_pa Freeing promises...");
        for (int i = 0; i <= 4; i++) {
            if (tasks[i] != NULL) {
                free(tasks[i]);
            }
        }
        free(tasks);
        tasks = NULL;
    }
    if (pool != NULL) {
        logcImpl(1, "Control/AppFuncModule.c:6910", "flow_pa Destroying pool...");
        pool->destroy(pool);
        pool = NULL;
    }
    __builtin_memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "%s", "nozzle_cam_power.sh off");
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:6919", "nozzle cam power off fail !!\n");
    }
    logcImpl(1, "Control/AppFuncModule.c:6922", "ai flow detect take photo end\n");
    return ret;
}

static int LaserCalibrate(void)
{
    logcImpl(1, "Control/AppFuncModule.c:6934", "laser calibration run\n");
    int ret = -1;
    int fd = -1;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:6941", "laser no exists\n");
        return ret;
    }
    AppFuncModuleSyncFlush();
    ConfigAnlLaserOffset offset = AppFuncModuleReadStickerOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 7.0f;
        offset.y = 168.0f;
        offset.z = 1.0f;
    }
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:6960", "connect ai server fail\n");
        goto end;
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
    }
    if (appFuncBusy) {
        if (AiServerCloseFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:6991", "set ai server close flow fail\n");
            goto end;
        }
        if (AiServerSwitchFillLight(fd, 0) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:6996", "set ai server close light fail\n");
            goto end;
        }
    }
    int tries = 0;
    float y = offset.y;
    while (appFuncBusy) {
        DetectMoveXy(offset.x, y, 8000.0f);
        APP_FUNC_WAIT_REPLY(10000);
        DetectMoveZ(offset.z, 600.0f);
        APP_FUNC_WAIT_REPLY(10000);
        usleep(200000);
        if (tries++ > 10) {
            logcImpl(1, "Control/AppFuncModule.c:7024", "set ai server calibration fail\n");
            ret = -1;
            goto end;
        }
        if (AiServerSetLaserCaliStep(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7031", "set ai server calibration step 1 fail\n");
            if (tries <= 4) {
                y += (float)((double)(tries + 1) * 0.1);
            } else {
                y -= (float)((double)(tries + 5) * 0.1);
            }
        } else {
            usleep(200000);
            DetectMoveZ(offset.z + 2.0f, 600.0f);
            APP_FUNC_WAIT_REPLY(10000);
            usleep(100000);
            if (AiServerSetLaserCaliStep(fd, 2) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:7051", "set ai server calibration step 2 fail\n");
            } else {
                ret = 0;
                break;
            }
        }
        usleep(10000);
    }
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(0.2f, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
end:
    if (fd != 0) {
        close(fd);
    }
    logcImpl(1, "Control/AppFuncModule.c:7079", "laser calibration end\n");
    return ret;
}

static int LaserScanBed(void)
{
    int ret = -1;
    int columns = 0;
    int rows = 0;
    int fd = -1;
    int speed = 1200;
    int interval = 250;
    double scanTime = 0.0;
    double width = 0.0;
    double height = 0.0;
    double area = 0.0;
    logcImpl(1, "Control/AppFuncModule.c:7108", "laser quick scanning table run\n");
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:7113", "laser no exists\n");
        return ret;
    }
    AppFuncModuleSyncFlush();
    FlowDetectInfo info = {0};
    GcodePointGetRange(&info.endX, &info.endY, &info.startX, &info.startY);
    width = (info.endX - info.startX);
    height = (info.endY - info.startY);
    area = width * height;
    logcImpl(1, "Control/AppFuncModule.c:7126", "max_x = %f, max_y = %f, min_x = %f, min_y = %f  area=%lf", info.endX,
             info.endY, info.startX, info.startY, area);
    if (info.endX == info.startX || info.endY == info.startY) {
        logcImpl(2, "Control/AppFuncModule.c:7129", "gocde model size error !!!\n");
        return ret;
    }
    columns = (int)((info.endX - info.startX) / 30.0f + 1.0f);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x == 0.0f || offset.y == 0.0f) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    logcImpl(1, "Control/AppFuncModule.c:7142", "laserCfg, x_offset = %f, y_offset = %f, z_offset = %f\n", offset.x,
             offset.y, offset.z);
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        APP_FUNC_WAIT_REPLY(10000);
    }
    if (appFuncBusy) {
        fd = AppFuncModuleConnectAiServer();
        if (fd <= 0) {
            logcImpl(2, "Control/AppFuncModule.c:7162", "connect ai server fail\n");
            goto end;
        }
        if (AiServerSetLaserCoor(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7171", "set laser coor fail\n");
            goto end;
        }
        if (AiServerCloseFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7176", "set ai server open flow fail\n");
            goto end;
        }
        if (AiServerSwitchFillLight(fd, 0) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7181", "set ai server close light fail\n");
            goto end;
        }
        if (AiServerSetTakeOverModel(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7186", "set laser coor fail\n");
            goto end;
        }
        if (area <= 10000.0) {
            if (AiServerSetPointCloudLevel(fd, 2) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:7193", "set laser point cloud level fail\n");
                goto end;
            }
            interval = 150;
        } else if (area <= 22500.0) {
            if (AiServerSetPointCloudLevel(fd, 2) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:7201", "set laser point cloud level fail\n");
                goto end;
            }
            interval = 200;
        } else if (AiServerSetPointCloudLevel(fd, 4) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7209", "set laser point cloud level fail\n");
            goto end;
        }
    }
    scanTime = height / (double)(speed / 60) * 1000.0;
    logcImpl(1, "Control/AppFuncModule.c:7216", "table scan_time = %0.2lf\n", scanTime);
    if (appFuncBusy) {
        int column = 0;
        float columnWidth = (info.endX - info.startX) / (float)columns;
        rows = (int)((info.endY - info.startY) * 1000.0f / (float)(interval * (speed / 60)) + 4.0f);
        logcImpl(1, "Control/AppFuncModule.c:7225", "detectNumX = %d, detectNumY = %d\n", columns, rows);
        float x = info.startX - offset.x + 15.0f;
        float y = info.startY - offset.y;
        float z = offset.z;
        int rounds = 0;
        int stored = 0;
        int scans = 0;
        char key[64] = {0};
        struct json_object *tableScan = json_object_new_object();
        DetectMoveZ(z + 10.0f, 600.0f);
        APP_FUNC_WAIT_REPLY(5000);
        DetectMoveXy(x, y, 12000.0f);
        APP_FUNC_WAIT_REPLY(5000);
        DetectMoveZ(z, 600.0f);
        APP_FUNC_WAIT_REPLY(5000);
        if (AiServerOpenFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7266", "set ai server open flow fail\n");
            goto end;
        }
        while (appFuncBusy) {
            int rowScans = 0;
            unsigned long long lastMs = 0;
            DetectMoveXy(x, y, 12000.0f);
            APP_FUNC_WAIT_REPLY(500);
            if (info.endY - offset.y >= (float)(ShareStateGetUpdataPara().stepperYMax / 100)) {
                y = (float)(ShareStateGetUpdataPara().stepperYMax / 100 - 1);
            } else {
                y = info.endY - offset.y;
            }
            logcImpl(1, "Control/AppFuncModule.c:7298",
                     "LaserScanningTableRun_Quick=>modelLocal.end_y=%f laserCfg.y_offset=%f devMaxSize.y=%d", info.endY,
                     offset.y, ShareStateGetUpdataPara().stepperYMax / 100);
            if (rowScans == 0) {
                char firstPoints[10240] = {0};
                AiServerGetPointCloud(fd, firstPoints, interval);
            }
            DetectMoveXy(x, y, (float)speed);
            struct timeval startTime;
            gettimeofday(&startTime, NULL);
            unsigned long long startMs = 0;
            startMs = (startTime.tv_sec * 1000000 + startTime.tv_usec) / 1000;
            while (appFuncBusy) {
                struct timeval now;
                gettimeofday(&now, NULL);
                unsigned long long nowMs = 0;
                nowMs = (now.tv_sec * 1000000 + now.tv_usec) / 1000;
                if (nowMs - lastMs >= (unsigned long long)interval && rowScans < rows) {
                    logcImpl(1, "Control/AppFuncModule.c:7321", "table[%d] Y_scan_count=%d\n", scans, rowScans);
                    rowScans++;
                    lastMs = nowMs;
                    char points[102400] = {0};
                    struct timeval readTime;
                    gettimeofday(&readTime, NULL);
                    unsigned long long readMs = 0;
                    readMs = (readTime.tv_sec * 1000000 + readTime.tv_usec) / 1000;
                    logcImpl(1, "Control/AppFuncModule.c:7332", "table[%d] read_ms=%ld\n", scans, readMs - startMs);
                    scans++;
                    if (AiServerGetPointCloud(fd, points, interval) != 0) {
                        logcImpl(2, "Control/AppFuncModule.c:7335", "get point cloud fail\n");
                        struct json_object *emptyCloud = json_object_new_array();
                        struct json_object *zeroPoint = json_object_new_array();
                        snprintf(key, sizeof(key), "table%d", stored);
                        json_object_array_add(zeroPoint, json_object_new_int(0));
                        json_object_array_add(zeroPoint, json_object_new_int(0));
                        json_object_array_add(zeroPoint, json_object_new_int(0));
                        json_object_array_add(emptyCloud, zeroPoint);
                        stored++;
                        json_object_object_add(tableScan, key, emptyCloud);
                    } else {
                        struct json_object *cloud = json_tokener_parse(points);
                        logcImpl(1, "Control/AppFuncModule.c:7349", "pointCloud length =%d\n",
                                 json_object_array_length(cloud));
                        for (int i = 0; json_object_array_length(cloud) > (size_t)i; i++) {
                            struct json_object *point = json_object_array_get_idx(cloud, i);
                            struct json_object *pointX = json_object_array_get_idx(point, 0);
                            int bedX = (int)((offset.x + x) * 1000.0f - (float)json_object_get_int(pointX));
                            json_object_set_int(pointX, bedX);
                            struct json_object *pointY = json_object_array_get_idx(point, 1);
                            int bedY = 0;
                            bedY = (int)(info.startY * 1000.0f + (float)((readMs - startMs) * speed / 60) - 10000.0f);
                            json_object_set_int(pointY, bedY);
                        }
                        snprintf(key, sizeof(key), "table%d", stored);
                        json_object_object_add(tableScan, key, cloud);
                        stored++;
                    }
                }
                if (rowScans >= rows) {
                    CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
                    if (reply.mtype != 0) {
                        break;
                    }
                }
                usleep(500);
            }
            rounds++;
            x += columnWidth;
            column++;
            if (info.startY - offset.y >= (float)(ShareStateGetUpdataPara().stepperYMax / 100)) {
                y = (float)(ShareStateGetUpdataPara().stepperYMax / 100 - 1);
            } else {
                y = info.startY - offset.y;
            }
            if (column >= columns || x > (float)(ShareStateGetUpdataPara().stepperXMax / 100)) {
                break;
            }
        }
        if (appFuncBusy) {
            json_object_to_file_ext(FileManagerGetPointCloudScanTablePointPath(), tableScan, 0);
        }
        json_object_put(tableScan);
        malloc_trim(0);
    }
    char cmd[128] = {0};
    snprintf(cmd, sizeof(cmd), "sync");
    char output[512] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:7432", "system fail! res = %s\n", output);
        goto end;
    }
end:
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:7440", "set ai server close flow fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    logcImpl(1, "Control/AppFuncModule.c:7444", "laser scanning table end");
    return ret;
}

static int FirstLayerDetect(char showStages)
{
    int ret = -1;
    int columns = 0;
    int rows = 0;
    int fd = -1;
    int speed = 1200;
    int interval = 250;
    int res = 0;
    double scanTime = 0.0;
    double width = 0.0;
    double height = 0.0;
    double area = 0.0;
    logcImpl(1, "Control/AppFuncModule.c:7466", "first layer detect run\n");
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:7471", "laser no exists\n");
        return ret;
    }
    AppFuncModuleSyncFlush();
    if (showStages != 0) {
        ShareStateSetPrepareStage(44);
    }
    FlowDetectInfo info = {0};
    GcodePointGetRange(&info.endX, &info.endY, &info.startX, &info.startY);
    width = (info.endX - info.startX);
    height = (info.endY - info.startY);
    area = width * height;
    logcImpl(1, "Control/AppFuncModule.c:7485", "max_x = %f, max_y = %f, min_x = %f, min_y = %f area=%lf", info.endX,
             info.endY, info.startX, info.startY, area);
    if (info.endX == info.startX || info.endY == info.startY) {
        logcImpl(2, "Control/AppFuncModule.c:7488", "gocde model size error !!!\n");
        return ret;
    }
    columns = (int)((info.endX - info.startX) / 30.0f + 1.0f);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x == 0.0f || offset.y == 0.0f) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    logcImpl(1, "Control/AppFuncModule.c:7502", "laserCfg, x_offset = %f, y_offset = %f, z_offset = %f \n", offset.x,
             offset.y, offset.z);
    if (appFuncBusy) {
        fd = AppFuncModuleConnectAiServer();
        if (fd <= 0) {
            logcImpl(2, "Control/AppFuncModule.c:7508", "connect ai server fail\n");
            goto end;
        }
        if (AiServerSetLaserCoor(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7517", "set laser coor fail\n");
            goto end;
        }
        if (AiServerSwitchFillLight(fd, 0) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7522", "set ai server close light fail\n");
            goto end;
        }
        if (AiServerSetTakeOverModel(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7527", "set laser coor fail\n");
            goto end;
        }
        if (area <= 10000.0) {
            if (AiServerSetPointCloudLevel(fd, 2) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:7534", "set laser point cloud level fail\n");
                goto end;
            }
            interval = 150;
        } else if (area <= 22500.0) {
            if (AiServerSetPointCloudLevel(fd, 2) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:7542", "set laser point cloud level fail\n");
                goto end;
            }
            interval = 200;
        } else if (AiServerSetPointCloudLevel(fd, 4) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7550", "set laser point cloud level fail\n");
            goto end;
        }
    }
    scanTime = height / (double)(speed / 60) * 1000.0;
    logcImpl(1, "Control/AppFuncModule.c:7556", "scan_time = %0.2lf\n", scanTime);
    if (appFuncBusy) {
        int column = 0;
        float columnWidth = (info.endX - info.startX) / (float)columns;
        rows = (int)((info.endY - info.startY) * 1000.0f / (float)(interval * (speed / 60)) + 4.0f);
        logcImpl(1, "Control/AppFuncModule.c:7564", "detectNumX = %d, detectNumY = %d\n", columns, rows);
        float x = info.startX - offset.x + 15.0f;
        float y = info.startY - offset.y;
        float z = offset.z;
        int rounds = 0;
        int stored = 0;
        int scans = 0;
        char key[64] = {0};
        struct json_object *layerScan = json_object_new_object();
        DetectMoveZ(z + 10.0f, 600.0f);
        APP_FUNC_WAIT_REPLY(5000);
        DetectMoveXy(x, y, 12000.0f);
        APP_FUNC_WAIT_REPLY(5000);
        DetectMoveZ(z, 600.0f);
        APP_FUNC_WAIT_REPLY(10000);
        if (AiServerOpenFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7603", "set ai server open flow fail\n");
            goto end;
        }
        while (appFuncBusy) {
            int rowScans = 0;
            unsigned long long lastMs = 0;
            DetectMoveXy(x, y, 12000.0f);
            APP_FUNC_WAIT_REPLY(500);
            if (info.endY - offset.y >= (float)(ShareStateGetUpdataPara().stepperYMax / 100)) {
                y = (float)(ShareStateGetUpdataPara().stepperYMax / 100 - 1);
            } else {
                y = info.endY - offset.y;
            }
            if (rowScans == 0) {
                char firstPoints[10240] = {0};
                AiServerGetPointCloud(fd, firstPoints, interval);
            }
            DetectMoveXy(x, y, (float)speed);
            struct timeval startTime;
            gettimeofday(&startTime, NULL);
            unsigned long long startMs = 0;
            startMs = (startTime.tv_sec * 1000000 + startTime.tv_usec) / 1000;
            while (appFuncBusy) {
                struct timeval now;
                gettimeofday(&now, NULL);
                unsigned long long nowMs = 0;
                nowMs = (now.tv_sec * 1000000 + now.tv_usec) / 1000;
                if (nowMs - lastMs >= (unsigned long long)interval && rowScans < rows) {
                    logcImpl(1, "Control/AppFuncModule.c:7658", "scan[%d] Y_scan_count=%d\n", scans, rowScans);
                    rowScans++;
                    lastMs = nowMs;
                    char points[102400] = {0};
                    struct timeval readTime;
                    gettimeofday(&readTime, NULL);
                    unsigned long long readMs = 0;
                    readMs = (readTime.tv_sec * 1000000 + readTime.tv_usec) / 1000;
                    logcImpl(1, "Control/AppFuncModule.c:7669", "scan[%d] read_ms=%ld\n", scans, readMs - startMs);
                    scans++;
                    if (AiServerGetPointCloud(fd, points, interval) != 0) {
                        logcImpl(2, "Control/AppFuncModule.c:7673", "get point cloud fail\n");
                        struct json_object *emptyCloud = json_object_new_array();
                        struct json_object *zeroPoint = json_object_new_array();
                        snprintf(key, sizeof(key), "scan%d", stored);
                        json_object_array_add(zeroPoint, json_object_new_int(0));
                        json_object_array_add(zeroPoint, json_object_new_int(0));
                        json_object_array_add(zeroPoint, json_object_new_int(0));
                        json_object_array_add(emptyCloud, zeroPoint);
                        stored++;
                        json_object_object_add(layerScan, key, emptyCloud);
                    } else {
                        struct json_object *cloud = json_tokener_parse(points);
                        logcImpl(1, "Control/AppFuncModule.c:7687", "pointCloud length =%d\n",
                                 json_object_array_length(cloud));
                        for (int i = 0; json_object_array_length(cloud) > (size_t)i; i++) {
                            struct json_object *point = json_object_array_get_idx(cloud, i);
                            struct json_object *pointX = json_object_array_get_idx(point, 0);
                            int bedX = (int)((offset.x + x) * 1000.0f - (float)json_object_get_int(pointX));
                            json_object_set_int(pointX, bedX);
                            struct json_object *pointY = json_object_array_get_idx(point, 1);
                            int bedY = 0;
                            bedY = (int)(info.startY * 1000.0f + (float)((readMs - startMs) * speed / 60) - 10000.0f);
                            json_object_set_int(pointY, bedY);
                        }
                        snprintf(key, sizeof(key), "scan%d", stored);
                        json_object_object_add(layerScan, key, cloud);
                        stored++;
                    }
                }
                if (rowScans >= rows) {
                    CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
                    if (reply.mtype != 0) {
                        break;
                    }
                }
                usleep(500);
            }
            x += columnWidth;
            rounds++;
            column++;
            if (info.startY - offset.y >= (float)(ShareStateGetUpdataPara().stepperYMax / 100)) {
                y = (float)(ShareStateGetUpdataPara().stepperYMax / 100 - 1);
            } else {
                y = info.startY - offset.y;
            }
            if (column >= columns || x > (float)(ShareStateGetUpdataPara().stepperXMax / 100)) {
                break;
            }
        }
        if (appFuncBusy) {
            json_object_to_file_ext(FileManagerGetPointCloudScanFirstLayerPointPath(), layerScan, 0);
        }
        json_object_put(layerScan);
        malloc_trim(0);
    }
    char cmd[128] = {0};
    snprintf(cmd, sizeof(cmd), "sync");
    char output[512] = {0};
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "Control/AppFuncModule.c:7770", "system fail! res = %s\n", output);
    }
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:7774", "set ai server close flow fail\n");
    }
    if (showStages != 0) {
        ShareStateSetPrepareStage(45);
    }
    AppFuncModuleGcodeScript("FIRST_FLOOR_PAUSE_POSITION");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    ret = AiServerGetFirstFloorDetectNew(fd, FileManagerGetPointCloudScanTablePointPath(),
                                         FileManagerGetPointCloudScanFirstLayerPointPath(),
                                         FileManagerGetPointCloudGcodeReductionPointPath(), &res);
    if (ret == 0) {
        if (res > 0) {
            logcImpl(1, "Control/AppFuncModule.c:7793", "GetAiServerFirstLayerNewResult abnormal", ret);
            ret = -1;
            goto end;
        }
        logcImpl(1, "Control/AppFuncModule.c:7796", "GetAiServerFirstLayerNewResult normal", ret);
        ret = 0;
        goto end;
    }
    logcImpl(2, "Control/AppFuncModule.c:7800", "GetAiServerFirstLayerNewResult fail res=%d\n", ret);
    ret = -1;
    goto end;
end:
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:7810", "set ai server close flow fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    logcImpl(1, "Control/AppFuncModule.c:7813", "first layer detect result = %d", ret);
    logcImpl(1, "Control/AppFuncModule.c:7814", "first layer detect end");
    return ret;
}

static int LaserOffsetCorrection(void)
{
    logcImpl(1, "Control/AppFuncModule.c:7826", "laser offset correction run\n");
    int ret = -1;
    int fd = -1;
    FILE *file = NULL;
    int corrections = 0;
    int shiftY = 0;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:7835", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    char cmd[128] = {0};
    snprintf(cmd, sizeof(cmd), "rm %s", FileManagerGetLaserOffsetInfoPath());
    system(cmd);
    char *path = FileManagerGetDefaultLaserOffsetCorrectionPath();
    file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:7875", "gcode file open failed = %s\n", path);
        goto end;
    }
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:7897", "gcode file invalid = %s\n", path);
        goto end;
    }
    GcodePointGetFirstLayer(FileManagerGetDefaultLaserOffsetCorrectionPath(), 1.0f);
    FlowDetectInfo info = {0};
    GcodePointGetRange(&info.endX, &info.endY, &info.startX, &info.startY);
    logcImpl(1, "Control/AppFuncModule.c:7906", "max_x = %f, max_y = %f, min_x = %f, min_y = %f", info.endX, info.endY,
             info.startX, info.startY);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    float x = 95.0f - offset.x;
    float y = 100.0f - offset.y;
    logcImpl(1, "Control/AppFuncModule.c:7923", "curLocationX = %f, curLocationY = %f", x, y);
    DetectMoveXy(x, y, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(offset.z, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:7942", "connect ai server fail\n");
        goto end;
    }
    if (AiServerSetLaserCoor(fd, 1) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:7948", "set laser coor fail\n");
        goto end;
    }
    if (AiServerSetPointCloudLevel(fd, 0) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:7953", "set laser point cloud level fail\n");
        goto end;
    }
    AiServerSetLaserExposure(fd, 1000);
    AiServerSetLaserGain(fd, 1000);
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:7963", "set ai server open flow fail\n");
        goto end;
    }
    int rounds = 0;
    int tries = 0;
    int shiftX = 0;
    while (1) {
        char points[102400] = {0};
        if (AiServerGetPointCloud(fd, points, 2000) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:7972", "get point cloud fail\n");
            goto end;
        } else {
            struct json_object *cloud = json_tokener_parse(points);
            logcImpl(1, "Control/AppFuncModule.c:7978", "pointCloud length = %d\n", json_object_array_length(cloud));
            json_object_to_file_ext(FileManagerGetPointCloudLaserOffsetCorrectionPointPath(), cloud, 2);
            ConfigAnlLaserOffset found = {0};
            AiServerGetLaserOffset(fd, cloud, FileManagerGetPointCloudGcodeReductionPointPath(), &found);
            logcImpl(1, "Control/AppFuncModule.c:8007", "laser offset correction, x = %f, y = %f, z = %f\n", found.x,
                     found.y, found.z);
            if (found.x > -8.0f && found.x < 8.0f && found.y > -8.0f && found.y < 8.0f) {
                struct json_object *offsetInfo = json_object_new_object();
                json_object_object_add(offsetInfo, "laser_offset_x",
                                       json_object_new_double((offset.x - found.x - (float)shiftX)));
                json_object_object_add(offsetInfo, "laser_offset_y",
                                       json_object_new_double((offset.y + found.y + (float)shiftY)));
                json_object_object_add(offsetInfo, "laser_offset_z", json_object_new_double(offset.z));
                json_object_to_file_ext(FileManagerGetLaserOffsetInfoPath(), offsetInfo, 2);
                json_object_put(offsetInfo);
                ret = 0;
                break;
            }
            tries++;
            if (tries > 2) {
                rounds++;
                if (rounds > 8) {
                    AppPrintSetFault(507, "laser offset correct fail", NULL, 0);
                    break;
                }
                tries = 0;
                if (corrections <= 1) {
                    shiftY += (corrections + 1) * 2;
                } else if (corrections <= 4) {
                    shiftY = 0;
                    shiftX += 2;
                } else {
                    if (corrections == 5) {
                        shiftX = 0;
                    }
                    shiftX -= 2;
                }
                corrections++;
                logcImpl(1, "Control/AppFuncModule.c:8041", "correctCount=%d\n", corrections);
                DetectMoveXy((float)shiftX + x, (float)shiftY + y, 6000.0f);
                while (1) {
                    CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
                    if (reply.mtype != 0) {
                        break;
                    }
                    if (!appFuncBusy) {
                        goto end;
                    }
                    usleep(10000);
                }
            }
        }
    }
    logcImpl(1, "Control/AppFuncModule.c:8055", "moveNum = %d, againNum = %d, stepValue = %d", rounds, tries, shiftX);
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(0.2f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            break;
        }
        usleep(10000);
    }
end:
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8076", "set ai server close flow fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:8082", "laser offset correction end\n");
    laserTestRunning = 0;
    appFuncBusy = 0;
    return ret;
}

int LaserOffsetCorrectionTwoPoint(void)
{
    logcImpl(1, "Control/AppFuncModule.c:8095", "laser offset correction two point run\n");
    int ret = -1;
    int fd = -1;
    FILE *file = NULL;
    int corrections = 0;
    int shiftY = 0;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:8104", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    char *path = FileManagerGetDefaultLaserOffsetCorrectionPath();
    file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:8139", "gcode file open failed = %s\n", path);
        goto end;
    }
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8144", "gcode file invalid = %s\n", path);
        goto end;
    }
    GcodePointGetFirstLayer(FileManagerGetDefaultLaserOffsetCorrectionPath(), 1.0f);
    FlowDetectInfo info = {0};
    GcodePointGetRange(&info.endX, &info.endY, &info.startX, &info.startY);
    logcImpl(1, "Control/AppFuncModule.c:8153", "max_x = %f, max_y = %f, min_x = %f, min_y = %f", info.endX, info.endY,
             info.startX, info.startY);
    char cmd[128] = {0};
    snprintf(cmd, sizeof(cmd), "rm %s", FileManagerGetLaserOffsetInfoPath());
    system(cmd);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    float x = 95.0f - offset.x;
    float y = 100.0f - offset.y;
    logcImpl(1, "Control/AppFuncModule.c:8173", "curLocationX = %f, curLocationY = %f", x, y);
    DetectMoveXy(x, y, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(offset.z, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:8192", "connect ai server fail\n");
        goto end;
    }
    if (AiServerSetLaserCoor(fd, 1) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8198", "set laser coor fail\n");
        goto end;
    }
    if (AiServerSetPointCloudLevel(fd, 0) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8203", "set laser point cloud level fail\n");
        goto end;
    }
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8209", "set ai server open flow fail\n");
        goto end;
    }
    int rounds = 0;
    int tries = 0;
    int shiftX = 0;
    while (1) {
        char pointsExp2000[102400] = {0};
        AiServerSetLaserExposure(fd, 2000);
        if (AiServerGetPointCloud(fd, pointsExp2000, 2000) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:8220", "get point cloud fail\n");
            goto end;
        }
        struct json_object *cloudExp2000 = json_tokener_parse(pointsExp2000);
        if (cloudExp2000 != NULL) {
            json_object_to_file_ext(FileManagerGetPointCloudLaserOffsetCorrectionPointExp2000Path(), cloudExp2000, 2);
            logcImpl(1, "Control/AppFuncModule.c:8228", "pointCloud exp2000 length = %d\n",
                     json_object_array_length(cloudExp2000));
        }
        char pointsExp1000[102400] = {0};
        AiServerSetLaserExposure(fd, 1000);
        if (AiServerGetPointCloud(fd, pointsExp1000, 2000) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:8235", "get point cloud fail\n");
            goto end;
        } else {
            struct json_object *cloudExp1000 = json_tokener_parse(pointsExp1000);
            if (cloudExp1000 != NULL) {
                json_object_to_file_ext(FileManagerGetPointCloudLaserOffsetCorrectionPointExp1000Path(), cloudExp1000,
                                        2);
                logcImpl(1, "Control/AppFuncModule.c:8242", "pointCloud exp1000 length = %d\n",
                         json_object_array_length(cloudExp1000));
            }
            ConfigAnlLaserOffset found = {0};
            if (AiServerGetLaserOffsetTwoPoint(fd, cloudExp1000, cloudExp2000, &found) != 0) {
                AppPrintSetFault(507, "laser offset correct fail", NULL, 0);
                break;
            }
            logcImpl(1, "Control/AppFuncModule.c:8251", "laser offset correction, x = %f, y = %f, z = %f\n", found.x,
                     found.y, found.z);
            if (found.x > -8.0f && found.x < 8.0f && found.y > -8.0f && found.y < 8.0f) {
                struct json_object *offsetInfo = json_object_new_object();
                json_object_object_add(offsetInfo, "laser_offset_x",
                                       json_object_new_double((offset.x - found.x - (float)shiftX)));
                json_object_object_add(offsetInfo, "laser_offset_y",
                                       json_object_new_double((offset.y + found.y + (float)shiftY)));
                json_object_object_add(offsetInfo, "laser_offset_z", json_object_new_double(offset.z));
                json_object_to_file_ext(FileManagerGetLaserOffsetInfoPath(), offsetInfo, 2);
                json_object_put(offsetInfo);
                ret = 0;
                break;
            }
            tries++;
            if (tries > 1) {
                rounds++;
                if (rounds > 4) {
                    AppPrintSetFault(507, "laser offset correct fail", NULL, 0);
                    break;
                }
                shiftX--;
                shiftY++;
                logcImpl(1, "Control/AppFuncModule.c:8275", "correctCount=%d\n", corrections++);
                DetectMoveXy((float)shiftX + x, (float)shiftY + y, 1200.0f);
                while (1) {
                    CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
                    if (reply.mtype != 0) {
                        break;
                    }
                    if (!appFuncBusy) {
                        goto end;
                    }
                    usleep(10000);
                }
            }
        }
    }
    logcImpl(1, "Control/AppFuncModule.c:8290", "moveNum = %d, againNum = %d, stepValue = %d correct_Y = %d", rounds,
             tries, shiftX, shiftY);
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(0.2f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            break;
        }
        usleep(10000);
    }
end:
    if (AiServerSetLaserExposure(fd, 1000) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8309", "set ai server close flow fail\n");
    }
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8313", "set ai server close flow fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:8319", "laser offset correction end\n");
    laserTestRunning = 0;
    appFuncBusy = 0;
    return ret;
}

int LaserOffsetCorrectionFine(void)
{
    logcImpl(1, "Control/AppFuncModule.c:8333", "laser offset correction run\n");
    int ret = -1;
    int fd = -1;
    FILE *file = NULL;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:8341", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    GcodePointGetFirstLayer(FileManagerGetDefaultLaserOffsetCorrection02mmPath(), 1.0f);
    FlowDetectInfo info = {0};
    GcodePointGetRange(&info.endX, &info.endY, &info.startX, &info.startY);
    logcImpl(1, "Control/AppFuncModule.c:8354", "max_x = %f, max_y = %f, min_x = %f, min_y = %f", info.endX, info.endY,
             info.startX, info.startY);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
    }
    float x = 80.0f - offset.x;
    float y = 100.0f - offset.y;
    logcImpl(1, "Control/AppFuncModule.c:8380", "curLocationX = %f, curLocationY = %f", x, y);
    DetectMoveXy(x, y, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(15.0f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:8400", "connect ai server fail\n");
        goto end;
    }
    if (AiServerSetLaserCoor(fd, 1) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8406", "set laser coor fail\n");
        goto end;
    }
    if (AiServerSetPointCloudLevel(fd, 0) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8411", "set laser point cloud level fail\n");
        goto end;
    }
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8417", "set ai server open flow fail\n");
        goto end;
    }
    struct json_object *tableClouds = json_object_new_array();
    while (1) {
        char points[102400] = {0};
        AiServerGetPointCloud(fd, points, 2000);
        struct json_object *cloud = json_tokener_parse(points);
        logcImpl(1, "Control/AppFuncModule.c:8429", "pointCloud length = %d\n", json_object_array_length(cloud));
        json_object_array_add(tableClouds, cloud);
        x += 5.0f;
        if (x > 110.0f - offset.x) {
            break;
        }
        DetectMoveXy(x, y, 6000.0f);
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
    }
    json_object_to_file_ext(FileManagerGetPointCloudLaserOffsetTablePointPath(), tableClouds, 2);
    json_object_put(tableClouds);
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8452", "set ai server close flow fail\n");
        goto end;
    }
    char *path = FileManagerGetDefaultLaserOffsetCorrection02mmPath();
    file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:8460", "gcode file open failed = %s\n", path);
        goto end;
    }
    if (SendGcodeLine(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8466", "gcode file invalid = %s\n", path);
        goto end;
    }
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0 && SendGcodeLine(file) != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(300);
    }
    logcImpl(1, "Control/AppFuncModule.c:8479", "draw line finish");
    x = 80.0f - offset.x;
    y = 100.0f - offset.y;
    logcImpl(1, "Control/AppFuncModule.c:8484", "curLocationX = %f, curLocationY = %f", x, y);
    DetectMoveXy(x, y, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(15.0f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8503", "set ai server open flow fail\n");
        goto end;
    }
    struct json_object *scanClouds = json_object_new_array();
    while (1) {
        char points[102400] = {0};
        AiServerGetPointCloud(fd, points, 2000);
        struct json_object *cloud = json_tokener_parse(points);
        logcImpl(1, "Control/AppFuncModule.c:8515", "pointCloud length = %d\n", json_object_array_length(cloud));
        json_object_array_add(scanClouds, cloud);
        x += 5.0f;
        if (x > 110.0f - offset.x) {
            break;
        }
        DetectMoveXy(x, y, 6000.0f);
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
    }
    json_object_to_file_ext(FileManagerGetPointCloudLaserOffsetCorrectionPointPath(), scanClouds, 2);
    json_object_put(scanClouds);
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8538", "set ai server close flow fail\n");
        goto end;
    }
    x = 80.0f;
    y = 100.0f;
    LaserConfidence results[7] = {0};
    struct json_object *table = json_object_from_file(FileManagerGetPointCloudLaserOffsetTablePointPath());
    struct json_object *scans = json_object_from_file(FileManagerGetPointCloudLaserOffsetCorrectionPointPath());
    for (int i = 0; i <= 6; i++) {
        struct json_object *tableCloud = json_object_array_get_idx(table, i);
        struct json_object *scanCloud = json_object_array_get_idx(scans, i);
        json_object_get(tableCloud);
        json_object_get(scanCloud);
        AiServerGetLaserOffsetFine(fd, tableCloud, scanCloud, ((float)(i * 5) + x), y, &results[i]);
        logcImpl(1, "Control/AppFuncModule.c:8557",
                 "laser offset correction, confidence = %f, x = %f, y = %f, z = %f\n", results[i].confidence,
                 results[i].x, results[i].y, results[i].z);
    }
    json_object_put(table);
    json_object_put(scans);
    LaserConfidence best = {0};
    for (int i = 0; i <= 6; i++) {
        if (results[i].confidence > best.confidence) {
            best = results[i];
        }
    }
    logcImpl(1, "Control/AppFuncModule.c:8568", "diff, confidence = %f, x = %f, y = %f, z = %f\n", best.confidence,
             best.x, best.y, best.z);
    if (best.confidence > 90.0f) {
        struct json_object *offsetInfo = json_object_new_object();
        json_object_object_add(offsetInfo, "laser_offset_x", json_object_new_double((offset.x - best.x)));
        json_object_object_add(offsetInfo, "laser_offset_y", json_object_new_double((offset.y + best.y)));
        json_object_object_add(offsetInfo, "laser_offset_z", json_object_new_double(offset.z));
        json_object_to_file_ext(FileManagerGetLaserOffsetInfoPath(), offsetInfo, 2);
        json_object_put(offsetInfo);
        ret = 0;
        goto end;
    }
    AppPrintSetFault(507, "laser offset correct fail", NULL, 0);
    goto end;
end:
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8585", "set ai server close flow fail\n");
    }
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:8591", "laser offset correction end\n");
    laserTestRunning = 0;
    appFuncBusy = 0;
    return ret;
}

static int LaserOffsetCorrectionByFile(void)
{
    logcImpl(1, "Control/AppFuncModule.c:8605", "laser offset correction run\n");
    int ret = -1;
    int fd = -1;
    FILE *file = NULL;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:8612", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    char cmd[128] = {0};
    snprintf(cmd, sizeof(cmd), "rm %s", FileManagerGetLaserOffsetInfoPath());
    system(cmd);
    char gcode[64] = {0};
    snprintf(gcode, sizeof(gcode), "M190 S%0.1f", 60.0);
    AppFuncModuleGcodeScript(gcode);
    APP_FUNC_WAIT_REPLY(500);
    GcodePointGetFirstLayer(FileManagerGetDefaultLaserOffsetCorrection02mmPath(), 1.0f);
    FlowDetectInfo info = {0};
    GcodePointGetRange(&info.endX, &info.endY, &info.startX, &info.startY);
    logcImpl(1, "Control/AppFuncModule.c:8689", "max_x = %f, max_y = %f, min_x = %f, min_y = %f", info.endX, info.endY,
             info.startX, info.startY);
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    float x = 100.0f - offset.x;
    float y = 100.0f - offset.y;
    logcImpl(1, "Control/AppFuncModule.c:8704", "curLocationX = %f, curLocationY = %f", x, y);
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:8709", "connect ai server fail\n");
        goto end;
    }
    if (AiServerSetLaserCoor(fd, 1) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8715", "set laser coor fail\n");
        goto end;
    }
    if (AiServerSetPointCloudLevel(fd, 5) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8720", "set laser point cloud level fail\n");
        goto end;
    }
    AiServerSetLaserExposure(fd, 1000);
    AiServerSetLaserGain(fd, 1000);
    if (AiServerSetTakeOverModel(fd, 0) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8729", "set laser take over fail\n");
        goto end;
    }
    DetectMoveZ(8.0f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveXy(x, y, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(offset.z, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8756", "set ai server open flow fail\n");
        goto end;
    }
    usleep(50000);
    char tablePoints[102400] = {0};
    if (AiServerGetPointCloud(fd, tablePoints, 2000) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8763", "get point cloud fail\n");
        goto end;
    }
    struct json_object *tableCloud = json_tokener_parse(tablePoints);
    logcImpl(1, "Control/AppFuncModule.c:8769", "pointCloud length = %d\n", json_object_array_length(tableCloud));
    json_object_to_file_ext(FileManagerGetPointCloudLaserOffsetCorrectionTablePcPath(), tableCloud, 2);
    if (tableCloud != NULL) {
        json_object_put(tableCloud);
    }
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8777", "set ai server close flow fail\n");
    }
    DetectMoveZ(8.0f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveXy(5.0f, 5.0f, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(0.2f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    char *path = FileManagerGetDefaultLaserOffsetCorrection02mmPath();
    file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:8813", "gcode file open failed = %s\n", path);
        goto end;
    }
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8818", "gcode file invalid = %s\n", path);
        goto end;
    }
    DetectMoveZ(8.0f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveXy(x, y, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(offset.z, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8854", "set ai server open flow fail\n");
        goto end;
    }
    usleep(50000);
    struct json_object *scanClouds = json_object_new_object();
    for (int i = 0; i <= 9; i++) {
        char scanPoints[102400] = {0};
        if (AiServerGetPointCloud(fd, scanPoints, 2000) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:8863", "get point cloud fail\n");
            AppPrintSetFault(507, "laser offset correct fail", NULL, 0);
            goto end;
        }
        struct json_object *scanCloud = json_tokener_parse(scanPoints);
        logcImpl(1, "Control/AppFuncModule.c:8871", "pointCloud length = %d\n", json_object_array_length(scanCloud));
        char key[64] = {0};
        snprintf(key, sizeof(key), "scan%d", i);
        json_object_object_add(scanClouds, key, scanCloud);
        usleep(1000);
    }
    json_object_to_file_ext(FileManagerGetPointCloudLaserOffsetCorrectionScanPcPath(), scanClouds, 2);
    json_object_put(scanClouds);
    system("sync");
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8885", "set ai server close flow fail\n");
    }
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(0.2f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M104 S0");
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M140 S0");
    APP_FUNC_WAIT_REPLY(10000);
    double deltaX = 0.0;
    double deltaY = 0.0;
    if (AiServerGetLaserOffsetByFile(fd, FileManagerGetPointCloudLaserOffsetCorrectionScanPcPath(),
                                     FileManagerGetPointCloudLaserOffsetCorrectionTablePcPath(), &deltaX,
                                     &deltaY) < 0) {
        AppPrintSetFault(507, "laser offset correct fail", NULL, 0);
        logcImpl(2, "Control/AppFuncModule.c:8930", "GetAiServerLaserOffset02mmResult  fail!!!\n");
        goto end;
    }
    logcImpl(1, "Control/AppFuncModule.c:8933", "get_x_offset=%lf,get_y_offset=%lf\n", deltaX, deltaY);
    if (deltaX > -8.0 && deltaX < 8.0 && deltaY > -8.0 && deltaY < 8.0) {
        struct json_object *offsetInfo = json_object_new_object();
        json_object_object_add(offsetInfo, "laser_offset_x", json_object_new_double(offset.x + deltaX));
        json_object_object_add(offsetInfo, "laser_offset_y", json_object_new_double(offset.y + deltaY));
        json_object_object_add(offsetInfo, "laser_offset_z", json_object_new_double(offset.z));
        json_object_to_file_ext(FileManagerGetLaserOffsetInfoPath(), offsetInfo, 2);
        json_object_put(offsetInfo);
        ret = 0;
        goto end;
    }
    AppPrintSetFault(507, "laser offset correct fail", NULL, 0);
    logcImpl(2, "Control/AppFuncModule.c:8945", "get_x_offset or get_y_offset out of range !!!\n");
    goto end;
end:
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:8955", "set ai server close flow fail\n");
    }
    AiServerSetLaserExposure(fd, 1000);
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    logcImpl(1, "Control/AppFuncModule.c:8962", "laser offset correction end\n");
    laserTestRunning = 0;
    return ret;
}

double AppFuncModuleGetFilePressureAdvance(AiControlPrefer *prefer)
{
    char *path = ShareStateGetPrintInfo()->filePath;
    double bedTemp = 0.0;
    int tool = -1;
    char materialName[50] = {0};
    char colorValue[50] = {0};
    double pressureAdvance = 0.0;
    TimeUtils *utils = TimeUtilsCreate();
    unsigned long long start = utils->nowMs(utils);
    int ret = FlowPa_ExtractAndSetGcodeParams(prefer, path, -4.0f, -4.0f, &bedTemp, &tool, materialName, colorValue,
                                              &pressureAdvance);
    unsigned long long end = utils->nowMs(utils);
    logcImpl(1, "Control/AppFuncModule.c:8982", "FlowPa_ExtractAndSetGcodeParams cost_time = %lld ms", end - start);
    TimeUtilsDestroy(utils);
    if (ret < 0) {
        logcImpl(1, "Control/AppFuncModule.c:8986", "FlowPa_ExtractAndSetGcodeParams failed with result = %d", ret);
        return 0.044;
    }
    return pressureAdvance;
}

int AppFuncModuleStartFlowDetect(AiControlPrefer *prefer, char showStages, double *result)
{
    int ret = -1;
    if (appFuncBusy) {
        logcImpl(2, "Control/AppFuncModule.c:9002", "app fun module run busy!\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:9006", "start ai flow detect mode[%d]", prefer->flow_detect_mode);
    appFuncBusy = 1;
    if (prefer->flow_detect_mode == 0) {
        ret = AiFlowDetectRun(prefer, showStages, result);
    } else if (prefer->flow_detect_mode == 1) {
        ret = AiFlowDetectCollect(prefer, showStages, result);
    } else if (prefer->flow_detect_mode == 2) {
        ret = AiFlowDetectQuick(prefer, showStages, result);
    } else {
        logcImpl(1, "Control/AppFuncModule.c:9024", "unknown flow_detect_mode!!!");
    }
    appFuncBusy = 0;
    return ret;
}

int AppFuncModuleStartFlowEmDetect(char showStages, double *result)
{
    if (appFuncBusy) {
        logcImpl(2, "Control/AppFuncModule.c:9037", "app fun module run busy!\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:9041", "start ai flow Em detect");
    appFuncBusy = 1;
    int ret = AiFlowEmDetectRun(showStages, result);
    appFuncBusy = 0;
    return ret;
}

int AppFuncModuleLaserCalibration(void)
{
    if (appFuncBusy) {
        logcImpl(2, "Control/AppFuncModule.c:9058", "app fun module run busy!\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:9062", "start laser calibration");
    appFuncBusy = 1;
    int ret = LaserCalibrate();
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:9068", "end laser calibration");
    return ret;
}

int AppFuncModuleLaserScanBed(void)
{
    if (appFuncBusy) {
        logcImpl(2, "Control/AppFuncModule.c:9080", "app fun module run busy!\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:9084", "start laser scanning table");
    appFuncBusy = 1;
    int ret = LaserScanBed();
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:9091", "end laser scanning table");
    return ret;
}

int AppFuncModuleLaserOffsetCorrection(void)
{
    if (appFuncBusy) {
        logcImpl(2, "Control/AppFuncModule.c:9103", "app fun module run busy!\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:9107", "start laser offset correction");
    appFuncBusy = 1;
    int ret = LaserOffsetCorrection();
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:9114", "end laser offset correction");
    return ret;
}

static int ReadScanInfo(FILE *file, ScanInfo *info)
{
    char line[1024] = {0};
    fseek(file, 0, SEEK_SET);
    while (1) {
        if (fgets(line, 1024, file) == NULL && feof(file) == 0) {
            __builtin_memset(line, 0, sizeof(line));
            continue;
        }
        if (feof(file) != 0) {
            return -1;
        }
        if (strstr(line, "; Start x = ") != NULL) {
            TrimLineEnd(line);
            info->startX = (float)atoi(&line[12]);
        }
        if (strstr(line, "; Start y = ") != NULL) {
            TrimLineEnd(line);
            info->startY = (float)atoi(&line[12]);
        }
        if (strstr(line, "; End y = ") != NULL) {
            TrimLineEnd(line);
            info->endY = (float)atoi(&line[10]);
        }
        __builtin_memset(line, 0, sizeof(line));
    }
    return 0;
}

static int ScanLine(int fd, double x, double y, double endY, int speed, int interval, char *name, char *path)
{
    int ret = -1;
    int scans = 0;
    char key[64] = {0};
    long long lastMs = 0;
    struct json_object *scanned = NULL;
    if (fd <= 0) {
        return -1;
    }
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    if (AiServerOpenFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:9186", "set ai server open flow fail\n");
        goto end;
    }
    usleep(100000);
    char firstPoints[10240] = {0};
    AiServerGetPointCloud(fd, firstPoints, 2000);
    scanned = json_object_new_object();
    DetectMoveXy((float)x, (float)endY, (float)speed);
    long long startMs = AppFuncModuleNowMs();
    while (appFuncBusy) {
        long long nowMs = AppFuncModuleNowMs();
        if (nowMs - lastMs >= (long long)interval) {
            lastMs = nowMs;
            char points[102400] = {0};
            long long readMs = AppFuncModuleNowMs();
            logcImpl(1, "Control/AppFuncModule.c:9210", "Scan[%d] read_ms=%ld\n", scans, readMs - startMs);
            if (AiServerGetPointCloud(fd, points, 2000) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:9213", "get point cloud fail\n");
                struct json_object *emptyCloud = json_object_new_array();
                snprintf(key, sizeof(key), "%s%d", name, scans);
                scans++;
                json_object_object_add(scanned, key, emptyCloud);
            } else {
                struct json_object *cloud = json_tokener_parse(points);
                for (int i = 0; json_object_array_length(cloud) > (size_t)i; i++) {
                    struct json_object *point = json_object_array_get_idx(cloud, i);
                    struct json_object *pointY = json_object_array_get_idx(point, 1);
                    int bedY = 0;
                    bedY = (int)((offset.y + y) * 1000.0 + (double)((readMs - startMs) * speed / 60) +
                                 (double)json_object_get_int(pointY));
                    json_object_set_int(pointY, bedY);
                }
                snprintf(key, sizeof(key), "%s%d", name, scans);
                json_object_object_add(scanned, key, cloud);
                scans++;
            }
        } else {
            usleep(500);
        }
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
    }
    if (appFuncBusy) {
        json_object_to_file_ext(path, scanned, 0);
    }
    ret = 0;
end:
    if (scanned != NULL) {
        json_object_put(scanned);
    }
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:9258", "set ai server close flow fail\n");
    }
    return ret;
}

int LaserDetectLineHeight(void)
{
    logcImpl(1, "Control/AppFuncModule.c:9269", "laser detect line hight run\n");
    int ret = -1;
    int fd = -1;
    FILE *file = NULL;
    ScanInfo info = {0};
    char nozzleGcode[128] = {0};
    char bedGcode[128] = {0};
    int speed = 800;
    int interval = 80;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:9282", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    sprintf(bedGcode, "M190 S%f ", 60.0);
    sprintf(nozzleGcode, "M109 S%f ", 140.0);
    AppFuncModuleGcodeScript(nozzleGcode);
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript(bedGcode);
    APP_FUNC_WAIT_REPLY(10000);
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:9345", "connect ai server fail\n");
        goto end;
    }
    if (AiServerSetLaserCoor(fd, 1) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:9350", "set laser coor fail\n");
        goto end;
    }
    if (AiServerSetPointCloudLevel(fd, 2) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:9355", "set laser point cloud level fail\n");
        goto end;
    }
    if (AiServerSetTakeOverModel(fd, 1) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:9361", "set laser coor fail\n");
        goto end;
    }
    AiServerSetLaserExposure(fd, 1000);
    AiServerSetLaserGain(fd, 1000);
    char *path = FileManagerGetDefaultLineWidthHeightPath();
    file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(1, "Control/AppFuncModule.c:9373", "gcode file open failed = %s\n", path);
        goto end;
    }
    ReadScanInfo(file, &info);
    float x = info.startX - offset.x;
    float y = info.startY - offset.y;
    float endY = info.endY - offset.y;
    DetectMoveZ(offset.z, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveXy(x, y, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    ScanLine(fd, x, y, endY, speed, interval, "table", FileManagerGetPointCloudLineHightTablePcPath());
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(0.1f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    __builtin_memset(nozzleGcode, 0, sizeof(nozzleGcode));
    sprintf(nozzleGcode, "M109 S%f ", 220.0);
    AppFuncModuleGcodeScript(nozzleGcode);
    APP_FUNC_WAIT_REPLY(10000);
    if (SendDrawFlowLineGcode(file) != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9428", "gcode file invalid = %s\n", path);
        goto end;
    }
    int nozzleTargets[3] = {0};
    int fanStates[6] = {0};
    for (int i = 0; i <= 2; i++) {
        nozzleTargets[i] = ShareStateGetDeviceState().nozzleTarget[i];
        logcImpl(1, "Control/AppFuncModule.c:9437", "nozzleTargetTemp[%d] = %d", i, nozzleTargets[i]);
    }
    for (int i = 0; i <= 5; i++) {
        fanStates[i] = ShareStateGetDeviceState().fanState[i];
        logcImpl(1, "Control/AppFuncModule.c:9441", "fanState[%d] = %d", i, fanStates[i]);
    }
    AppFuncModuleGcodeScript("M106 P0 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P2 S255");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("FIRST_FLOOR_PAUSE_POSITION");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    sleep(1);
    while (1) {
        if (ShareStateGetDeviceState().nozzleTarget[0] / 100 - 4 <= ShareStateGetDeviceState().nozzleTemp[0] / 100 &&
            ShareStateGetDeviceState().nozzleTarget[0] / 100 + 4 >= ShareStateGetDeviceState().nozzleTemp[0] / 100) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P0 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    AppFuncModuleGcodeScript("M106 P2 S0");
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        usleep(10000);
    }
    DetectMoveZ(offset.z, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveXy(x, y, 6000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    ScanLine(fd, x, y, endY, speed, interval, "line", FileManagerGetPointCloudLineHightLinePcPath());
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(0.1f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            break;
        }
        usleep(10000);
    }
end:
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    laserTestRunning = 0;
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:9527", "laser detect line hight end\n");
    return ret;
}

static int ReadLaserTestInfo(FILE *file, LaserTestInfo *info)
{
    char line[1024] = {0};
    fseek(file, 0, SEEK_SET);
    while (1) {
        if (fgets(line, 1024, file) == NULL && feof(file) == 0) {
            __builtin_memset(line, 0, sizeof(line));
            continue;
        }
        if (feof(file) != 0) {
            return -1;
        }
        if (strstr(line, "; Laser test start x = ") != NULL) {
            TrimLineEnd(line);
            info->startX = (float)atoi(&line[23]);
        } else if (strstr(line, "; Laser test start y = ") != NULL) {
            TrimLineEnd(line);
            info->startY = (float)atoi(&line[23]);
        } else if (strstr(line, "; Laser test len x = ") != NULL) {
            TrimLineEnd(line);
            info->lenX = (float)atoi(&line[21]);
        } else if (strstr(line, "; Laser test len y = ") != NULL) {
            TrimLineEnd(line);
            info->lenY = (float)atof(&line[21]);
        }
        __builtin_memset(line, 0, sizeof(line));
    }
    return 0;
}

int LaserBedSelfTest1(void)
{
    logcImpl(1, "Control/AppFuncModule.c:9591", "laser bed self test start\n");
    int ret = -1;
    int fd = -1;
    LaserTestInfo info = {0};
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:9598", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    char *path = FileManagerGetDefaultLaserTestLinePath();
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(1, "Control/AppFuncModule.c:9610", "gcode file open failed = %s\n", path);
        goto end;
    }
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    if (SendGcodeLine(file) != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9653", "gcode file invalid = %s\n", path);
        goto end;
    }
    while (appFuncBusy) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0 && SendGcodeLine(file) != 0) {
            logcImpl(1, "Control/AppFuncModule.c:9664", "draw line finish");
            break;
        }
        usleep(10000);
    }
    ReadLaserTestInfo(file, &info);
    logcImpl(1, "Control/AppFuncModule.c:9672", "laser test param len_x= %f\n", info.lenX);
    logcImpl(1, "Control/AppFuncModule.c:9673", "laser test param len_y= %f\n", info.lenY);
    logcImpl(1, "Control/AppFuncModule.c:9674", "laser test param start_x= %f\n", info.startX);
    logcImpl(1, "Control/AppFuncModule.c:9675", "laser test param start_y= %f\n", info.startY);
    float x = info.startX + info.lenX / 2.0f - offset.x;
    float y = info.startY + info.lenY / 2.0f - offset.y;
    logcImpl(1, "Control/AppFuncModule.c:9679", "laser_x = %f\n", x);
    logcImpl(1, "Control/AppFuncModule.c:9680", "laser_y = %f\n", y);
    DetectMoveXy(x, y, 9000.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(offset.z, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(1, "Control/AppFuncModule.c:9702", "connect ai server fail\n");
        goto end;
    }
    AiServerSetLaserExposure(fd, 3500);
    AiServerSetLaserGain(fd, 2000);
    ret = AiServerSwitchLaser(fd, 1);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9712", "open laser fail\n");
        goto end;
    }
    ret = AiServerSwitchFillLight(fd, 1);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9718", "open light fail\n");
        goto end;
    }
    int fileSize = 0;
    ret = AiServerCreateIrImage(fd, 2, 1, &fileSize);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9726", "capture image fail\n");
        goto end;
    }
    char imagePath[128] = {0};
    if (fileSize > 0 && appFuncBusy) {
        if (access(FileManagerGetAiImagePath(), F_OK) != 0) {
            char cmd[128] = {0};
            snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", FileManagerGetAiImagePath());
            char output[512] = {0};
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppFuncModule.c:9742", "system fail! res = %s\n", output);
            }
        }
        snprintf(imagePath, sizeof(imagePath), "%s/%s", FileManagerGetAiImagePath(), "irImage2.jpg");
        logcImpl(1, "Control/AppFuncModule.c:9746", "IR image write to %s\n", imagePath);
        ret = AiServerGetIrImage(fd, imagePath, fileSize);
        if (ret != 0) {
            logcImpl(1, "Control/AppFuncModule.c:9749", "get image fail\n");
            goto end;
        }
        char text[256] = {0};
        snprintf(text, sizeof(text), "2 %s", imagePath);
        int len = strlen(text);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
        size_t size = len + 16;
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    }
    ret = AiServerSwitchFillLight(fd, 0);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9764", "open light fail\n");
        goto end;
    }
    ret = AiServerSwitchLaser(fd, 0);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9770", "close laser fail\n");
        goto end;
    }
end:
    AiServerSwitchFillLight(fd, 0);
    AiServerSwitchLaser(fd, 0);
    AiServerSetLaserExposure(fd, 1000);
    AiServerSetLaserGain(fd, 1000);
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    laserTestRunning = 0;
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:9789", "laser bed self test end\n");
    return ret;
}

int LaserBedSelfTest2(void)
{
    logcImpl(1, "Control/AppFuncModule.c:9799", "laser bed self test start\n");
    int ret = -1;
    int fd = -1;
    LaserTestInfo info = {0};
    FILE *file = NULL;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:9808", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    char *path = FileManagerGetDefaultAutoLaserTestPath();
    file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(1, "Control/AppFuncModule.c:9856", "gcode file open failed = %s\n", path);
        goto end;
    }
    if (SendGcodeLine(file) != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9861", "gcode file invalid = %s\n", path);
        goto end;
    }
    while (appFuncBusy) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0 && SendGcodeLine(file) != 0) {
            logcImpl(1, "Control/AppFuncModule.c:9872", "draw line finish");
            break;
        }
        usleep(10000);
    }
    ReadLaserTestInfo(file, &info);
    logcImpl(1, "Control/AppFuncModule.c:9880", "laser test param len_x= %f\n", info.lenX);
    logcImpl(1, "Control/AppFuncModule.c:9881", "laser test param len_y= %f\n", info.lenY);
    logcImpl(1, "Control/AppFuncModule.c:9882", "laser test param start_x= %f\n", info.startX);
    logcImpl(1, "Control/AppFuncModule.c:9883", "laser test param start_y= %f\n", info.startY);
    float x = info.startX + info.lenX / 2.0f - offset.x;
    float y = info.startY + info.lenY / 2.0f - offset.y;
    logcImpl(1, "Control/AppFuncModule.c:9887", "laser_x = %f\n", x);
    logcImpl(1, "Control/AppFuncModule.c:9888", "laser_y = %f\n", y);
    DetectMoveXy(x, y, 9000.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(offset.z, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(1, "Control/AppFuncModule.c:9909", "connect ai server fail\n");
        goto end;
    }
    AiServerSetLaserExposure(fd, 3500);
    AiServerSetLaserGain(fd, 2000);
    ret = AiServerSwitchLaser(fd, 1);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9919", "open laser fail\n");
        goto end;
    }
    ret = AiServerSwitchFillLight(fd, 1);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9925", "open light fail\n");
        goto end;
    }
    int fileSize = 0;
    ret = AiServerCreateIrImage(fd, 2, 1, &fileSize);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9933", "capture image fail\n");
        goto end;
    }
    char imagePath[128] = {0};
    if (fileSize > 0 && appFuncBusy) {
        if (access(FileManagerGetAiImagePath(), F_OK) != 0) {
            char cmd[128] = {0};
            snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", FileManagerGetAiImagePath());
            char output[512] = {0};
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppFuncModule.c:9949", "system fail! res = %s\n", output);
            }
        }
        snprintf(imagePath, sizeof(imagePath), "%s/%s", FileManagerGetAiImagePath(), "LaserIrImage2.jpg");
        logcImpl(1, "Control/AppFuncModule.c:9953", "IR image write to %s\n", imagePath);
        ret = AiServerGetIrImage(fd, imagePath, fileSize);
        if (ret != 0) {
            logcImpl(1, "Control/AppFuncModule.c:9956", "get image fail\n");
            goto end;
        }
        char text[256] = {0};
        snprintf(text, sizeof(text), "2 %s", imagePath);
        int len = strlen(text);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
        size_t size = len + 16;
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    }
    int aiFileSize = 0;
    ret = AiServerCreateIrImage(fd, 2, 3, &aiFileSize);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:9971", "capture ai image fail\n");
        goto end;
    }
    char aiImagePath[128] = {0};
    if (aiFileSize > 0 && appFuncBusy) {
        if (access(FileManagerGetAiImagePath(), F_OK) != 0) {
            char cmd[128] = {0};
            snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", FileManagerGetAiImagePath());
            char output[512] = {0};
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppFuncModule.c:9987", "system fail! res = %s\n", output);
            }
        }
        snprintf(aiImagePath, sizeof(aiImagePath), "%s/%s", FileManagerGetAiImagePath(), "AiIrImage.jpg");
        logcImpl(1, "Control/AppFuncModule.c:9991", "AI IR image write to %s\n", aiImagePath);
        ret = AiServerGetIrImage(fd, aiImagePath, aiFileSize);
        if (ret != 0) {
            logcImpl(1, "Control/AppFuncModule.c:9994", "get image fail\n");
            goto end;
        }
    }
end:
    AiServerSwitchFillLight(fd, 0);
    AiServerSwitchLaser(fd, 0);
    AiServerSetLaserExposure(fd, 1000);
    AiServerSetLaserGain(fd, 1000);
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    laserTestRunning = 0;
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:10014", "laser bed self test end\n");
    return ret;
}

static int LaserBedSelfTest(void)
{
    logcImpl(1, "Control/AppFuncModule.c:10027", "laser bed self test start\n");
    int ret = -1;
    int fd = -1;
    LaserTestInfo info = {0};
    FILE *file = NULL;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:10035", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    ConfigAnlLaserOffset offset = AppFuncModuleReadLaserOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 0.0f;
        offset.y = 21.0f;
        offset.z = 15.0f;
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(1, "Control/AppFuncModule.c:10080", "connect ai server fail\n");
        goto end;
    }
    if (AiServerCloseFlow(fd) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:10086", "set laser flow close fail\n");
        goto end;
    }
    if (AiServerSetLaserCoor(fd, 1) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:10092", "set laser coor fail\n");
        goto end;
    }
    if (AiServerSetPointCloudLevel(fd, 0) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:10097", "set laser point cloud level fail\n");
        goto end;
    }
    if (AiServerSetTakeOverModel(fd, 0) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:10103", "set laser coor fail\n");
        goto end;
    }
    AiServerSwitchFillLight(fd, 0);
    AiServerSwitchLaser(fd, 0);
    AiServerSetLaserExposure(fd, 1000);
    AiServerSetLaserGain(fd, 1000);
    char *path = FileManagerGetDefaultAutoLaserTestPath();
    file = fopen(path, "r");
    if (file == NULL) {
        logcImpl(1, "Control/AppFuncModule.c:10120", "gcode file open failed = %s\n", path);
        goto end;
    }
    ReadLaserTestInfo(file, &info);
    logcImpl(1, "Control/AppFuncModule.c:10124", "laser test param len_x= %f\n", info.lenX);
    logcImpl(1, "Control/AppFuncModule.c:10125", "laser test param len_y= %f\n", info.lenY);
    logcImpl(1, "Control/AppFuncModule.c:10126", "laser test param start_x= %f\n", info.startX);
    logcImpl(1, "Control/AppFuncModule.c:10127", "laser test param start_y= %f\n", info.startY);
    float x = info.startX + info.lenX / 2.0f - offset.x;
    float y = info.startY + info.lenY / 2.0f - offset.y;
    logcImpl(1, "Control/AppFuncModule.c:10131", "laser_x = %f\n", x);
    logcImpl(1, "Control/AppFuncModule.c:10132", "laser_y = %f\n", y);
    DetectMoveZ(offset.z, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    DetectMoveZ(0.2f, 600.0f);
    while (1) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0) {
            break;
        }
        if (!appFuncBusy) {
            goto end;
        }
        usleep(10000);
    }
    fseek(file, 0, SEEK_SET);
    if (SendGcodeLine(file) != 0) {
        logcImpl(1, "Control/AppFuncModule.c:10208", "gcode file invalid = %s\n", path);
        goto end;
    }
    while (appFuncBusy) {
        CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
        if (reply.mtype != 0 && SendGcodeLine(file) != 0) {
            logcImpl(1, "Control/AppFuncModule.c:10219", "draw line finish");
            break;
        }
        usleep(10000);
    }
    DetectMoveXy(x, y, 9000.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(offset.z, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    AiServerSetLaserExposure(fd, 3500);
    AiServerSetLaserGain(fd, 2000);
    ret = AiServerSwitchLaser(fd, 1);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:10308", "open laser fail\n");
        goto end;
    }
    ret = AiServerSwitchFillLight(fd, 1);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:10314", "open light fail\n");
        goto end;
    }
    int fileSize = 0;
    ret = AiServerCreateIrImage(fd, 2, 1, &fileSize);
    if (ret != 0) {
        logcImpl(1, "Control/AppFuncModule.c:10322", "capture image fail\n");
        goto end;
    }
    char imagePath[128] = {0};
    if (fileSize > 0 && appFuncBusy) {
        if (access(FileManagerGetAiImagePath(), F_OK) != 0) {
            char cmd[128] = {0};
            snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", FileManagerGetAiImagePath());
            char output[512] = {0};
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppFuncModule.c:10338", "system fail! res = %s\n", output);
            }
        }
        snprintf(imagePath, sizeof(imagePath), "%s/%s", FileManagerGetAiImagePath(), "LaserIrImage2.jpg");
        logcImpl(1, "Control/AppFuncModule.c:10342", "IR image write to %s\n", imagePath);
        ret = AiServerGetIrImage(fd, imagePath, fileSize);
        if (ret != 0) {
            logcImpl(1, "Control/AppFuncModule.c:10345", "get image fail\n");
            goto end;
        }
        char text[256] = {0};
        snprintf(text, sizeof(text), "2 %s", imagePath);
        int len = strlen(text);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
        size_t size = len + 16;
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    }
end:
    AiServerSwitchFillLight(fd, 0);
    AiServerSwitchLaser(fd, 0);
    AiServerSetLaserExposure(fd, 1000);
    AiServerSetLaserGain(fd, 1000);
    if (fd != 0) {
        close(fd);
    }
    if (file != NULL) {
        fclose(file);
    }
    laserTestRunning = 0;
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:10373", "laser bed self test end\n");
    return ret;
}

static int LaserBoardSelfTest(void)
{
    logcImpl(1, "Control/AppFuncModule.c:10383", "laser cali board self test start\n");
    int ret = -1;
    int fd = -1;
    int tries = 0;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:10390", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    ConfigAnlLaserOffset offset = AppFuncModuleReadStickerOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 7.0f;
        offset.y = 168.0f;
        offset.z = 1.0f;
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        while (appFuncBusy) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
    }
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:10439", "[machine test]connect ai server fail\n");
        goto end;
    }
    if (appFuncBusy) {
        if (AiServerCloseFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10447", "[machine test]set ai server close flow fail\n");
            goto end;
        }
        if (AiServerSwitchFillLight(fd, 0) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10452", "[machine test]set ai server close light fail\n");
            goto end;
        }
    }
    float y = offset.y;
    while (appFuncBusy) {
        DetectMoveXy(offset.x, y, 8000.0f);
        APP_FUNC_WAIT_REPLY(10000);
        DetectMoveZ(offset.z, 600.0f);
        APP_FUNC_WAIT_REPLY(10000);
        usleep(200000);
        if (tries++ > 10) {
            logcImpl(1, "Control/AppFuncModule.c:10478", "[machine test]set ai server calibration fail\n");
            char text[256] = {0};
            snprintf(text, sizeof(text), "3 %s", "NG");
            int len = strlen(text);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
            size_t size = len + 16;
            MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
            break;
        }
        if (AiServerSetLaserCaliStep(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10490", "[machine test]set ai server calibration step 1 fail\n");
            if (tries <= 4) {
                y += (float)((double)(tries + 1) * 0.1);
            } else {
                y -= (float)((double)(tries + 5) * 0.1);
            }
        } else {
            usleep(200000);
            DetectMoveZ(offset.z + 2.0f, 600.0f);
            APP_FUNC_WAIT_REPLY(10000);
            usleep(100000);
            if (AiServerSetLaserCaliStep(fd, 2) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:10510", "[machine test]set ai server calibration step 2 fail\n");
            } else {
                char text[256] = {0};
                snprintf(text, sizeof(text), "3 %s", "OK");
                int len = strlen(text);
                MsgFrame frame;
                MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
                size_t size = len + 16;
                MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
                break;
            }
        }
        usleep(10000);
    }
    DetectMoveZ(offset.z, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    if (appFuncBusy) {
        DetectMoveXy(offset.x, offset.y, 6000.0f);
        APP_FUNC_WAIT_REPLY(10000);
    }
    int fileSize = 0;
    if (appFuncBusy) {
        ret = AiServerSwitchLaser(fd, 1);
        if (ret != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10548", "[machine test]open laser fail\n");
            goto end;
        }
        ret = AiServerSwitchFillLight(fd, 1);
        if (ret != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10554", "[machine test]open light fail\n");
            goto end;
        }
        ret = AiServerCreateIrImage(fd, 2, 1, &fileSize);
        if (ret != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10561", "[machine test]capture image fail\n");
            goto end;
        }
    }
    char imagePath[128] = {0};
    if (fileSize > 0 && appFuncBusy) {
        if (access(FileManagerGetAiImagePath(), F_OK) != 0) {
            char cmd[128] = {0};
            snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", FileManagerGetAiImagePath());
            char output[512] = {0};
            if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
                logcImpl(2, "Control/AppFuncModule.c:10577", "system fail! res = %s\n", output);
            }
        }
        snprintf(imagePath, sizeof(imagePath), "%s/%s", FileManagerGetAiImagePath(), "LaserIrImage1.jpg");
        logcImpl(1, "Control/AppFuncModule.c:10581", "%s\n", imagePath);
        ret = AiServerGetIrImage(fd, imagePath, fileSize);
        if (ret != 0) {
            logcImpl(1, "Control/AppFuncModule.c:10584", "[machine test]get image fail\n");
            goto end;
        }
        char text[256] = {0};
        snprintf(text, sizeof(text), "1 %s", imagePath);
        int len = strlen(text);
        MsgFrame frame;
        MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
        size_t size = len + 16;
        MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    }
    ret = AiServerSwitchFillLight(fd, 0);
    if (ret != 0) {
        logcImpl(2, "Control/AppFuncModule.c:10597", "[machine test]open light fail\n");
        goto end;
    }
    ret = AiServerSwitchLaser(fd, 0);
    if (ret != 0) {
        logcImpl(2, "Control/AppFuncModule.c:10603", "[machine test]close laser fail\n");
        goto end;
    }
end:
    if (fd != 0) {
        close(fd);
    }
    laserTestRunning = 0;
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:10613", "laser cali board self test end\n");
    return ret;
}

static int LaserPressureTest(void)
{
    logcImpl(1, "Control/AppFuncModule.c:10619", "laser pressure test start\n");
    int ret = -1;
    int fd = -1;
    int tries = 0;
    char endText[256] = {0};
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:10627", "laser no exists\n");
        return ret;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    AppFuncModuleSyncFlush();
    ConfigAnlLaserOffset offset = AppFuncModuleReadStickerOffset();
    if (offset.x > -0.0001 && offset.x < 0.0001 && offset.y > -0.0001 && offset.y < 0.0001) {
        offset.x = 7.0f;
        offset.y = 168.0f;
        offset.z = 1.0f;
    }
    if (ShareStateGetDeviceState().homed.x == 0 || ShareStateGetDeviceState().homed.y == 0 ||
        ShareStateGetDeviceState().homed.z == 0) {
        AppFuncModuleGcodeScript("CX_ROUGH_G28 EXTRUDER_TEMP=220 BED_TEMP=60");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            if (!appFuncBusy) {
                goto end;
            }
            usleep(10000);
        }
        AppFuncModuleGcodeScript("CX_NOZZLE_CLEAR");
        APP_FUNC_WAIT_REPLY(10000);
        AppFuncModuleGcodeScript("ACCURATE_G28");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                break;
            }
            usleep(10000);
        }
    }
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:10674", "[pressure test]connect ai server fail\n");
        goto end;
    }
    if (appFuncBusy) {
        if (AiServerCloseFlow(fd) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10682", "[pressure test]set ai server close flow fail\n");
            goto end;
        }
        if (AiServerSwitchFillLight(fd, 0) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10687", "[pressure test]set ai server close light fail\n");
            goto end;
        }
    }
    float y = offset.y;
    while (appFuncBusy) {
        DetectMoveXy(offset.x, y, 8000.0f);
        APP_FUNC_WAIT_REPLY(10000);
        DetectMoveZ(offset.z, 600.0f);
        APP_FUNC_WAIT_REPLY(10000);
        usleep(200000);
        if (tries++ > 10) {
            logcImpl(1, "Control/AppFuncModule.c:10713", "[pressure test]set ai server calibration fail\n");
            char text[256] = {0};
            snprintf(text, sizeof(text), "7 %s", "NG");
            int len = strlen(text);
            MsgFrame frame;
            MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
            size_t size = len + 16;
            MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
            break;
        }
        if (AiServerSetLaserCaliStep(fd, 1) != 0) {
            logcImpl(2, "Control/AppFuncModule.c:10725", "[pressure test]set ai server calibration step 1 fail\n");
            if (tries <= 4) {
                y += (float)((double)(tries + 1) * 0.1);
            } else {
                y -= (float)((double)(tries + 5) * 0.1);
            }
        } else {
            usleep(200000);
            DetectMoveZ(offset.z + 2.0f, 600.0f);
            APP_FUNC_WAIT_REPLY(10000);
            usleep(300000);
            if (AiServerSetLaserCaliStep(fd, 2) != 0) {
                logcImpl(2, "Control/AppFuncModule.c:10745", "[pressure test]set ai server calibration step 2 fail\n");
            } else {
                char text[256] = {0};
                snprintf(text, sizeof(text), "7 %s", "OK");
                int len = strlen(text);
                MsgFrame frame;
                MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
                size_t size = len + 16;
                MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
                break;
            }
        }
        usleep(10000);
    }
    DetectMoveZ(offset.z, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveXy((float)(ShareStateGetUpdataPara().stepperYMax / 100 - 1), 150.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(10000);
end:
    snprintf(endText, sizeof(endText), "7 %s", "END");
    int len = strlen(endText);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, endText, len);
    size_t size = len + 16;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    if (fd != 0) {
        close(fd);
    }
    laserTestRunning = 0;
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:10784", "laser pressure test end\n");
    return ret;
}

static int SwitchLaserTest(char open)
{
    logcImpl(1, "Control/AppFuncModule.c:10794", "laser test %s laser \n", open != 0 ? "open" : "close");
    int ret = -1;
    int fd = -1;
    if (laserTestRunning) {
        logcImpl(1, "Control/AppFuncModule.c:10798", "laser testing\n");
        return -1;
    }
    laserTestRunning = 1;
    appFuncBusy = 1;
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:10806", "connect ai server fail\n");
        goto end;
    }
    ret = AiServerSwitchLaser(fd, open);
    if (ret != 0) {
        logcImpl(2, "Control/AppFuncModule.c:10813", "%s laser fail\n", open != 0 ? "open" : "close");
        goto end;
    }
end:
    if (fd != 0) {
        close(fd);
    }
    laserTestRunning = 0;
    appFuncBusy = 0;
    return ret;
}

static void *LaserStep1Thread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "LaserStep1");
    LaserBoardSelfTest();
    AppFuncModuleGcodeScript("M104 S0");
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M140 S0");
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(4.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveXy(10.0f, 10.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(0.2f, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    return NULL;
}

static void *LaserStep2Thread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "LaserStep2");
    if (LaserOffsetCorrectionByFile() >= 0) {
        LaserBedSelfTest();
    }
    AppFuncModuleGcodeScript("M104 S0");
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M140 S0");
    APP_FUNC_WAIT_REPLY(10000);
    appFuncBusy = 0;
    return NULL;
}

static void *FlowDetectThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "FlowDetect");
    laserTestRunning = 1;
    appFuncBusy = 1;
    AiFlowDetectTakePhotoStep1();
    for (int i = 0; i <= 4; i++) {
        AiFlowDetectTakePhotoStep2(i);
    }
    AppFuncModuleGcodeScript("M104 S0");
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M140 S0");
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(15.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveXy(150.0f, 150.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M84");
    APP_FUNC_WAIT_REPLY(10000);
    laserTestRunning = 0;
    appFuncBusy = 0;
    return NULL;
}

static void *LaserPressureThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "LaserPressure");
    LaserPressureTest();
    AppFuncModuleGcodeScript("M104 S0");
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M140 S0");
    APP_FUNC_WAIT_REPLY(10000);
    return NULL;
}

static void ResetPrintAdjustments(void)
{
    if (!SocketKlipperIsConnected() || ShareStateGetDeviceState().klipperStatus != 3) {
        logcImpl(2, "Control/AppFuncModule.c:10962", "when disconnecting from klipper, do not reset klipper status\n");
        return;
    }
    double zOffset = (double)ShareStateGetUpdataPara().axisOffset.z / 1000.0 + 0.0;
    if (ShareStateGetUpdataPara().axisOffset.z != 0) {
        char gcode[1024] = {0};
        snprintf(gcode, sizeof(gcode), "SET_GCODE_OFFSET Z_ADJUST=%.3f MOVE=0\n Z_OFFSET_APPLY_PROBE", zOffset);
        AppFuncModuleGcodeScript(gcode);
        AppFuncModuleSyncWait();
    } else {
        logcImpl(1, "Control/AppFuncModule.c:10975", "z-axis offset is zero");
    }
    AppFuncModuleGcodeScript("M220 S100 SAVE1");
    AppFuncModuleSyncWait();
    AppFuncModuleGcodeScript("M221 S100 SAVE1");
    AppFuncModuleSyncWait();
}

static int PrepareFlowPressure(void)
{
    UpdataPara para = ShareStateGetUpdataPara();
    logcImpl(1, "Control/AppFuncModule.c:10993", "printPara.prtouchVersion : %s\n", para.prtouchVersion);
    AppFuncModuleGcodeScript("WAIT_TEMP_END");
    AppFuncModuleSyncWait();
    ResetPrintAdjustments();
    if (strcmp(para.prtouchVersion, "prtouch_v3") == 0) {
        logcImpl(1, "Control/AppFuncModule.c:11006", "PRINT_TEMP_SET");
        char gcode[256] = {0};
        strcat(gcode, "PRINT_TEMP_SET ");
        sprintf(&gcode[strlen(gcode)], "EXTRUDER_TEMP=%f ", 220.0);
        sprintf(&gcode[strlen(gcode)], "BED_TEMP=%f ", 50.0);
        logcImpl(1, "Control/AppFuncModule.c:11012", "printTempCmd = %s", gcode);
        AppFuncModuleGcodeScript(gcode);
        AppFuncModuleSyncWait();
        AppFuncModuleGcodeScript("G28 Z");
        AppFuncModuleSyncWait();
        logcImpl(1, "Control/AppFuncModule.c:11021", "NOZZLE_CLEAR");
        AppFuncModuleGcodeScript("NOZZLE_CLEAR");
        AppFuncModuleSyncWait();
        char waitGcode[256] = {0};
        strcat(waitGcode, "PRINT_TEMP_SET ");
        sprintf(&waitGcode[strlen(waitGcode)], "EXTRUDER_TEMP=%f ", 220.0);
        sprintf(&waitGcode[strlen(waitGcode)], "BED_TEMP=%f ", 50.0);
        strcat(waitGcode, "WAIT_TEMP=1 ");
        logcImpl(1, "Control/AppFuncModule.c:11032", "printWaitTempCmd = %s", waitGcode);
        AppFuncModuleGcodeScript(waitGcode);
        AppFuncModuleSyncWait();
        logcImpl(1, "Control/AppFuncModule.c:11037", "NEXT_HOMEZ_NACCU");
        AppFuncModuleGcodeScript("NEXT_HOMEZ_NACCU");
        AppFuncModuleSyncWait();
        logcImpl(1, "Control/AppFuncModule.c:11042", "G28 Z");
        AppFuncModuleGcodeScript("G28 Z");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                if (AppFuncModuleReplyHasError(reply.buf) == 0) {
                    break;
                }
                logcImpl(2, "Control/AppFuncModule.c:11051", "G28 Z fail\n");
                return 0;
            }
            usleep(10000);
        }
    }
    logcImpl(1, "Control/AppFuncModule.c:11061", "start with self test");
    if (strcmp(para.prtouchVersion, "prtouch_v3") == 0) {
        AppFuncModuleGcodeScript("BED_MESH_CALIBRATE");
        while (1) {
            CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
            if (reply.mtype != 0) {
                if (AppFuncModuleReplyHasError(reply.buf) == 0) {
                    break;
                }
                logcImpl(2, "Control/AppFuncModule.c:11073", "BED_MESH_CALIBRATE fail\n");
                return 0;
            }
            usleep(10000);
        }
    }
    AppFuncModuleGcodeScript("CXSAVE_CONFIG");
    logcImpl(1, "Control/AppFuncModule.c:11083", "BedMeshCalibration ready end\n");
    return 1;
}

static void *FlowPressureThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "FlowPressure");
    aiTestRunning = 1;
    appFuncBusy = 1;
    PrepareFlowPressure();
    AiFlowDetectNozzleCamStep1();
    for (int i = 0; i <= 4; i++) {
        AiFlowDetectNozzleCamStep2(i);
    }
    AppFuncModuleGcodeScript("M104 S0");
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M140 S0");
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(15.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveXy(150.0f, 150.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M84");
    APP_FUNC_WAIT_REPLY(10000);
    aiTestRunning = 0;
    appFuncBusy = 0;
    return NULL;
}

static void *FlowRatioThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "FlowRatio");
    aiTestRunning = 1;
    appFuncBusy = 1;
    double ratios[3] = {0.95, 1.0, 1.05};
    for (int i = 0; i <= 2; i++) {
        AiFlowRatioDetectTakePhotoStep1(ratios[i]);
        AiFlowRatioDetectTakePhotoStep2(i);
    }
    AppFuncModuleGcodeScript("M104 S0");
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M140 S0");
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveZ(15.0f, 600.0f);
    APP_FUNC_WAIT_REPLY(10000);
    DetectMoveXy(150.0f, 150.0f, 12000.0f);
    APP_FUNC_WAIT_REPLY(10000);
    AppFuncModuleGcodeScript("M84");
    APP_FUNC_WAIT_REPLY(10000);
    aiTestRunning = 0;
    appFuncBusy = 0;
    return NULL;
}

int AppFuncModuleLaserTest(int cmd)
{
    int ret = 0;
    if (cmd == 6) {
        laserTestRunning = 0;
        appFuncBusy = 0;
        logcImpl(0, "Control/AppFuncModule.c:11214", "cancel laser test!\n");
    }
    if (appFuncBusy) {
        logcImpl(2, "Control/AppFuncModule.c:11218", "app fun module run busy!\n");
        return -1;
    }
    if (laserTestRunning) {
        logcImpl(1, "Control/AppFuncModule.c:11222", "laser testing\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:11225", "start laser test");
    if (cmd == 1) {
        logcImpl(0, "Control/AppFuncModule.c:11228", "laser test step 1 pthread create\n");
        pthread_create(&laserTestThread, NULL, LaserStep1Thread, NULL);
        pthread_detach(laserTestThread);
    } else if (cmd == 2) {
        logcImpl(0, "Control/AppFuncModule.c:11232", "laser test step 2 pthread create\n");
        pthread_create(&laserTestThread, NULL, LaserStep2Thread, NULL);
        pthread_detach(laserTestThread);
    } else if (cmd == 3) {
        ret = SwitchLaserTest(1);
    } else if (cmd == 4) {
        ret = SwitchLaserTest(0);
    } else if (cmd == 5) {
        logcImpl(0, "Control/AppFuncModule.c:11240", "laser flow detect test pthread create\n");
        pthread_create(&laserTestThread, NULL, FlowDetectThread, NULL);
        pthread_detach(laserTestThread);
    } else if (cmd == 7) {
        logcImpl(0, "Control/AppFuncModule.c:11244", "laser pressure test pthread create\n");
        pthread_create(&laserTestThread, NULL, LaserPressureThread, NULL);
        pthread_detach(laserTestThread);
    }
    logcImpl(1, "Control/AppFuncModule.c:11249", "end laser test");
    return ret;
}

int AppFuncModuleAiDetectTest(int cmd)
{
    int ret = 0;
    if (cmd == 0) {
        aiTestRunning = 0;
        appFuncBusy = 0;
        logcImpl(0, "Control/AppFuncModule.c:11268", "cancel aiDetect test!\n");
    }
    if (appFuncBusy) {
        logcImpl(2, "Control/AppFuncModule.c:11272", "app fun module run busy!\n");
        return -1;
    }
    if (aiTestRunning) {
        logcImpl(1, "Control/AppFuncModule.c:11276", "aiDetect testing\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:11279", "start aiDetect test");
    if (cmd == 1) {
        logcImpl(0, "Control/AppFuncModule.c:11282", "nozzle_cam flow_pa detect test pthread create\n");
        pthread_create(&aiTestThread, NULL, FlowPressureThread, NULL);
        pthread_detach(aiTestThread);
    } else if (cmd == 2) {
        logcImpl(0, "Control/AppFuncModule.c:11286", "nozzle_cam flow_em detect test pthread create\n");
        pthread_create(&aiTestThread, NULL, FlowRatioThread, NULL);
        pthread_detach(aiTestThread);
    }
    logcImpl(1, "Control/AppFuncModule.c:11291", "end laser test");
    return ret;
}

void AppFuncModuleSendLaserVersion(void)
{
    int fd = -1;
    if (ShareStateGetDeviceState().laserIsExist == 0) {
        logcImpl(2, "Control/AppFuncModule.c:11301", "laser no exists\n");
        return;
    }
    fd = AppFuncModuleConnectAiServer();
    if (fd <= 0) {
        logcImpl(2, "Control/AppFuncModule.c:11308", "connect ai server fail\n");
        return;
    }
    char version[256] = {0};
    AiServerGetLaserVersion(fd, version);
    logcImpl(1, "Control/AppFuncModule.c:11313", "laser version %s\n", version);
    char text[512] = {0};
    snprintf(text, sizeof(text), "9 %s", version);
    int len = strlen(text);
    MsgFrame frame;
    MSG_FRAME_FILL(frame, MSG_ORIGIN_DISPLAY, 6150, text, len);
    size_t size = len + 16;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    if (fd != 0) {
        close(fd);
    }
}

int AppFuncModuleFirstLayerDetect(char showStages)
{
    if (appFuncBusy) {
        logcImpl(2, "Control/AppFuncModule.c:11330", "app fun module run busy!\n");
        return -1;
    }
    logcImpl(1, "Control/AppFuncModule.c:11334", "start first layer detect");
    appFuncBusy = 1;
    int ret = FirstLayerDetect(showStages);
    appFuncBusy = 0;
    logcImpl(1, "Control/AppFuncModule.c:11341", "end first layer detect");
    return ret;
}

int AppFuncModuleAddGcodeMacro(struct json_object *gcodes, void (*callback)(int))
{
    if (gcodes == NULL || callback == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:11371", "gcode macro invalid data\n");
        return -1;
    }
    GcodeMacro *macro = malloc(sizeof(GcodeMacro));
    if (macro == NULL) {
        logcImpl(2, "Control/AppFuncModule.c:11378", "Unable to allocate memory\n");
        return -1;
    }
    __builtin_memset(macro, 0, sizeof(*macro));
    macro->gcodes = gcodes;
    macro->callback = callback;
    pthread_rwlock_wrlock(&gcodeMacroLock);
    ring_put_first(&macro->list, &gcodeMacroList);
    pthread_rwlock_unlock(&gcodeMacroLock);
    return 0;
}

static GcodeMacro *GcodeMacroFirst(void)
{
    if (gcodeMacroList.prev == NULL || gcodeMacroList.next == NULL) {
        return NULL;
    }
    if (ring_is_empty(&gcodeMacroList) != 0) {
        return NULL;
    }
    return RING_RECORD(gcodeMacroList.next, GcodeMacro, list);
}

static int GcodeMacroRemove(GcodeMacro *macro)
{
    if (ring_is_empty(&gcodeMacroList) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:11413", "linked list is empty\n");
        return -1;
    }
    pthread_rwlock_wrlock(&gcodeMacroLock);
    ring_take_clear(&macro->list);
    pthread_rwlock_unlock(&gcodeMacroLock);
    free(macro);
    macro = NULL;
    return 0;
}

static void AppFuncModuleGcodeMacroClear(void)
{
    if (ring_is_empty(&gcodeMacroList) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:11433", "linked list is empty\n");
        return;
    }
    GcodeMacro *macro = NULL;
    GcodeMacro *next = NULL;
    macro = RING_RECORD(gcodeMacroList.next, GcodeMacro, list);
    next = RING_RECORD(macro->list.next, GcodeMacro, list);
    while (&macro->list != &gcodeMacroList) {
        pthread_rwlock_wrlock(&gcodeMacroLock);
        ring_take_clear(&macro->list);
        pthread_rwlock_unlock(&gcodeMacroLock);
        free(macro);
        macro = NULL;
        macro = next;
        next = RING_RECORD(next->list.next, GcodeMacro, list);
    }
}

/* How a load or an unload runs: PrintfManager.c queues klippy's list of steps, GcodeMacroThread sends one step, waits
 * for its answer and sends the next. The callback gets the number of the step just sent, -1 for an answer without a
 * result, and always 100 at the end. The newest list runs first; AppFuncModuleSetMacroRunning(false) ends a run. */
static void GcodeMacroNext(GcodeMacro *macro, int *step)
{
    struct json_object *item = json_object_array_get_idx(macro->gcodes, *step);
    const char *gcode = json_object_get_string(item);
    (*step)++;
    if (strcmp(gcode, "LASER_CALIBRATION") == 0) {
        macro->callback(*step);
        LaserCalibrate();
        ControllerSyncPost("{}", 5001);
    } else {
        AppFuncModuleGcodeScript(gcode);
        macro->callback(*step);
    }
}

static void *GcodeMacroThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "GcodeMacro");
    while (1) {
        if (appFuncBusy || gcodeMacroRunning) {
            usleep(10000);
            continue;
        }
        GcodeMacro *macro = GcodeMacroFirst();
        if (macro != NULL) {
            appFuncBusy = 1;
            gcodeMacroRunning = 1;
            int step = 0;
            int count = json_object_array_length(macro->gcodes);
            AppFuncModuleSyncFlush();
            GcodeMacroNext(macro, &step);
            while (appFuncBusy && gcodeMacroRunning) {
                CmdSyncRecv_t reply = AppFuncModuleSyncRecv();
                if (reply.mtype != 0) {
                    struct json_object *root = json_tokener_parse(reply.buf);
                    if (SystemCmdJsonGet(root, "result", json_type_object) == NULL) {
                        macro->callback(-1);
                        if (root != NULL) {
                            json_object_put(root);
                        }
                        break;
                    }
                    json_object_put(root);
                    if (count <= step) {
                        break;
                    }
                    GcodeMacroNext(macro, &step);
                }
                usleep(10000);
            }
            if (!gcodeMacroRunning) {
                logcImpl(1, "Control/AppFuncModule.c:11528", "GcodeMacro execution end!");
            }
            macro->callback(100);
            GcodeMacroRemove(macro);
            appFuncBusy = 0;
            gcodeMacroRunning = 0;
        }
        usleep(10000);
    }
    return NULL;
}

static int AppFuncModuleGcodeMacroInit(void)
{
    logcImpl(1, "Control/AppFuncModule.c:11547", "gcode macro init");
    pthread_rwlock_init(&gcodeMacroLock, NULL);
    ring_clear(&gcodeMacroList);
    if (pthread_create(&gcodeMacroThread, NULL, GcodeMacroThread, NULL) != 0) {
        logcImpl(2, "Control/AppFuncModule.c:11553", "create pthread error!\n");
        return -1;
    }
    return 0;
}

void AppFuncModuleInit(void)
{
    logcImpl(1, "Control/AppFuncModule.c:11565", "funtion module init");
    AppFuncModuleGcodeMacroInit();
}

void AppFuncModuleReset(void)
{
    appFuncBusy = 0;
    AppFuncModuleGcodeMacroClear();
}
