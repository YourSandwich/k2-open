/* The form of a message on the socket. libdelivery.so 1.1.8.0, 0x11a38-0x11f68. GPLv3. */
#include "localData/dataProcess.h"

#include <string.h>

#include <iostream>

#include "logc.h"

int packData::maxPacketSize = 1024 * 1024;

std::shared_ptr<localData> packData::pack(const char *data, int length, unsigned int topic)
{
    if (length < 0 || length > maxPacketSize - (int)sizeof(packetHeader)) {
        logcImpl(3, "localData/dataProcess.cpp:7", "Invalid data to pack, len: %d, maxPacketSize: %d\n", length, maxPacketSize);
        return nullptr;
    }
    int size = length + sizeof(packetHeader);
    char *bytes = new char[size];
    packetHeader *header = (packetHeader *)bytes;
    header->length = length;
    header->topic = topic;
    if (data && length > 0)
        memcpy(bytes + sizeof(packetHeader), data, length);
    std::shared_ptr<localData> packet = std::make_shared<localData>(bytes, size, topic);
    return packet;
}

void unpackData::error_process()
{
    logcImpl(3, "localData/dataProcess.cpp:30", "unpackData error!!!!\n");
    reset();
}

void unpackData::reset()
{
    if (packet) {
        delete[] packet;
        packet = nullptr;
    }
    buffered = 0;
    packet_length = 0;
    received = 0;
    topic = 0;
}

int unpackData::unpack()
{
    if (packet == nullptr) {
        if (buffered < (int)sizeof(packetHeader))
            return 0;
        packetHeader *header = (packetHeader *)buffer;
        int length = header->length;
        if (length < 0 || length > packData::maxPacketSize - (int)sizeof(packetHeader)) {
            error_process();
            logcImpl(3, "localData/dataProcess.cpp:56", "Invalid packet length: %d, maxPacketSize: %d\n", length, packData::maxPacketSize);
            return -1;
        }
        packet_length = length;
        topic = header->topic;
        received = 0;
        if (length == 0) {
            memmove(buffer, buffer + sizeof(packetHeader), buffered - sizeof(packetHeader));
            buffered -= sizeof(packetHeader);
            generate_packet();
        } else {
            packet = new char[length];
            if (buffered - (int)sizeof(packetHeader) >= packet_length) {
                memcpy(packet, buffer + sizeof(packetHeader), packet_length);
                received = length;
                memmove(buffer, buffer + sizeof(packetHeader) + length, buffered - sizeof(packetHeader) - length);
                buffered -= (int)sizeof(packetHeader) + length;
                generate_packet();
            } else {
                memcpy(packet, buffer + sizeof(packetHeader), buffered - sizeof(packetHeader));
                received = buffered - sizeof(packetHeader);
                buffered = 0;
            }
        }
    } else {
        int missing = packet_length - received;
        if (buffered >= missing) {
            memcpy(packet + received, buffer, missing);
            received = packet_length;
            memmove(buffer, buffer + missing, buffered - missing);
            buffered -= missing;
            generate_packet();
        } else {
            memcpy(packet + received, buffer, buffered);
            received += buffered;
            buffered = 0;
        }
    }
    if (buffered >= (int)sizeof(packetHeader))
        unpack();
    return 0;
}

void unpackData::generate_packet()
{
    std::shared_ptr<localData> data = std::make_shared<localData>(packet, packet_length);
    data->topic = topic;
    if (callback)
        callback(data);
    packet = nullptr;
    packet_length = 0;
    received = 0;
}

int unpackData::process_data(char *data, int length)
{
    if (data == nullptr || length <= 0)
        return -1;
    if (buffered + length > (int)sizeof(buffer)) {
        error_process();
        logcImpl(3, "localData/dataProcess.cpp:125", "Buffer overflow, len: %d, maxPacketSize: %d\n", length, packData::maxPacketSize);
        return -1;
    }
    memcpy(buffer + buffered, data, length);
    buffered += length;
    return unpack();
}
