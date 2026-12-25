/* materialManager: master-server 1.1.8.0's Control/MultiColor/materialManager.cpp, the CFS material worker (vtable
 * 0x1ff410, sizeof 0x278), its task and its free JSON helpers. Class and task names are stock's (RTTI, the lambda
 * symbols); member, method and helper names are ours. */
#ifndef MATERIALMANAGER_HPP
#define MATERIALMANAGER_HPP

#include <deque>
#include <functional>
#include <map>
#include <string>

#include "condTask.hpp"
#include "boxList.hpp"
#include "filament.hpp"

struct json_object;

struct materialTask {
    materialTask(const std::string &name, json_object *json) : name(name), json(json), data(nullptr) {}
    materialTask(const std::string &name, json_object *json, void *data) : name(name), json(json), data(data) {}
    materialTask(const std::string &name, void *data) : name(name), json(nullptr), data(data) {}

    std::string name;
    json_object *json;
    void *data;
};

static_assert(sizeof(materialTask) == 0x20, "stock size, 0x1a0b50");

class materialManager : public condTask {
public:
    materialManager();
    ~materialManager() {}
    int taskRun() override;
    int taskInit() override;
    void addTask(const materialTask &task);
    bool getSlotInfo(unsigned char box, int slot, BoxSlotInfo *info);
    void updateToFileAddShm();

private:
    std::map<std::string, std::function<void(materialTask &)>> taskMap;
    std::deque<materialTask> taskQueue;
    std::mutex queueMutex;
    boxList boxlist;
};

static_assert(sizeof(materialManager) == 0x278, "stock size, deleting destructor 0x18464c");


#endif
