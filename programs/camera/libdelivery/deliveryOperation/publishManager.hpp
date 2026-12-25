/* What this station gives to others: one connection of each that asked, and the topics it wants. GPLv3. */
#ifndef PUBLISH_MANAGER_HPP
#define PUBLISH_MANAGER_HPP

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <vector>

#include "deliveryStation.h"
#include "localSocket/dataChannel.hpp"
#include "logc.h"

class publishWorker {
public:
    publishWorker(unsigned int station) { this->station = station; }
    ~publishWorker()
    {
        channel->registor_status_callback(nullptr);
        channel->close_connection();
        channel.reset();
    }

    void add_topic(unsigned int topic)
    {
        logcImpl(0, "deliveryOperation/publishManager.hpp:33", "publish station %d add topic %d\n", station, topic);
        if (topics.find(topic) == topics.end())
            topics.insert(topic);
    }

    void delete_topic(unsigned int topic)
    {
        logcImpl(0, "deliveryOperation/publishManager.hpp:42", "publish station %d delete topic %d\n", station, topic);
        auto found = topics.find(topic);
        if (found != topics.end())
            topics.erase(found);
    }

    bool has_topic(unsigned int topic) { return topics.find(topic) != topics.end(); }

    unsigned int station;
    std::set<unsigned int> topics;
    std::shared_ptr<dataChannel> channel;
};

class publishManager {
public:
    ~publishManager() { workers.clear(); }
    void add_publish_worker(unsigned int station, std::shared_ptr<dataChannel> channel);
    void delete_publish_worker(unsigned int station);
    void check_connection();
    void add_publish_topics(unsigned int station, const std::vector<unsigned int> &topics);
    void add_publish_topic(unsigned int station, unsigned int topic);
    void delete_publish_topic(unsigned int station, unsigned int topic);
    int publish(unsigned int topic, const char *data, int length);
    int reply(unsigned short station, unsigned int topic, const char *data, int length);
    void register_status_callback(std::function<void(unsigned short, stationStatus)> callback);

private:
    std::map<unsigned int, std::shared_ptr<publishWorker>> workers;
    std::mutex mutex;
    std::function<void(unsigned short, stationStatus)> status_callback;
};

#endif
