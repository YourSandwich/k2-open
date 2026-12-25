/* What this station gets from others: one connection to each, the topics it wants there, and the timer that connects again. GPLv3. */
#ifndef SUBSCRIBE_MANAGER_HPP
#define SUBSCRIBE_MANAGER_HPP

#include <mutex>

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "deliveryStation.h"
#include "interInclude/localCommon.hpp"
#include "interInclude/localEpoll.hpp"
#include "localSocket/dataChannel.hpp"
#include "logc.h"
#include "timer/timerManager.h"

class subscribeWorker {
public:
    subscribeWorker(unsigned int self, unsigned int station)
    {
        this->station = station;
        this->self = self;
        closed = false;
    }
    ~subscribeWorker() { channel->registor_status_callback(nullptr); }

    void set_status_callback(const std::function<void(unsigned int station, bool online)> &callback) { status_callback = callback; }

    void add_topic(unsigned int topic)
    {
        logcImpl(0, "deliveryOperation/subscribeManager.hpp:49", "subscribeWorker %d add topic %d\n", station, topic);
        if (std::find(topics.begin(), topics.end(), topic) == topics.end()) {
            topics.push_back(topic);
            send_topic(topic, SYSTEM_TOPIC_SUBSCRIBE);
        }
    }

    void delete_topic(unsigned int topic)
    {
        logcImpl(0, "deliveryOperation/subscribeManager.hpp:59", "subscribeWorker %d delete topic %d\n", station, topic);
        auto found = std::find(topics.begin(), topics.end(), topic);
        if (found != topics.end()) {
            topics.erase(found);
            send_topic(topic, SYSTEM_TOPIC_UNSUBSCRIBE);
        }
    }

    void create_channel(std::shared_ptr<localEpoll> &epoll, const messageCallback &callback)
    {
        std::string path = localCommon::get_socket_path(station);
        channel = std::make_shared<dataChannel>(path, epoll, callback, -1);
        channel->socket->station = station;
        channel->registor_status_callback([this](unsigned int, const socketStatus &status) {
            if (status == SOCKET_CONNECTED) {
                send_export();
                send_all_topics();
            }
            if (status_callback)
                status_callback(station, status == SOCKET_CONNECTED);
        });
    }

    void check_connect()
    {
        if (channel) {
            if (!closed && channel->get_status() != SOCKET_CONNECTED)
                channel->connect_to_server();
            channel->get_status();
        }
    }

    void close_channel()
    {
        closed = true;
        if (channel) {
            logcImpl(0, "deliveryOperation/subscribeManager.hpp:142", "subscribeWorker %d close channel\n", station);
            if (channel->get_status() == SOCKET_CONNECTED)
                channel->close_connection();
        }
    }

    void send_message(unsigned int topic, const char *data, int length)
    {
        if (channel && channel->get_status() == SOCKET_CONNECTED)
            channel->send_message(data, length, topic);
        else
            logcImpl(3, "deliveryOperation/subscribeManager.hpp:154", "subscribeWorker %d send message failed topic %d device offline\n", station,
                     topic);
    }

private:
    void send_topic(unsigned int topic, SYSTEM_TOPICS what)
    {
        if (channel && channel->get_status() == SOCKET_CONNECTED) {
            unsigned int message[2] = {self, topic};
            channel->send_message((const char *)message, sizeof(message), what);
        }
    }

    /* Asks the other station to send this one what it subscribes to. */
    void send_export()
    {
        if (channel && channel->get_status() == SOCKET_CONNECTED) {
            unsigned int message = self;
            logcImpl(0, "deliveryOperation/subscribeManager.hpp:111", "subscribeWorker %d send export\n", self);
            channel->send_message((const char *)&message, sizeof(message), SYSTEM_TOPIC_EXPORT);
        }
    }

    void send_all_topics()
    {
        if (channel && channel->get_status() == SOCKET_CONNECTED) {
            int size = (topics.size() + 1) * sizeof(unsigned int);
            char message[size];
            memset(message, 0, size);
            memcpy(message, &self, sizeof(self));
            int length = sizeof(self);
            for (const auto &topic : topics) {
                if (length <= size - (int)sizeof(topic)) {
                    memcpy(message + length, &topic, sizeof(topic));
                    length += sizeof(topic);
                }
            }
            logcImpl(0, "deliveryOperation/subscribeManager.hpp:133", "subscribeWorker %d send all topics\n", station);
            channel->send_message(message, length, SYSTEM_TOPIC_SUBSCRIBE);
        }
    }

    unsigned int self;
    unsigned int station;
    std::vector<unsigned int> topics;
    bool closed;
    std::function<void(unsigned int station, bool online)> status_callback;

public:
    std::shared_ptr<dataChannel> channel;
};

class subscribeManager {
public:
    subscribeManager(unsigned int station, const std::shared_ptr<localEpoll> &epoll, const messageCallback &callback);
    ~subscribeManager();
    void add_subscribe_topic(unsigned int station, unsigned int topic);
    void delete_subscribe_topic(unsigned int station, unsigned int topic);
    void register_status_callback(std::function<void(unsigned short, stationStatus)> callback);
    int askAsync(unsigned int station, unsigned int topic, const char *data, int length, bool wait);
    void check_connect();
    void startCheckTimer(int seconds);

    /* Nobody calls these two. What stock has here is not known: a use of the lock and one of std::bind show in the order of the
       library's helpers and type records in the object. */
    void set_interval(int seconds)
    {
        std::lock_guard<std::mutex> lock(mutex);
        interval = seconds;
    }
    std::function<void(void *)> get_check() { return std::bind(&subscribeManager::check_connect, this); }

private:
    std::map<unsigned int, std::shared_ptr<subscribeWorker>> workers;
    std::mutex mutex;
    std::shared_ptr<localEpoll> epoll;
    messageCallback callback;
    unsigned int station;
    std::function<void(unsigned short, stationStatus)> status_callback;
    stationStatus status;
    std::shared_ptr<timerManager> timers;
    std::shared_ptr<deliveryTimer> timer;
    int interval = 1; /* s */
    bool closed = false;
};

#endif
