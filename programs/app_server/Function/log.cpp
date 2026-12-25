/* Function/log.cpp of stock 1.1.8.0's app-server, 0x2dab8-0x2ea00: packs the printer's logs and settings and uploads them to the
 * cloud, asked for by the screen or by the phone app. GPLv3. */
#include "log.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>

#include <functional>
#include <iostream>
#include <string>
#include <thread>

#include "FileManager.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ServerMessage.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "compress_file.h"
#include "crealityCloud.h"
#include "logc.h"

typedef std::function<int(FileUploadState_t, int, void *)> UploadStateFn;

struct LogUpload {
    bool running;
    bool stopped;
    UploadStateFn onState;
    std::string path;
};

LogUpload upload;

static void OnCompress(int progress)
{
    if (upload.onState) {
        upload.onState(FILE_UPLOAD_PACKING, progress, NULL);
    }
}

static std::string PackLogs()
{
    char command[512];
    memset(command, 0, sizeof(command));
    char stamp[128];
    time_t now = time(NULL);
    struct tm *local = localtime(&now);
    strftime(stamp, sizeof(stamp), "%Y-%m-%d__%H-%M-%S", local);
    char *folder = FileManagerGetLogPath();
    char path[256];
    bzero(path, sizeof(path));
    snprintf(path, sizeof(path), "%slog-%s.7z", folder, stamp);
    SystemCmdWriteDeviceInfo(FileManagerGetTmpReadmeSystemInfoPath());
    snprintf(command, sizeof(command) - 1, FileManagerGetZipLogsCmd(), path, FileManagerGetLogPath(),
             FileManagerGetPrinterDataLogsPath(), FileManagerGetVarLogMessagesPath(), FileManagerGetConfigPath(),
             FileManagerGetTmpReadmeSystemInfoPath(), FileManagerGetHistoryPath(), FileManagerGetFaultCodePath(),
             "/tmp/mcu_update.log", FileManagerGetPrinterCfgPath(), FileManagerGetSwupdateLogPath());
    logcImpl(1, "Function/log.cpp:52", "export log size = %d cmd = %s\n", strlen(command), command);
    int ret = CompressFile(command, OnCompress);
    logcImpl(1, "Function/log.cpp:56", "compress log result = %d\n", ret);
    logcImpl(0, "Function/log.cpp:58", "done.\n");
    return access(path, R_OK) == 0 ? std::string(path) : "";
}

static int SendExportState(int state, int progress)
{
    ExportLogState message = EXPORT_LOG_STATE__INIT;
    switch (state) {
    case FILE_UPLOAD_PACKING:
        message.state = 10;
        break;
    case FILE_UPLOAD_RUNNING:
        message.state = 11;
        break;
    case FILE_UPLOAD_DONE:
        message.state = 12;
        break;
    case FILE_UPLOAD_FAILED:
        message.state = 13;
        break;
    case FILE_UPLOAD_CANCELLED:
        message.state = 14;
        break;
    default:
        message.state = 13;
        break;
    }
    message.progress = progress;
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1008, export_log_state, &message);
    return SendToManager(&frame, size);
}

static int OnLocalUploadState(FileUploadState_t state, int progress, void *)
{
    logcImpl(1, "Function/log.cpp:83", "upload local log state = %d,progress = %d", state, progress);
    MutableTypeData result = MUTABLE_TYPE_DATA__INIT;
    if (state == FILE_UPLOAD_DONE) {
        std::string logId = crealitycloud_get_logid(); /* stock's bug: it is gone before the message is packed */
        logcImpl(1, "Function/log.cpp:87", "uploadLogId = %s", logId.c_str());
        result.has_int_v = 1;
        result.int_v = 1;
        result.has_bytes_v = 1;
        result.bytes_v.data = (uint8_t *)logId.c_str();
        result.bytes_v.len = logId.length();
    } else if (state == FILE_UPLOAD_FAILED) {
        result.has_int_v = 1;
        result.int_v = 0;
    } else if (state == FILE_UPLOAD_CANCELLED) {
        result.has_int_v = 1;
        result.int_v = 2;
    }
    if (result.has_int_v == 1) {
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1132, mutable_type_data, &result);
        SendToManager(&frame, size);
    }
    SendExportState(state, progress);
    if (state == FILE_UPLOAD_DONE || state == FILE_UPLOAD_FAILED || state == FILE_UPLOAD_CANCELLED) {
        remove(upload.path.c_str());
        upload.stopped = false;
        upload.running = false;
    }
    return 0;
}

static void UpdateAppLogState(FileUploadState_t state)
{
    int value = 5;
    switch (state) {
    case FILE_UPLOAD_IDLE:
        value = 0;
        break;
    case FILE_UPLOAD_PACKING:
        value = 1;
        break;
    case FILE_UPLOAD_RUNNING:
        value = 2;
        break;
    case FILE_UPLOAD_DONE:
        value = 3;
        break;
    case FILE_UPLOAD_FAILED:
        value = 4;
        break;
    default:
        break;
    }
    logcImpl(1, "Function/log.cpp:136", "updateAppLogState = %d", value);
    if (value != 5) {
        crealitycloud_updateattr(ATTR_STATE, "logState", &value);
    }
}

static int OnAppUploadState(FileUploadState_t state, int progress, void *)
{
    logcImpl(1, "Function/log.cpp:143", "upload log state = %d,progress = %d", state, progress);
    SendExportState(state, progress);
    UpdateAppLogState(state);
    if (state == FILE_UPLOAD_DONE || state == FILE_UPLOAD_FAILED || state == FILE_UPLOAD_CANCELLED) {
        remove(upload.path.c_str());
        upload.stopped = false;
        upload.running = false;
    }
    return 0;
}

static void UploadThread()
{
    if (upload.onState) {
        upload.onState(FILE_UPLOAD_PACKING, 0, NULL);
    }
    upload.path = PackLogs();
    logcImpl(1, "Function/log.cpp:161", "upload log filename size %s", upload.path.c_str());
    if (upload.path.size() > 0) {
        if (!upload.stopped) {
            upload.onState(FILE_UPLOAD_RUNNING, 0, NULL);
            crealitycloud_upload_log(upload.path, upload.onState, NULL);
        } else if (upload.onState) {
            upload.onState(FILE_UPLOAD_CANCELLED, 0, NULL);
        }
    } else if (upload.onState) {
        upload.onState(FILE_UPLOAD_FAILED, 0, NULL);
    }
}

int Log_Upload_App()
{
    logcImpl(1, "Function/log.cpp:181", "Log_Upload_App");
    if (upload.running) {
        logcImpl(2, "Function/log.cpp:184", "log is uploading !!");
        return -1;
    }
    upload.running = true;
    upload.onState = OnAppUploadState;
    std::thread worker(UploadThread);
    worker.detach();
    return 0;
}

int Log_Upload_Local()
{
    logcImpl(1, "Function/log.cpp:196", "Log_Upload_Local");
    if (upload.running) {
        logcImpl(2, "Function/log.cpp:199", "log is uploading !!");
        return -1;
    }
    upload.running = true;
    upload.onState = OnLocalUploadState;
    std::thread worker(UploadThread);
    worker.detach();
    return 0;
}

int Log_Upload_Stop()
{
    logcImpl(1, "Function/log.cpp:211", "Log_Upload_Stop");
    if (!upload.running) {
        logcImpl(2, "Function/log.cpp:214", "no uploading !!");
        return -1;
    }
    upload.stopped = true;
    if (upload.onState) {
        upload.onState(FILE_UPLOAD_STOPPED, 0, NULL);
    }
    crealitycloud_stopload_log();
    return 0;
}

int Log_Upload_Init()
{
    upload.running = false;
    upload.stopped = false;
    crealitycloud_registorattr(ATTR_STATE, "logState", 0, 2);
    return 0;
}
