/* One CFS box and its slots: master-server 1.1.8.0's Control/MultiColor/box.cpp (0x194b00-0x19a778). Field names
 * from its JSON keys and dump text, the rest ours (stock is stripped). GPLv3. */
#ifndef BOX_HPP
#define BOX_HPP

#include "slot.hpp"

#include <map>
#include <string>

struct json_object;
struct BoxSlotInfo;

class box {
public:
    box(const std::string &id);
    ~box();
    void parse(json_object *obj);
    json_object *toJson();
    bool modifySlot(const std::string &letter, json_object *obj);
    bool getSlotInfo(const std::string &letter, BoxSlotInfo *info);
    void loadSlots(json_object *list);
    void dump();

    std::string name;
    std::string state;
    std::string filamentName;
    std::string temperature;
    std::string dryAndHumidity;
    std::string filamentDetected;
    double measuringWheel;
    std::string version;
    std::string sn;
    std::string type;
    int ac;
    std::string slotRfidScrap;
    json_object *uuid;
    json_object *materialBinStatus;
    std::map<std::string, slot *> slots;
    bool refresh;
};

static_assert(sizeof(box) == 0x120, "stock size");


#endif
