/* One filament's material data: master-server 1.1.8.0's Control/MultiColor/filament.cpp (0x1a215c-0x1a2ce8).
 * Field names from its dump's format text; method names are ours (stock is stripped). GPLv3. */
#ifndef FILAMENT_HPP
#define FILAMENT_HPP

#include <string>

#include "JsonGet.hpp"

class filament {
public:
    enum rfidState { RFID_STATE_0, RFID_STATE_1, RFID_STATE_2, RFID_STATE_3, RFID_STATE_4 };
    enum editState { EDIT_STATE_0, EDIT_STATE_1, EDIT_STATE_2 };

    filament();
    void reset();
    void parse(json_object *obj);
    void dump();

    std::string filamentId;
    std::string remainLen;
    std::string brand;
    std::string name;
    std::string materialType;
    double density;
    std::string diameter;
    unsigned int minTemp;
    unsigned int maxTemp;
    std::string pressure;
    std::string maxVSpeed;
    std::string venderId;
    std::string color;
    std::string filamentLen;
    std::string serialNum;
    std::string reserve;
    rfidState rfid;
    editState editStatus;
    unsigned int scrap;
};

static_assert(sizeof(filament) == 0x158, "stock size");

#endif
