/* The library's front door. libdelivery.so 1.1.8.0, 0x1100c-0x11a38. GPLv3. */
#include "deliveryStation.h"

#include <iostream>

#include "deliveryOperation/deliveryManager.h"

deliveryStation::deliveryStation(unsigned short id, deliveryCallback callback, unsigned int max_client) 
{
    this->id = id;
    std::shared_ptr<deliveryManager> manager = std::make_shared<deliveryManager>(this->id);
    this->manager = std::static_pointer_cast<void>(manager);
    manager->set_callback(callback);
    manager->set_max_client(max_client);
    manager->start();
}

deliveryStation::~deliveryStation()
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    manager->subscriber->register_status_callback(nullptr);
    manager->set_callback(nullptr);
    logcImpl(1, "deliveryStation/deliveryStation.cpp:20", "~deliveryStation\n");
    manager.reset();
}

void deliveryStation::destroy()
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    manager->stop();
}

int deliveryStation::set_max_packet_size(int size)
{
    packData::maxPacketSize = size;
    return size;
}

int deliveryStation::set_cache_size(int size)
{
    return localSocket::set_default_cache_size(size);
}

void deliveryStation::register_status_callback(std::function<void(unsigned short, stationStatus)> callback)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    manager->subscriber->register_status_callback(callback);
}

int deliveryStation::subscribe(unsigned short station, unsigned short topic, unsigned short unused)
{
    (void)unused;
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    manager->subscriber->add_subscribe_topic(station, topic);
    return 0;
}

int deliveryStation::unsubscribe(unsigned short station, unsigned short topic)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    manager->subscriber->delete_subscribe_topic(station, topic);
    return 0;
}

int deliveryStation::publish(unsigned short topic, const std::string &data)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->publisher->publish(topic, data.c_str(), data.size());
}

int deliveryStation::publish(unsigned short topic, const char *data, int length)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->publisher->publish(topic, data, length);
}

int deliveryStation::reply(unsigned short station, unsigned short topic, const std::string &data)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->publisher->reply(station, topic, data.c_str(), data.size());
}

int deliveryStation::reply(unsigned short station, unsigned short topic, const char *data, int length)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->publisher->reply(station, topic, data, length);
}

std::shared_ptr<localData> deliveryStation::ask(unsigned short station, unsigned short topic, unsigned short timeout, const std::string &data)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->ask(station, topic, timeout, data.c_str(), data.size());
}

std::shared_ptr<localData> deliveryStation::ask(unsigned short station, unsigned short topic, unsigned short timeout, const char *data, int length)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->ask(station, topic, timeout, data, length);
}

int deliveryStation::askAsync(unsigned short station, unsigned short topic, const std::string &data, bool wait)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->subscriber->askAsync(station, topic, data.c_str(), data.size(), wait);
}

int deliveryStation::askAsync(unsigned short station, unsigned short topic, const char *data, int length, bool wait)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->subscriber->askAsync(station, topic, data, length, wait);
}

std::shared_ptr<deliveryTimer> deliveryStation::createTimer(std::function<void(void *)> callback, void *argument)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    return manager->timers->createTimer(callback, argument);
}

int deliveryStation::deleteTimer(std::shared_ptr<deliveryTimer> &timer)
{
    std::shared_ptr<deliveryManager> manager = std::static_pointer_cast<deliveryManager>(this->manager);
    manager->timers->deleteTimer(timer);
    return 0;
}
