/* What this station gives to others. libdelivery.so 1.1.8.0, 0xe210-0xf134. GPLv3. */
#include "deliveryOperation/publishManager.hpp"

#include <iostream>

void publishManager::add_publish_worker(unsigned int station, std::shared_ptr<dataChannel> channel)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (workers.find(station) == workers.end()) {
        workers.emplace(station, std::make_shared<publishWorker>(station));
        workers[station]->channel = channel;
        channel->socket->station = station;
        if (status_callback)
            status_callback(station, STATION_ONLINE);
        logcImpl(0, "deliveryOperation/publishManager.cpp:17", "add_publish_worker %d\n", station);
    } else {
        workers[station]->channel = channel;
        if (status_callback)
            status_callback(station, STATION_ONLINE);
        logcImpl(2, "deliveryOperation/publishManager.cpp:22", "add_publish_worker %d exist\n", station);
    }
}

void publishManager::delete_publish_worker(unsigned int station)
{
    std::lock_guard<std::mutex> lock(mutex);
    auto found = workers.find(station);
    if (found != workers.end()) {
        workers.erase(found);
        logcImpl(0, "deliveryOperation/publishManager.cpp:33", "delete_publish_worker %d\n", station);
    }
}

void publishManager::check_connection()
{
    std::lock_guard<std::mutex> lock(mutex);
    for (auto worker = workers.begin(); worker != workers.end();) {
        if (worker->second->channel->get_status() == SOCKET_CLOSED) {
            if (status_callback)
                status_callback(worker->first, STATION_OFFLINE);
            worker = workers.erase(worker);
        } else {
            worker++;
        }
    }
}

void publishManager::add_publish_topic(unsigned int station, unsigned int topic)
{
    std::lock_guard<std::mutex> lock(mutex);
    auto found = workers.find(station);
    if (found != workers.end())
        found->second->add_topic(topic);
    else
        logcImpl(2, "deliveryOperation/publishManager.cpp:66", "add_publish_topic no find station id:%d", station);
}

void publishManager::delete_publish_topic(unsigned int station, unsigned int topic)
{
    std::lock_guard<std::mutex> lock(mutex);
    auto found = workers.find(station);
    if (found != workers.end())
        found->second->delete_topic(topic);
    else
        logcImpl(1, "deliveryOperation/publishManager.cpp:80", "delete topic no find station id:%d,topic:%d", station, topic);
}

void publishManager::add_publish_topics(unsigned int station, const std::vector<unsigned int> &topics)
{
    for (unsigned int topic : topics)
        add_publish_topic(station, topic);
}

int publishManager::publish(unsigned int topic, const char *data, int length)
{
    std::lock_guard<std::mutex> lock(mutex);
    for (auto worker : workers) {
        if (worker.second->has_topic(topic))
            worker.second->channel->send_message(data, length, topic);
    }
    return 0;
}

int publishManager::reply(unsigned short station, unsigned int topic, const char *data, int length)
{
    std::lock_guard<std::mutex> lock(mutex);
    for (auto worker : workers) {
        if (station == worker.second->station)
            worker.second->channel->send_message(data, length, topic);
    }
    return 0;
}

void publishManager::register_status_callback(std::function<void(unsigned short, stationStatus)> callback)
{
    status_callback = callback;
}
