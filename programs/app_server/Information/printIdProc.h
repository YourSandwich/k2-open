/* Information/printIdProc.h of stock 1.1.8.0's app-server: the cloud's id of the running print, kept in a file. GPLv3. */
#ifndef PRINTIDPROC_H
#define PRINTIDPROC_H

#include <json-c/json.h>

#include <string>

#include "FileManager.h"
#include "JsonInter.h"
#include "crealityCloud.h"
#include "logc.h"

class printIdProc
{
public:
    static void init()
    {
        json_object *info = json_object_from_file(FileManagerGetIotprintInfoPath());
        printId = JsonInter::getstring(info, "printId");
        workId = JsonInter::getint(info, "workId", 0);
        printFile = JsonInter::getstring(info, "printFile");
        logcImpl(1, "Information/printIdProc.h:21", "init WorkId = %d", workId);
        if (info) {
            json_object_put(info);
        }
    }
    static void save(const std::string &id)
    {
        json_object *info = json_object_new_object();
        JsonInter::add(info, "printId", id);
        JsonInter::add(info, "workId", workId);
        JsonInter::add(info, "printFile", printFile);
        json_object_to_file(FileManagerGetIotprintInfoPath(), info);
        if (info) {
            json_object_put(info);
        }
    }
    static void setPrintId(const std::string &id, bool now)
    {
        save(id);
        if (now) {
            printId = id;
            crealitycloud_set_printid(printId);
            crealitycloud_updateattr(ATTR_STATE, "printId", &printId);
        }
    }
    static void setWork(int id, const std::string &file)
    {
        workId = id;
        printFile = file;
        save(printId);
    }
    static int getWorkId()
    {
        logcImpl(1, "Information/printIdProc.h:59", "getWorkId = %d", workId);
        return workId;
    }
    static std::string getPrintFile()
    {
        logcImpl(1, "./Information/printIdProc.h:71", "getPrintFile = %s", printFile.c_str());
        return printFile;
    }
    static std::string getPrintId() { return printId; }
    static void setPrintFile(const std::string &file)
    {
        printFile = file;
        save(printId);
    }
    static void setFromCloud(int value) { fromCloud = value; }
    static int isFromCloud() { return fromCloud; }

    static std::string printId;
    static int workId;
    static std::string printFile;
    static int fromCloud;
};

#endif
