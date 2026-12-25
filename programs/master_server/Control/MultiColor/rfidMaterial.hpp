/* RFID material data: master-server 1.1.8.0's Control/MultiColor/rfidMaterial.cpp
 * (0x187da0-0x18cc2c). Field names from its dump's format text; other names are ours (stock is stripped). GPLv3. */
#ifndef RFIDMATERIAL_HPP
#define RFIDMATERIAL_HPP

#include <stdint.h>
#include <time.h>
#include <string>

#include "JsonGet.hpp"
#include "filament.hpp"

struct json_object;

/* The 40 letters of a tag: each field's length and place. */
static const int VENDER_LENGTH = 4, VENDER_PLACE = 5;
static const int FILAMENT_LENGTH = 6, FILAMENT_PLACE = 11;
static const int COLOR_LENGTH = 7, COLOR_PLACE = 17;
static const int METRES_LENGTH = 4, METRES_PLACE = 24;
static const int SERIAL_LENGTH = 6, SERIAL_PLACE = 28;
static const int RESERVE_LENGTH = 6, RESERVE_PLACE = 34;
static const int TAG_LENGTH = 40;

class rfidMaterial {
public:
    bool parse(const std::string &text);
    bool lookup(const std::string &id, filament &f);
    bool fill(filament &f);
    void dump();

    std::string rfid;
    std::string filamentId;
    std::string venderId;
    std::string color;
    std::string filamentlen;
    std::string serialNum;
    std::string reserve;
};

static_assert(sizeof(rfidMaterial) == 0xa8, "stock size");


#endif
