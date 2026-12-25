/* One CFS slot: master-server 1.1.8.0's Control/MultiColor/slot.cpp, 1:1 reference. GPLv3. */
#include "slot.hpp"

#include <stdlib.h>
#include <json-c/json.h>

#include "JsonSet.hpp"
#include "logc.h"
#include "modifyFile.hpp"
#include "open_contracts.hpp"

int slot::update(const std::string &vender, const std::string &remain, const std::string &changeColorNum, int scrap,
                 const std::string &, const std::string &)
{
    int result = 0;
    times = atoi(changeColorNum.c_str()) + 1;
    material.scrap = scrap ? 1 : 0;
    filament::rfidState old = material.rfid;
    if (vender.empty() != true) {
        if (rfidData == NULL)
            rfidData = new rfidMaterial();
        if (rfidData->rfid == vender) {
        } else {
            if (vender == "-1") {
                if (material.rfid != filament::RFID_STATE_2 && material.rfid != filament::RFID_STATE_1) {
                    material.reset();
                    material.rfid = filament::RFID_STATE_0;
                }
                rfidData->rfid = "";
            } else if (vender == "none") {
                if (material.rfid == filament::RFID_STATE_2) {
                    material.reset();
                    rfidData->rfid = "";
                }
                material.rfid = filament::RFID_STATE_0;
                saveModifyFile(boxId, materialId, material);
            } else if (vender == "unknown") {
                if (material.editStatus != filament::EDIT_STATE_1)
                    material.editStatus = filament::EDIT_STATE_2;
                material.rfid = filament::RFID_STATE_1;
                rfidData->rfid = "";
            } else if (vender == "busy") {
                material.rfid = filament::RFID_STATE_3;
            } else {
                bool ok = rfidData->parse(vender);
                if (ok)
                    ok = rfidData->fill(material);
                if (ok) {
                    material.editStatus = filament::EDIT_STATE_0;
                    material.rfid = filament::RFID_STATE_2;
                } else {
                    if (material.editStatus != filament::EDIT_STATE_1)
                        material.editStatus = filament::EDIT_STATE_2;
                    material.rfid = filament::RFID_STATE_1;
                }
            }
            if (old != material.rfid) {
                if (material.rfid == filament::RFID_STATE_2 || material.rfid == filament::RFID_STATE_1)
                    result = 1;
                else
                    result = 2;
            }
        }
    }
    if (material.scrap == 1)
        result = 2;
    if (material.editStatus == filament::EDIT_STATE_0)
        material.remainLen = remain;
    else if (material.editStatus == filament::EDIT_STATE_2)
        material.remainLen = remain;
    return result;
}

json_object *slot::toJson()
{
    json_object *obj = json_object_new_object();
    set_string(obj, "materialId", materialId);
    set_int(obj, "state", state);
    set_int(obj, "times", times);
    set_string(obj, "remainLen", material.remainLen);
    if (material.rfid == filament::RFID_STATE_2 || material.rfid == filament::RFID_STATE_1)
        set_int(obj, "editStatus", material.editStatus);
    set_int(obj, "rfid", material.rfid);
    if (material.editStatus != filament::EDIT_STATE_2 &&
        (material.rfid == filament::RFID_STATE_2 || material.rfid == filament::RFID_STATE_1)) {
        set_string(obj, "filamentId", material.filamentId);
        set_string(obj, "color", material.color);
        set_string(obj, "brand", material.brand);
        set_string(obj, "name", material.name);
        set_string(obj, "materialType", material.materialType);
        jsonAddInt(obj, "minTemp", material.minTemp);
        jsonAddInt(obj, "maxTemp", material.maxTemp);
        set_string(obj, "pressure", material.pressure);
        set_string(obj, "maxVSpeed", material.maxVSpeed);
        if (material.filamentLen.empty() != true)
            set_string(obj, "filamentLen", material.filamentLen);
        jsonAddInt(obj, "scrap", material.scrap);
    }
    return obj;
}

void slot::modify(json_object *obj)
{
    if (obj == NULL)
        return;
    material.parse(obj);
}

void slot::dump()
{
    logcImpl(1, "Control/MultiColor/slot.cpp:116", "slotId: %s, state: %d, times: %d\n", materialId.c_str(), state,
             times);
    material.dump();
}
