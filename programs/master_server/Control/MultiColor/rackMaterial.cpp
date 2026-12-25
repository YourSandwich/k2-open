/* The external filament rack's material: master-server 1.1.8.0's Control/MultiColor/rackMaterial.cpp, 1:1 reference.
 * GPLv3. */
#include "rackMaterial.hpp"

#include <json-c/json.h>

#include "JsonSet.hpp"
#include "logc.h"
#include "modifyFile.hpp"
#include "open_contracts.hpp"

int rackMaterial::parse(json_object *obj)
{
    if (obj == NULL)
        return -1;
    logcImpl(1, "Control/MultiColor/rackMaterial.cpp:7", "rackMaterial parse : %s", json_object_to_json_string(obj));
    std::string vender = get_string(obj, "vender");
    if (vender.empty())
        return -1;
    if (rfidData == NULL)
        rfidData = new rfidMaterial();
    // Stock's empty then-branch: a negated test compiles to an extra eor that stock's code lacks.
    if (rfidData->rfid == vender) {
    } else {
        bool ok = rfidData->parse(vender);
        if (ok)
            ok = rfidData->fill(*this);
        if (ok) {
            editStatus = EDIT_STATE_1;
            rfid = RFID_STATE_2;
        }
    }
    return 0;
}

bool rackMaterial::setSelected(bool value)
{
    if (selected == value)
        return false;
    selected = value;
    return true;
}

void rackMaterial::modify(json_object *obj)
{
    if (obj == NULL)
        return;
    filament::parse(obj);
    if (rfid != RFID_STATE_2)
        rfid = RFID_STATE_1;
    if (rfidData != NULL)
        rfidData->rfid = "";
    saveModifyFile("", "", *this);
}

json_object *rackMaterial::toJson()
{
    json_object *obj = json_object_new_object();
    set_bool(obj, "attach", attach);
    set_bool(obj, "selected", selected);
    set_int(obj, "rfid", rfid);
    set_int(obj, "editStatus", editStatus);
    set_string(obj, "filamentId", filamentId);
    set_string(obj, "color", color);
    set_string(obj, "brand", brand);
    set_string(obj, "name", name);
    set_string(obj, "materialType", materialType);
    jsonAddInt(obj, "minTemp", minTemp);
    jsonAddInt(obj, "maxTemp", maxTemp);
    set_string(obj, "pressure", pressure);
    set_string(obj, "maxVSpeed", maxVSpeed);
    return obj;
}
