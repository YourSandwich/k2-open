/* What this station gets from others. libdelivery.so 1.1.8.0, 0xc0c0-0xe210. GPLv3. */
#include "deliveryOperation/subscribeManager.hpp"

#include <string.h>

#include <iostream>

subscribeManager::subscribeManager(unsigned int station, const std::shared_ptr<localEpoll> &epoll, const messageCallback &callback)
{
    this->station = station;
    this->epoll = epoll;
    this->callback = callback;
    status = STATION_UNKNOWN;
    closed = false;
    timers = std::make_shared<timerManager>(this->epoll);
    timer = timers->createTimer(
        [this](void *) {
            if (!closed)
                check_connect();
        },
        this);
}

subscribeManager::~subscribeManager()
{
    closed = true;
    timers->deleteTimer(timer);
    for (auto worker : workers)
        worker.second->close_channel();
    workers.clear();
}

void subscribeManager::startCheckTimer(int seconds)
{
    struct itimerspec spec;
    memset(&spec, 0, sizeof(spec));
    spec.it_value.tv_sec = seconds;
    spec.it_value.tv_nsec = 1;
    if (timer->is_running())
        timer->resetTimer(spec);
    else
        timer->startTimer(spec);
}

void subscribeManager::check_connect()
{
    for (auto worker : workers)
        worker.second->check_connect();
}

void subscribeManager::add_subscribe_topic(unsigned int station, unsigned int topic)
{
    mutex.lock();
    auto found = workers.find(station);
    if (found != workers.end()) {
        found->second->add_topic(topic);
        mutex.unlock();
        return;
    }
    workers.emplace(station, std::make_shared<subscribeWorker>(this->station, station));
    std::shared_ptr<subscribeWorker> worker = workers[station];
    mutex.unlock();
    worker->add_topic(topic);
    worker->set_status_callback([this](unsigned int station, bool online) {
        if (closed)
            return;
        stationStatus status = STATION_ONLINE;
        if (!online) {
            startCheckTimer(interval);
            status = STATION_OFFLINE;
        }
        if (this->status != status && status_callback) {
            this->status = status;
            status_callback(station, status);
        }
    });
    worker->create_channel(epoll, callback);
    startCheckTimer(0);
}

void subscribeManager::delete_subscribe_topic(unsigned int station, unsigned int topic)
{
    std::lock_guard<std::mutex> lock(mutex);
    auto found = workers.find(station);
    if (found != workers.end())
        found->second->delete_topic(topic);
}

void subscribeManager::register_status_callback(std::function<void(unsigned short, stationStatus)> callback)
{
    status_callback = callback;
}

int subscribeManager::askAsync(unsigned int station, unsigned int topic, const char *data, int length, bool wait)
{
    (void)wait;
    std::lock_guard<std::mutex> lock(mutex);
    auto found = workers.find(station);
    if (found != workers.end())
        found->second->send_message(topic, data, length);
    else
        logcImpl(3, "deliveryOperation/subscribeManager.cpp:101", "subscribeManager askAsync stationId %d not found\n", station);
    return 0;
}
