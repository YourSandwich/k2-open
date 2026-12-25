/* Waits for many file descriptors at once and calls the function that each was added with. GPLv3. */
#ifndef LOCAL_EPOLL_HPP
#define LOCAL_EPOLL_HPP

#include <errno.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <unistd.h>

#include <functional>
#include <string>

#include "interInclude/localCommon.hpp"
#include "logc.h"

/* What is called when something happens on a descriptor. */
struct epollHandler {
    void set(const std::function<void(struct epoll_event *event)> &function) { this->function = function; }

    std::function<void(struct epoll_event *event)> function;
};

class localEpoll {
public:
    localEpoll()
    {
        fd = epoll_create1(0);
        if (fd == -1)
            logcImpl(3, "interInclude/localEpoll.hpp:36", "epoll_create1 failed");
        name = localCommon::get_process_name();
        logcImpl(0, "interInclude/localEpoll.hpp:39", "localEpoll create epollFd:%d process:%s", fd, name.c_str());
        events = new struct epoll_event[MAX_EVENTS];
    }

    ~localEpoll()
    {
        if (events)
            delete[] events;
        if (fd != -1)
            close(fd);
    }

    bool add(int other, epollHandler *handler, unsigned int what = EPOLLIN)
    {
        struct epoll_event event;
        event.events = what;
        event.data.ptr = handler;
        if (epoll_ctl(fd, EPOLL_CTL_ADD, other, &event) == -1) {
            logcImpl(3, "interInclude/localEpoll.hpp:64", "epoll_ctl: EPOLL_CTL_ADD failed");
            return false;
        }
        return true;
    }

    void remove(int other) { epoll_ctl(fd, EPOLL_CTL_DEL, other, NULL); }

    bool change(int other, epollHandler *handler, unsigned int what)
    {
        struct epoll_event event;
        event.events = what;
        event.data.ptr = handler;
        if (epoll_ctl(fd, EPOLL_CTL_MOD, other, &event) == -1) {
            logcImpl(3, "interInclude/localEpoll.hpp:86", "epoll_ctl: EPOLL_CTL_MOD failed");
            return false;
        }
        return true;
    }

    void run(int timeout)
    {
        int count = epoll_wait(fd, events, max_events, timeout);
        if (count == -1) {
            if (errno == EINTR)
                return;
            logcImpl(3, "interInclude/localEpoll.hpp:96", "epoll_wait failed");
        }
        for (int i = 0; i < count; i++) {
            epollHandler *handler = (epollHandler *)events[i].data.ptr;
            if (handler)
                handler->function(&events[i]);
        }
    }

    static bool set_non_blocking(int other)
    {
        int flags = fcntl(other, F_GETFL, 0);
        if (flags == -1) {
            logcImpl(3, "interInclude/localEpoll.hpp:118", "fcntl F_GETFL");
            return false;
        }
        if (fcntl(other, F_SETFL, flags | O_NONBLOCK) == -1) {
            logcImpl(3, "interInclude/localEpoll.hpp:122", "fcntl F_SETFL");
            return false;
        }
        return true;
    }

private:
    static const int MAX_EVENTS = 32;

    int fd;
    int max_events = MAX_EVENTS;
    struct epoll_event *events;
    std::string name;
};

#endif
