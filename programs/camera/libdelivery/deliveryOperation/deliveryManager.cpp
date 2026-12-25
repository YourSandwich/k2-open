/* One station: its server, its thread, what it gives and what it gets. libdelivery.so 1.1.8.0, 0xf134-0x1100c. GPLv3. */
#include "deliveryOperation/deliveryManager.h"

#include <iostream>

deliveryManager::deliveryManager(unsigned short station)
{
    this->station = station;
    path = localCommon::get_socket_path(station);
    epoll = std::make_shared<localEpoll>();
    server = std::make_shared<localServer>(path, epoll, [this](std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message) {
        server_message_process(socket, message);
    });
    subscriber = std::make_shared<subscribeManager>(station, epoll, [this](std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message) {
        client_message_process(socket, message);
    });
    publisher = std::make_shared<publishManager>();
    timers = std::make_shared<timerManager>(epoll);
    running = false;
    server->registor_client_remove([this](unsigned int) { startCheckTimer(); });
    timer = timers->createTimer([this](void *) { publisher->check_connection(); }, this);
}

deliveryManager::~deliveryManager()
{
    stop();
    logcImpl(1, "deliveryOperation/deliveryManager.cpp:30", "~deliveryManager\n");
    if (server) {
        server->stop();
        server.reset();
    }
    waiting_mutex.lock();
    for (auto wait = waiting.begin(); wait != waiting.end();)
        wait->second->notify(nullptr);
    waiting_mutex.unlock();
    timers->deleteTimer(timer);
    subscriber.reset();
    publisher.reset();
    timers.reset();
    epoll.reset();
    logcImpl(1, "deliveryOperation/deliveryManager.cpp:47", "~deliveryManager end\n");
}

void deliveryManager::startCheckTimer()
{
    struct itimerspec spec;
    spec.it_interval.tv_sec = 0;
    spec.it_interval.tv_nsec = 0;
    spec.it_value.tv_sec = 0;
    spec.it_value.tv_nsec = 1;
    if (timer->is_running())
        timer->resetTimer(spec);
    else
        timer->startTimer(spec);
}

void deliveryManager::subscribe_process(unsigned short station, char *data, int length, unsigned int what)
{
    if (length < (int)sizeof(int) || length % sizeof(int) != 0) {
        logcImpl(3, "deliveryOperation/deliveryManager.cpp:65", "subscribe_process len %d error\n", length);
        return;
    }
    int *topics = (int *)data;
    int count = length / (int)sizeof(int);
    for (int i = 0; i < count; i++) {
        int topic = topics[i];
        if (topic == -1)
            continue;
        logcImpl(0, "deliveryOperation/deliveryManager.cpp:75", "subscribe_process %s topic %d id %d\n",
                 what == SYSTEM_TOPIC_SUBSCRIBE ? "add" : "delete", topic, station);
        if (what == SYSTEM_TOPIC_SUBSCRIBE)
            publisher->add_publish_topic(station, topic);
        else
            publisher->delete_publish_topic(station, topic);
    }
}

void deliveryManager::server_message_process(std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message)
{
    if (!running)
        return;
    if (message->topic >= SYSTEM_TOPIC_EXPORT) {
        if (message->length < (int)sizeof(int)) {
            logcImpl(3, "deliveryOperation/deliveryManager.cpp:90", "server message parse failed, len <4");
            return;
        }
        int station = *(int *)message->data;
        switch (message->topic) {
        case SYSTEM_TOPIC_EXPORT: {
            if (station == -1)
                return;
            std::shared_ptr<dataChannel> client = server->get_client(socket->get_fd());
            if (client == nullptr)
                logcImpl(3, "deliveryOperation/deliveryManager.cpp:103", "server message process export failed,id %d ,stationid:%d", socket->get_fd(),
                         station);
            else
                publisher->add_publish_worker(station, client);
            break;
        }
        case SYSTEM_TOPIC_SUBSCRIBE:
        case SYSTEM_TOPIC_UNSUBSCRIBE:
            subscribe_process(station, message->data + sizeof(int), message->length - sizeof(int), message->topic);
            break;
        }
    } else if (callback) {
        callback(message->topic, message->data, message->length, socket);
    }
}

void deliveryManager::client_message_process(std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message)
{
    if (!running)
        return;
    if (message->topic < SYSTEM_TOPIC_EXPORT) {
        if (!reply_message_process(socket, message) && callback)
            callback(message->topic, message->data, message->length, socket);
    }
}

bool deliveryManager::reply_message_process(std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message)
{
    (void)socket;
    if (!running)
        return false;
    if (waiting.empty())
        return false;
    unsigned int topic = message->topic;
    std::shared_ptr<waitReply> wait;
    {
        std::lock_guard<std::mutex> lock(waiting_mutex);
        if (waiting.find(topic) == waiting.end())
            return false;
        wait = waiting[topic];
    }
    wait->notify(message);
    return true;
}

bool deliveryManager::start()
{
    running = true;
    if (!server->start()) {
        logcImpl(3, "deliveryOperation/deliveryManager.cpp:166", "server start failed!!!\n");
        running = false;
        return false;
    }
    thread = std::thread(&deliveryManager::run, this);
    return true;
}

bool deliveryManager::stop()
{
    if (!running)
        return false;
    logcImpl(1, "deliveryOperation/deliveryManager.cpp:177", "boxThread to join\n");
    running = false;
    startCheckTimer();
    if (thread.joinable())
        thread.join();
    logcImpl(1, "deliveryOperation/deliveryManager.cpp:183", "boxThread join end\n");
    return true;
}

void printf_thread_id(std::thread::id &id)
{
    logcImpl(1, "deliveryOperation/deliveryManager.cpp:190", "current thread id:%zd\n", std::hash<std::thread::id>()(id));
}

void deliveryManager::run()
{
    thread_id = std::this_thread::get_id();
    while (running)
        epoll->run(-1);
    logcImpl(1, "deliveryOperation/deliveryManager.cpp:200", ">>>>run end\n");
}

std::shared_ptr<localData> deliveryManager::ask(unsigned short station, unsigned short topic, unsigned short timeout, const char *data, int length)
{
    if (std::this_thread::get_id() == thread_id) {
        logcImpl(3, "deliveryOperation/deliveryManager.cpp:207", "synchronization ask can not in same thread");
        return nullptr;
    }
    std::shared_ptr<waitReply> wait = std::make_shared<waitReply>(topic, timeout);
    {
        std::lock_guard<std::mutex> lock(waiting_mutex);
        waiting[topic] = wait;
    }
    subscriber->askAsync(station, topic, data, length, true);
    std::shared_ptr<localData> reply = wait->wait();
    {
        std::lock_guard<std::mutex> lock(waiting_mutex);
        waiting.erase(topic);
    }
    return reply;
}

void deliveryManager::set_max_client(int count)
{
    server->set_max_client(count);
}
