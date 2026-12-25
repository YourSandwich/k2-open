/* A timer of the system behind a file descriptor. libdelivery.so 1.1.8.0, 0x151b8-0x15340. GPLv3. */
#include "deliveryTimer.h"

#include <string.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <iostream>

#include "logc.h"

deliveryTimer::deliveryTimer()
{
    fd = timerfd_create(CLOCK_MONOTONIC, 0);
    logcImpl(1, "timer/deliveryTimer.cpp:8", "deliveryTimer %d\n", fd);
    running = false;
}

deliveryTimer::~deliveryTimer()
{
    logcImpl(1, "timer/deliveryTimer.cpp:14", "~deliveryTimer %d\n", fd);
    if (fd != -1)
        close(fd);
}

int deliveryTimer::startTimer(struct itimerspec &spec)
{
    logcImpl(1, "timer/deliveryTimer.cpp:21", "startTimer %d\n", fd);
    if (fd == -1)
        return -1;
    if (running)
        return 0;
    running = true;
    return timerfd_settime(fd, 0, &spec, NULL);
}

int deliveryTimer::stopTimer()
{
    logcImpl(1, "timer/deliveryTimer.cpp:30", "stopTimer %d\n", fd);
    if (!running)
        return 0;
    struct itimerspec spec;
    memset(&spec, 0, sizeof(spec));
    running = false;
    return timerfd_settime(fd, 0, &spec, NULL);
}

int deliveryTimer::resetTimer(struct itimerspec &spec)
{
    if (!running)
        return 0;
    return timerfd_settime(fd, 0, &spec, NULL);
}

bool deliveryTimer::is_running()
{
    return running;
}
