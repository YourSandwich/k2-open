/* An event with flags that threads wait for, as an object with its functions in it. GPLv3. */
#include "std_event_signal.h"

#include <stdio.h>
#include <time.h>

#include "logc.h"

static void Destroy(EventSignal *self)
{
    pthread_mutex_destroy(&self->mutex);
    pthread_cond_destroy(&self->cond);
}

static int Wait(EventSignal *self, int timeoutMs)
{
    int flags;
    int error = 0;

    pthread_mutex_lock(&self->mutex);
    if (self->set) {
        logcImpl(1, "utils/std_event_signal.c:111",
                 "without enter pthread_cond_timedwait, Event already set. Return event: %d", self->flags);
        flags = self->flags;
        self->flags = 0;
        self->set = false;
        pthread_mutex_unlock(&self->mutex);
        return flags;
    }
    if (timeoutMs == -1) {
        while (!self->set)
            pthread_cond_wait(&self->cond, &self->mutex);
    } else {
        struct timespec until;

        clock_gettime(CLOCK_REALTIME, &until);
        until.tv_sec += timeoutMs / 1000;
        until.tv_nsec += timeoutMs % 1000 * 1000000;
        if (until.tv_nsec >= 1000000000) {
            until.tv_nsec -= 1000000000;
            until.tv_sec += 1;
        }
        error = pthread_cond_timedwait(&self->cond, &self->mutex, &until);
    }
    flags = error == 0 ? (int)self->flags : -1;
    self->flags = 0;
    self->set = false;
    pthread_mutex_unlock(&self->mutex);
    return flags;
}

static void RaiseOnly(EventSignal *self, unsigned int flags)
{
    pthread_mutex_lock(&self->mutex);
    self->flags = flags;
    self->set = true;
    pthread_cond_broadcast(&self->cond);
    pthread_mutex_unlock(&self->mutex);
}

static void RaiseWhenAll(EventSignal *self, unsigned int flags, unsigned int all)
{
    pthread_mutex_lock(&self->mutex);
    self->flags |= flags;
    if (self->flags == all) {
        self->set = true;
        pthread_cond_broadcast(&self->cond);
    }
    pthread_mutex_unlock(&self->mutex);
}

static void RaiseFlags(EventSignal *self, unsigned int flags)
{
    pthread_mutex_lock(&self->mutex);
    self->flags |= flags;
    self->set = true;
    pthread_cond_broadcast(&self->cond);
    pthread_mutex_unlock(&self->mutex);
}

static void Raise(EventSignal *self)
{
    RaiseFlags(self, 0);
}

int EventSignalInit(EventSignal *signal)
{
    int error = pthread_mutex_init(&signal->mutex, NULL);

    if (error != 0) {
        perror("pthread_mutex_init");
        return error;
    }
    error = pthread_cond_init(&signal->cond, NULL);
    if (error != 0) {
        perror("pthread_cond_init");
        pthread_mutex_destroy(&signal->mutex);
        return error;
    }
    signal->flags = 0;
    signal->set = false;
    signal->raise = Raise;
    signal->raiseFlags = RaiseFlags;
    signal->raiseWhenAll = RaiseWhenAll;
    signal->raiseOnly = RaiseOnly;
    signal->wait = Wait;
    signal->destroy = Destroy;
    return 0;
}
