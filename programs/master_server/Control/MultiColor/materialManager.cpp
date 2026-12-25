/* master-server 1.1.8.0's Control/MultiColor/materialManager.cpp: the material worker's task table and task loop, and the
 * publish of the material model to its file, the shared memory and three managers. GPLv3. */
#include "materialManager.hpp"

#include <json-c/json.h>
#include <stdlib.h>
#include <string.h>

#include "Controller.h"
#include "FileManager.h"
#include "JsonSet.hpp"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "logc.h"
#include "open_contracts.hpp"

int materialManager::taskInit()
{
    boxlist.loadModifyFile();
    return 0;
}

materialManager::materialManager()
{
    taskMap["box"] = [this](materialTask &task) {
        boxlist.parse(task.json);
        updateToFileAddShm();
    };
    taskMap["rack"] = [this](materialTask &task) {
        boxlist.parseRack(task.json);
        updateToFileAddShm();
    };
    taskMap["modify"] = [this](materialTask &task) {
        boxlist.modify(task.json);
        updateToFileAddShm();
    };
    taskMap["updateTnnMap"] = [this](materialTask &) {
        boxlist.updateTnnMap();
        updateToFileAddShm();
    };
    taskMap["getRackInfo"] = [this](materialTask &) {
        boxlist.getRackInfo();
    };
    taskMap["setSelected"] = [this](materialTask &task) {
        bool changed = boxlist.setSelected(*(bool *)task.data);
        if (changed) {
            updateToFileAddShm();
        }
    };
    setWaitSeconds(600);
}

int materialManager::taskRun()
{
    while (taskQueue.size() != 0) {
        queueMutex.lock();
        materialTask task = taskQueue.front();
        taskQueue.pop_front();
        queueMutex.unlock();
        std::map<std::string, std::function<void(materialTask &)>>::iterator it = taskMap.find(task.name);
        if (it != taskMap.end()) {
            it->second(task);
        } else {
            logcImpl(3, "Control/MultiColor/materialManager.cpp:53", "taskRun nofind task %s \n", task.name.c_str());
        }
        if (task.json != nullptr) {
            json_object_put(task.json);
        }
        if (task.data != nullptr) {
            free(task.data);
        }
    }
    return 0;
}

void materialManager::addTask(const materialTask &task)
{
    std::lock_guard<std::mutex> lock(queueMutex);
    taskQueue.push_back(task);
    notify();
}

bool materialManager::getSlotInfo(unsigned char box, int slot, BoxSlotInfo *info)
{
    return boxlist.getSlotInfo(box, slot, info);
}

void materialManager::updateToFileAddShm()
{
    json_object *obj = boxlist.toJson();
    if (obj == nullptr) {
        return;
    }
    json_object_to_file_ext(FileManagerGetMaterialBoxInfoPath(), obj, JSON_C_TO_STRING_PRETTY);
    const char *text = json_object_to_json_string(obj);
    logcImpl(1, "Control/MultiColor/materialManager.cpp:82", "updateToFileAddShm : %s\n", text);
    ControllerWriteMaterialShm(text, strlen(text));
    MsgFrame frame;
    MSG_FRAME_FILL_EMPTY(frame, MSG_ORIGIN_CONTROLLER, 0x213a);
    size_t size = 0x10;
    MSG_SEND(MSG_ORIGIN_DISPLAY, frame, size);
    MSG_SEND(MSG_ORIGIN_APP, frame, size);
    MSG_SEND(MSG_ORIGIN_WEB, frame, size);
    json_object_put(obj);
}
