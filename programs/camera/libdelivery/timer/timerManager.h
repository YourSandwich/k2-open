/* Timers that call a function in the thread of the event loop. GPLv3. */
#ifndef TIMER_MANAGER_H
#define TIMER_MANAGER_H

#include <functional>
#include <map>
#include <memory>
#include <mutex>

#include "deliveryTimer.h"
#include "interInclude/localEpoll.hpp"

class timerChannel {
public:
    timerChannel(std::shared_ptr<deliveryTimer> &timer, std::function<void(void *)> callback, void *argument);

    std::function<void(void *)> callback;
    epollHandler on_event;
    void *argument;
    std::shared_ptr<deliveryTimer> timer;
};

class timerManager {
public:
    timerManager(std::shared_ptr<localEpoll> &epoll);
    ~timerManager();
    std::shared_ptr<deliveryTimer> createTimer(std::function<void(void *)> callback, void *argument);
    void deleteTimer(std::shared_ptr<deliveryTimer> &timer);

private:
    std::shared_ptr<localEpoll> epoll;
    std::mutex mutex;
    std::map<void *, timerChannel *> channels;
};

#endif
