/* One CFS slot: master-server 1.1.8.0's Control/MultiColor/slot.cpp (0x19efcc-0x19fec4); its constructor and
 * destructor are header-inline (stock keeps them in box.cpp's object, 0x198638, 0x19876c). Names from its JSON keys
 * (its dump calls materialId "slotId"), the rest ours (stock is stripped). GPLv3. */
#ifndef SLOT_HPP
#define SLOT_HPP

#include <string>

#include "filament.hpp"
#include "rfidMaterial.hpp"

struct json_object;

class slot {
public:
    slot(const std::string &material, const std::string &box) : boxId(box), materialId(material)
    {
        state = 0;
        times = 0;
        rfidData = NULL;
    }
    ~slot()
    {
        if (rfidData != NULL) {
            delete rfidData;
            rfidData = NULL;
        }
    }
    int update(const std::string &vender, const std::string &remain, const std::string &changeColorNum, int scrap,
               const std::string &, const std::string &);
    json_object *toJson();
    void modify(json_object *obj);
    void dump();

    std::string boxId;
    std::string materialId;
    int state;
    int times;
    rfidMaterial *rfidData;
    filament material;
};

static_assert(sizeof(slot) == 0x198, "stock size");

#endif
