/* Function/multiColor/cloudGcode.h of stock 1.1.8.0's app-server: loads a G-code file the phone app names by its address, so
 * that its colours can be read before the print. GPLv3. */
#ifndef CLOUDGCODE_H
#define CLOUDGCODE_H

#include <string.h>
#include <time.h>

#include <algorithm>
#include <functional>
#include <map>
#include <string>

#include "MsgFrame.h"
#include "MsgSend.h"
#include "ServerMessage.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "crealityCloud.h"
#include "deviceinfo.h"
#include "logc.h"

#define FILES_KNOWN_FOR 6000 /* s */

class cloudGcode
{
    bool endsWith(std::string &text, const std::string &end)
    {
        if (text.length() < end.length()) {
            return false;
        }
        return std::equal(end.rbegin(), end.rend(), text.rbegin());
    }
    int onState(int now, std::string path)
    {
        logcImpl(1, "Function/multiColor/cloudGcode.h:31", "Download state = %d", now);
        state = now;
        if (now == CLOUD_DOWNLOAD_DONE) {
            std::string name(path);
            if (endsWith(name, ".gz")) {
                name.erase(name.end() - 3, name.end());
                std::string systemCmd = "gzip -df '" + path + "' > '" + name + "'";
                logcImpl(0, "Function/multiColor/cloudGcode.h:41", "systemCmd = %s\n", systemCmd.c_str());
                char res[1024] = {0};
                if (!SystemCmdGetOutput(systemCmd.c_str(), res, sizeof(res))) {
                    logcImpl(2, "Function/multiColor/cloudGcode.h:45", "system fail! res = %s\n", res);
                }
            }
            file = name;
            if (gcodeName.size()) {
                rename(file, gcodeName);
            }
            files[url] = file;
            logcImpl(1, "Function/multiColor/cloudGcode.h:53", "newGcodeName = %s", name.c_str());
        }
        if (!onlySend) {
            DownloadGcode download = DOWNLOAD_GCODE__INIT;
            download.has_state = 1;
            download.state = now;
            MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1007, download_gcode, &download);
            SendToManager(&frame, size);
        }
        return 0;
    }
    int onProgress(int now)
    {
        logcImpl(1, "Function/multiColor/cloudGcode.h:72", "Download Progress = %d", now);
        progress = now;
        crealitycloud_updateattr(ATTR_TELEMETRY, "dProgress", &now);
        if (!onlySend) {
            DownloadGcode download = DOWNLOAD_GCODE__INIT;
            download.has_progress = 1;
            download.progress = now;
            MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1007, download_gcode, &download);
            SendToManager(&frame, size);
        }
        if (cancelled) {
            return 1;
        }
        return 0;
    }
    void forgetOld()
    {
        if (time(NULL) - lastTime > FILES_KNOWN_FOR) {
            logcImpl(1, "Function/multiColor/cloudGcode.h:93", "clear map = %d", files.size());
            files.clear();
        }
        lastTime = time(NULL);
    }

public:
    cloudGcode()
    {
        lastTime = 0;
        state = CLOUD_DOWNLOAD_DONE;
        onlySend = 0;
        cancelled = 0;
    }
    int download(std::string &address, const std::string &name, int send)
    {
        if (state == CLOUD_DOWNLOAD_RUNNING) {
            logcImpl(3, "Function/multiColor/cloudGcode.h:104", "downloading gcode file");
            return -1;
        }
        onlySend = send;
        cancelled = 0;
        state = CLOUD_DOWNLOAD_RUNNING;
        forgetOld();
        forget(address);
        cloudDownloadOptions_t options;
        options.url = address;
        options.path = GetSdPath();
        options.onState = [this](int now, std::string path) { return onState(now, path); };
        options.onProgress = [this](int now) { return onProgress(now); };
        progress = 0;
        crealitycloud_updateattr(ATTR_TELEMETRY, "dProgress", &progress);
        if (crealitycloud_download_file(options)) {
            logcImpl(3, "Function/multiColor/cloudGcode.h:121", "downloading gcode file fail!");
            state = CLOUD_DOWNLOAD_FAILED;
            return -1;
        }
        url = address;
        gcodeName = name;
        return 0;
    }
    std::string getFile(const std::string &address) { return files[address]; }
    int getProgress() { return progress; }
    bool failed() { return state == CLOUD_DOWNLOAD_FAILED; }
    void forget(const std::string &address)
    {
        std::map<std::string, std::string>::iterator known = files.find(address);
        if (known != files.end()) {
            files.erase(known);
        }
    }
    void cancel(const std::string &address)
    {
        if (address == url && state == CLOUD_DOWNLOAD_RUNNING) {
            cancelled = 1;
        }
    }
    static void rename(std::string &path, const std::string &name)
    {
        size_t slash = path.rfind("/");
        if (slash != std::string::npos) {
            std::string part = path.substr(slash + 1, path.size() - slash - 5);
            path.insert(slash + 1, 1, '.');
            path += "/" + part + "_" + name;
        }
    }

private:
    std::map<std::string, std::string> files; /* by address */
    std::string url;
    std::string gcodeName;
    std::string file;
    unsigned long long lastTime;
    int progress;
    int state; /* CloudDownloadState_t */
    int onlySend;
    int cancelled;
};

#endif
