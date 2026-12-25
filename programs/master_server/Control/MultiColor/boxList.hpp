/* The CFS material model: master-server 1.1.8.0's Control/MultiColor/boxList.cpp (0x19b32c-0x19efcc), the boxes
 * and the rack the worker's tasks update and publish. Field names from its JSON keys and log texts, the rest ours
 * (stock is stripped). GPLv3. */
#ifndef BOXLIST_HPP
#define BOXLIST_HPP

#include "box.hpp"
#include "rackMaterial.hpp"

#include <map>
#include <mutex>
#include <string>

struct json_object;
struct BoxSlotInfo;

class boxList {
public:
    boxList();
    ~boxList();
    void parseBox(const std::string &id, json_object *obj);
    void parse(json_object *obj);
    void parseRack(json_object *obj);
    json_object *toJson();
    void modify(json_object *param);
    void loadModifyFile();
    void getRackInfo();
    void sendModifyScript(int addr, const std::string &num, const std::string &color, const std::string &filamentId);
    void updateTnnMap();
    bool setSelected(bool selected);
    bool getSlotInfo(unsigned char boxIndex, int slotIndex, BoxSlotInfo *info);
    void dump();

    int filament;
    std::string state;
    int autoRefill;
    int enable;
    int filamentUseup;
    json_object *sameMaterial;
    json_object *tnnMap;
    json_object *map;
    std::map<std::string, box *> boxes;
    rackMaterial rack;
    std::mutex mutex;
};

static_assert(sizeof(boxList) == 0x1c8, "stock size");

#endif
