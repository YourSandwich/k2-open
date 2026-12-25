/* Method/objectsProto.cpp of stock 1.1.8.0's app-server: the objects of a print, packed for the cloud. GPLv3. */
#ifndef OBJECTSPROTO_H
#define OBJECTSPROTO_H

#include <string>

void LogPackedObjects(std::string &data);
std::string PackPrintObjects(std::string &text, int number, int maxLength);

#endif
