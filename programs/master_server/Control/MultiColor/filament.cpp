/* One filament's material data: master-server 1.1.8.0's Control/MultiColor/filament.cpp, 1:1 reference. GPLv3. */
#include "filament.hpp"

#include "open_contracts.hpp"
#include "logc.h"

filament::filament()
{
    rfid = RFID_STATE_0;
    editStatus = EDIT_STATE_2;
    density = 0;
    minTemp = 0;
    maxTemp = 0;
    remainLen = "-1";
    scrap = 0;
}

void filament::reset()
{
    rfid = RFID_STATE_0;
    editStatus = EDIT_STATE_2;
    filamentId = "";
    density = 0;
    minTemp = 0;
    maxTemp = 0;
    remainLen = "-1";
    brand = "";
    name = "";
    materialType = "";
    diameter = "";
    pressure = "";
    maxVSpeed = "";
    venderId = "";
    color = "";
    filamentLen = "";
    serialNum = "";
    reserve = "";
    scrap = 0;
}

void filament::parse(json_object *obj)
{
    if (obj == NULL)
        return;
    filamentId = get_string(obj, "filamentId");
    color = get_string(obj, "color");
    brand = get_string(obj, "brand");
    name = get_string(obj, "name");
    materialType = get_string(obj, "materialType");
    minTemp = get_int(obj, "minTemp", 0);
    maxTemp = get_int(obj, "maxTemp", 0);
    std::string pressureValue = get_string(obj, "pressure");
    if (pressureValue != "")
        pressure = get_string(obj, "pressure");
    if (name.empty() && brand.empty() && materialType.empty()) {
        editStatus = EDIT_STATE_2;
        rfid = RFID_STATE_1;
    } else {
        remainLen = "100";
        editStatus = EDIT_STATE_1;
        rfid = RFID_STATE_1;
    }
}

void filament::dump()
{
    logcImpl(1, "Control/MultiColor/filament.cpp:63",
             "filamentId:%s,remainLen:%s,brand:%s,name:%s,materialType:%s,density:%f,diameter:%s,minTemp:%d,"
             "maxTemp:%d,pressure:%s,maxVSpeed:%s,venderId:%s,color:%s,filamentLen:%s,serialNum:%s,reserve:%s,"
             "rfid:%d,editStatus:%d\n",
             filamentId.c_str(), remainLen.c_str(), brand.c_str(), name.c_str(), materialType.c_str(), density,
             diameter.c_str(), minTemp, maxTemp, pressure.c_str(), maxVSpeed.c_str(), venderId.c_str(),
             color.c_str(), filamentLen.c_str(), serialNum.c_str(), reserve.c_str(), rfid, editStatus);
}
