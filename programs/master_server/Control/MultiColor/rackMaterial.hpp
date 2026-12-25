/* The external filament rack's material: master-server 1.1.8.0's Control/MultiColor/rackMaterial.cpp
 * (0x19a778-0x19b32c). Names are ours (stock is stripped); the JSON keys are stock's. GPLv3. */
#ifndef RACKMATERIAL_HPP
#define RACKMATERIAL_HPP

#include "filament.hpp"
#include "rfidMaterial.hpp"

class rackMaterial : public filament {
public:
    rackMaterial()
    {
        attach = false;
        selected = false;
        rfidData = NULL;
    }
    ~rackMaterial()
    {
        if (rfidData != NULL)
            delete rfidData;
    }
    int parse(json_object *obj);
    bool setSelected(bool value);
    void modify(json_object *obj);
    json_object *toJson();

    bool attach;
    bool selected;
    rfidMaterial *rfidData;
};

static_assert(sizeof(rackMaterial) == 0x160, "stock size");

#endif
