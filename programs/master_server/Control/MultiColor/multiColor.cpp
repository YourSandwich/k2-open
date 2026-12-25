/* master-server 1.1.8.0's Control/MultiColor/multiColor.cpp: the C interface of the material worker, which owns the
 * one materialManager. GPLv3. */
#include "multiColor.h"

#include "materialManager.hpp"

#include <json-c/json.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "binMaterial.hpp"
#include "colorMatch.hpp"
#include "logc.h"
#include "rfidMaterial.hpp"

materialManager multicolorManager;

void multicolor_init(void)
{
    multicolorManager.start();
}

void multicolor_add_task(const char *name, json_object *obj)
{
    json_object *json = nullptr;
    if (obj != nullptr) {
        json = json_object_get(obj);
    }
    logcImpl(1, "Control/MultiColor/multiColor.cpp:21", "multicolor_add_task %s\n", name);
    multicolorManager.addTask(materialTask(name, json));
}

void multicolor_add_all_task(const char *name, json_object *obj, const void *data, size_t len)
{
    json_object *json = nullptr;
    void *copy = nullptr;
    if (obj != nullptr) {
        json = json_object_get(obj);
    }
    logcImpl(1, "Control/MultiColor/multiColor.cpp:30", "multicolor_add_all_task %s\n", name);
    if (data != nullptr) {
        copy = malloc(len);
        if (copy != nullptr) {
            memcpy(copy, data, len);
        }
    }
    multicolorManager.addTask(materialTask(name, json, copy));
}

void multicolor_add_point_task(const char *name, const void *data, size_t len)
{
    logcImpl(1, "Control/MultiColor/multiColor.cpp:41", "multicolor_add_point_task %s\n", name);
    void *copy = malloc(len);
    if (copy == nullptr) {
        return;
    }
    memcpy(copy, data, len);
    multicolorManager.addTask(materialTask(name, copy));
}

void multicolor_match_file(const char *path, int *count)
{
    colorMatch::getInstance()->request(path, count);
}

bool multicolor_get_slot_info(unsigned char box, int slot, BoxSlotInfo *info)
{
    return multicolorManager.getSlotInfo(box, slot, info);
}

void multicolor_set_box_info(int box, int value, const char *text)
{
    binMaterialMap::getInstance()->set(std::string("T") + std::to_string(box), binMaterial(value, text));
}
