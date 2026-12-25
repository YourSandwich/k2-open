/* One timer of the system, as a file descriptor. GPLv3. */
#ifndef DELIVERY_TIMER_H
#define DELIVERY_TIMER_H

#include <time.h>

class deliveryTimer {
public:
    deliveryTimer();
    ~deliveryTimer();
    int startTimer(struct itimerspec &spec); /* nothing happens when it runs already */
    int stopTimer();
    int resetTimer(struct itimerspec &spec); /* a new time for a timer that runs */
    bool is_running();

    int get_fd() const { return fd; }

private:
    int fd;
    bool running;
};

#endif
