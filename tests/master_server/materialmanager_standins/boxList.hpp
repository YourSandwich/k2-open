/* The replay's boxList.hpp: the methods this part calls, forwarding to stock's entries in the shim; stock's sizes. */
#ifndef BOXLIST_HPP
#define BOXLIST_HPP

#include <string>

#include "ShareState.h"

struct json_object;

class boxList {
public:
    boxList();
    ~boxList();
    void parse(json_object *box);
    void parseRack(json_object *rack);
    json_object *toJson();
    void modify(json_object *param);
    void loadModifyFile();
    void getRackInfo();
    void updateTnnMap();
    bool setSelected(bool selected);
    bool getSlotInfo(unsigned char boxIndex, int slotIndex, BoxSlotInfo *info);

private:
    char raw[0x1c8];
};

#endif
