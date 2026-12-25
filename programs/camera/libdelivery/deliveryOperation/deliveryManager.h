/* One station: its server, its thread, what it gives and what it gets. GPLv3. */
#ifndef DELIVERY_MANAGER_H
#define DELIVERY_MANAGER_H

#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "deliveryOperation/publishManager.hpp"
#include "deliveryOperation/subscribeManager.hpp"
#include "deliveryStation.h"
#include "interInclude/localEpoll.hpp"
#include "localSocket/localServer.h"
#include "timer/timerManager.h"

/* Holds the thread that asked until the answer is there. */
class waitReply {
public:
    waitReply(unsigned int topic, unsigned int timeout)
    {
        this->topic = topic;
        this->timeout = timeout;
    }

    std::shared_ptr<localData> wait()
    {
        std::unique_lock<std::mutex> lock(mutex);
        condition.wait_for(lock, std::chrono::seconds(timeout));
        finished = true;
        return data;
    }

    void notify(const std::shared_ptr<localData> &data)
    {
        std::unique_lock<std::mutex> lock(mutex);
        if (finished)
            return;
        this->data = data;
        condition.notify_one();
    }

private:
    unsigned int topic;
    unsigned int timeout; /* s */
    std::condition_variable condition;
    std::mutex mutex;
    bool finished = false;
    std::shared_ptr<localData> data;
};

class deliveryManager {
public:
    deliveryManager(unsigned short station);
    ~deliveryManager();
    bool start();
    bool stop();
    void run();
    void set_max_client(int count);
    void set_callback(deliveryCallback callback) { this->callback = callback; }
    std::shared_ptr<localData> ask(unsigned short station, unsigned short topic, unsigned short timeout, const char *data, int length);

private:
    void server_message_process(std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message);
    void client_message_process(std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message);
    bool reply_message_process(std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message);
    void subscribe_process(unsigned short station, char *data, int length, unsigned int what);
    void startCheckTimer();

    std::shared_ptr<localEpoll> epoll;
    std::shared_ptr<localServer> server;
    std::thread thread;
    unsigned short station;
    std::string path;
    bool running;
    deliveryCallback callback;
    std::thread::id thread_id;
    std::map<unsigned short, std::shared_ptr<waitReply>> waiting;
    std::mutex waiting_mutex;
    std::shared_ptr<deliveryTimer> timer;

public:
    std::shared_ptr<subscribeManager> subscriber;
    std::shared_ptr<publishManager> publisher;
    std::shared_ptr<timerManager> timers;
};

#endif
