/* Timers that call a function in the thread of the event loop. libdelivery.so 1.1.8.0, 0x14684-0x151b8. GPLv3. */
#include "timer/timerManager.h"

#include <stdint.h>
#include <unistd.h>

#include <iostream>

#include "logc.h"

timerChannel::timerChannel(std::shared_ptr<deliveryTimer> &timer, std::function<void(void *)> callback, void *argument)
{
    this->timer = timer;
    this->callback = callback;
    this->argument = argument;
    on_event.set([this](struct epoll_event *event) {
        if (event->events & EPOLLIN) {
            uint64_t expirations;
            if (read(this->timer->get_fd(), &expirations, sizeof(expirations)) != sizeof(expirations)) {
                logcImpl(3, "timer/timerManager.cpp:17", "read timerfd failed");
                return;
            }
            if (this->callback)
                this->callback(this->argument);
        }
    });
}

timerManager::timerManager(std::shared_ptr<localEpoll> &epoll)
{
    this->epoll = epoll;
}

timerManager::~timerManager()
{
    std::lock_guard<std::mutex> lock(mutex);
    for (auto entry = channels.begin(); entry != channels.end(); ++entry) {
        epoll->remove(entry->second->timer->get_fd());
        logcImpl(1, "timer/timerManager.cpp:37", "~timerManager() %d\n", entry->second->timer->get_fd());
        entry->second->timer->stopTimer();
        delete entry->second;
    }
}

std::shared_ptr<deliveryTimer> timerManager::createTimer(std::function<void(void *)> callback, void *argument)
{
    std::shared_ptr<deliveryTimer> timer = std::make_shared<deliveryTimer>();
    timerChannel *channel = new timerChannel(timer, callback, argument);
    std::lock_guard<std::mutex> lock(mutex);
    channels[timer.get()] = channel;
    epoll->add(timer->get_fd(), &channel->on_event);
    logcImpl(1, "timer/timerManager.cpp:50", "createTimer %d\n", timer->get_fd());
    return timer;
}

void timerManager::deleteTimer(std::shared_ptr<deliveryTimer> &timer)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (channels.find(timer.get()) == channels.end()) {
        logcImpl(3, "timer/timerManager.cpp:59", "timer not found");
        return;
    }
    timer->stopTimer();
    epoll->remove(timer->get_fd());
    delete channels[timer.get()];
    channels.erase(timer.get());
    logcImpl(1, "timer/timerManager.cpp:67", "deleteTimer now count %zd\n", channels.size());
}
