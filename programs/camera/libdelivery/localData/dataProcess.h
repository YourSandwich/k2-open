/* The form of a message on the socket: its length, its topic, its bytes. GPLv3. */
#ifndef DATA_PROCESS_H
#define DATA_PROCESS_H

#include <functional>
#include <memory>

#include "localData.h"

struct packetHeader {
    int length;
    unsigned int topic;
};

class packData {
public:
    static std::shared_ptr<localData> pack(const char *data, int length, unsigned int topic);

    static int maxPacketSize;
};

/* Puts messages together again out of what the socket gives. */
class unpackData {
public:
    ~unpackData()
    {
        buffered = 0;
        if (packet) {
            delete[] packet;
            packet = nullptr;
        }
    }

    void set_callback(std::function<int(std::shared_ptr<localData> &)> callback) { this->callback = callback; }
    int process_data(char *data, int length);
    void reset();

private:
    void error_process();
    void generate_packet();
    int unpack();

    std::function<int(std::shared_ptr<localData> &)> callback;
    char buffer[2048];
    int buffered = 0;
    char *packet = nullptr;
    int packet_length = 0;
    int received = 0;
    unsigned int topic = 0;
};

#endif
