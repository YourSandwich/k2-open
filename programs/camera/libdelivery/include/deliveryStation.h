/* libdelivery.so's front door: a program with a number of its own hands topics to others on local sockets. GPLv3. */
#ifndef DELIVERY_STATION_H
#define DELIVERY_STATION_H

#include <functional>
#include <memory>
#include <string>

#include "deliveryTimer.h"
#include "localData.h"
#include "replyChannel.h"

enum stationStatus { STATION_ONLINE, STATION_OFFLINE, STATION_UNKNOWN };

/* Called for each message that another station sends to this one. */
using deliveryCallback = std::function<void(unsigned short topic, const char *data, int length, const std::shared_ptr<replyChannel> &reply)>;

class deliveryStation {
public:
    deliveryStation(unsigned short id, deliveryCallback callback, unsigned int max_client = 32);
    ~deliveryStation();
    void destroy();

    int set_max_packet_size(int size);
    int set_cache_size(int size);

    /* To those who subscribed to the topic here. */
    int publish(unsigned short topic, const std::string &data);
    int publish(unsigned short topic, const char *data, int length);
    /* To one of them. */
    int reply(unsigned short station, unsigned short topic, const std::string &data);
    int reply(unsigned short station, unsigned short topic, const char *data, int length);

    int subscribe(unsigned short station, unsigned short topic, unsigned short unused);
    int unsubscribe(unsigned short station, unsigned short topic);
    void register_status_callback(std::function<void(unsigned short station, stationStatus status)> callback);

    /* Sends to a station this one subscribed to; ask waits up to timeout seconds for a message with the same topic. */
    std::shared_ptr<localData> ask(unsigned short station, unsigned short topic, unsigned short timeout, const std::string &data);
    std::shared_ptr<localData> ask(unsigned short station, unsigned short topic, unsigned short timeout, const char *data, int length);
    int askAsync(unsigned short station, unsigned short topic, const std::string &data, bool wait);
    int askAsync(unsigned short station, unsigned short topic, const char *data, int length, bool wait);

    std::shared_ptr<deliveryTimer> createTimer(std::function<void(void *)> callback, void *argument);
    int deleteTimer(std::shared_ptr<deliveryTimer> &timer);

private:
    unsigned short id;
    std::shared_ptr<void> manager; /* a deliveryManager */
};

#endif
