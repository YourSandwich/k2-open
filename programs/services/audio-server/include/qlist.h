/* qLibc's doubly linked list (https://github.com/wolkykim/qlibc, qlist.h and qinternal.h of 2015), as stock 1.1.8.0's
 * audio-server carries it: cut down to 13 functions, with a longer wait for the lock, and with its debug lines on. The
 * lock's macros take the line number that stock prints. (C) 2010-2015 Seungyoung Kim, BSD-2-Clause: LICENSE.qLibc. */
#ifndef QLIST_H
#define QLIST_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

typedef struct qmutex_s {
    pthread_mutex_t mutex;
    pthread_t owner;
    int count;
} qmutex_t;

typedef struct qlist_obj_s {
    void *data;
    size_t size;
    struct qlist_obj_s *prev;
    struct qlist_obj_s *next;
} qlist_obj_t;

typedef struct qlist_s {
    void *qmutex;
    size_t num;
    size_t max; /* 0: no limit */
    size_t datasum;
    qlist_obj_t *first;
    qlist_obj_t *last;
} qlist_t;

enum { QLIST_THREADSAFE = 1 };

qlist_t *qlist(int options);
size_t qlist_setsize(qlist_t *list, size_t max);
bool qlist_addat(qlist_t *list, int index, const void *data, size_t size);
bool qlist_addlast(qlist_t *list, const void *data, size_t size);
void *qlist_popat(qlist_t *list, int index, size_t *size);
void *qlist_popfirst(qlist_t *list, size_t *size);
bool qlist_removeat(qlist_t *list, int index);
bool qlist_removefirst(qlist_t *list);
size_t qlist_size(qlist_t *list);
size_t qlist_datasize(qlist_t *list);
void qlist_clear(qlist_t *list);
void qlist_lock(qlist_t *list);
void qlist_unlock(qlist_t *list);
void qlist_free(qlist_t *list);
void qlist_release(void *data); /* free() that takes NULL; stock's own addition, its name is made up */

#define Q_DEBUG(line, format, ...) printf("<<-DEBUG->> [%u] " format "\n", line, ##__VA_ARGS__)

#define Q_MUTEX_NEW(line, m, r)                                                                                        \
    do {                                                                                                               \
        qmutex_t *x = (qmutex_t *)calloc(1, sizeof(qmutex_t));                                                         \
        pthread_mutexattr_t _mutexattr;                                                                                \
        pthread_mutexattr_init(&_mutexattr);                                                                           \
        if (r == true) {                                                                                               \
            pthread_mutexattr_settype(&_mutexattr, PTHREAD_MUTEX_RECURSIVE);                                           \
        }                                                                                                              \
        int _ret = pthread_mutex_init(&(x->mutex), &_mutexattr);                                                       \
        pthread_mutexattr_destroy(&_mutexattr);                                                                        \
        if (_ret == 0) {                                                                                               \
            m = x;                                                                                                     \
        } else {                                                                                                       \
            Q_DEBUG(line, "Q_MUTEX: can't initialize mutex. [%d]", _ret);                                              \
            free(x);                                                                                                   \
            m = NULL;                                                                                                  \
        }                                                                                                              \
    } while (0)

/* Q_MUTEX_ENTER and Q_MUTEX_DESTROY hand their own x to this macro, so its x starts as itself: after a lock that was
 * waited for in vain, stock uses NULL here and ends with a fault. The bug is qLibc's. */
#define Q_MUTEX_LEAVE(line, m)                                                                                         \
    do {                                                                                                               \
        if (m == NULL) {                                                                                               \
            break;                                                                                                     \
        }                                                                                                              \
        qmutex_t *x = (qmutex_t *)m;                                                                                   \
        if (!pthread_equal(x->owner, pthread_self())) {                                                                \
            Q_DEBUG(line, "Q_MUTEX: unlock - owner mismatch.");                                                        \
        }                                                                                                              \
        if ((x->count--) < 0) {                                                                                        \
            x->count = 0;                                                                                              \
        }                                                                                                              \
        pthread_mutex_unlock(&(x->mutex));                                                                             \
    } while (0)

#define MAX_MUTEX_LOCK_WAIT 15000 /* 5000 in qLibc */

#define Q_MUTEX_ENTER(line, m)                                                                                         \
    do {                                                                                                               \
        if (m == NULL) {                                                                                               \
            break;                                                                                                     \
        }                                                                                                              \
        qmutex_t *x = (qmutex_t *)m;                                                                                   \
        while (true) {                                                                                                 \
            int _ret, i;                                                                                               \
            for (i = 0; (_ret = pthread_mutex_trylock(&(x->mutex))) != 0 && i < MAX_MUTEX_LOCK_WAIT; i++) {            \
                if (i == 0) {                                                                                          \
                    Q_DEBUG(line, "Q_MUTEX: mutex is already locked - retrying");                                      \
                }                                                                                                      \
                usleep(1);                                                                                             \
            }                                                                                                          \
            if (_ret == 0) {                                                                                           \
                break;                                                                                                 \
            }                                                                                                          \
            Q_DEBUG(line, "Q_MUTEX: can't get lock - force to unlock. [%d]", _ret);                                    \
            Q_MUTEX_LEAVE(line, x);                                                                                    \
        }                                                                                                              \
        x->count++;                                                                                                    \
        x->owner = pthread_self();                                                                                     \
    } while (0)

#define Q_MUTEX_DESTROY(line, m)                                                                                       \
    do {                                                                                                               \
        if (m == NULL) {                                                                                               \
            break;                                                                                                     \
        }                                                                                                              \
        qmutex_t *x = (qmutex_t *)m;                                                                                   \
        if (x->count != 0) {                                                                                           \
            Q_DEBUG(line, "Q_MUTEX: mutex counter is not 0.");                                                         \
        }                                                                                                              \
        int _ret;                                                                                                      \
        while ((_ret = pthread_mutex_destroy(&(x->mutex))) != 0) {                                                     \
            Q_DEBUG(line, "Q_MUTEX: force to unlock mutex. [%d]", _ret);                                               \
            Q_MUTEX_LEAVE(line, x);                                                                                    \
        }                                                                                                              \
        free(x);                                                                                                       \
    } while (0)

#endif
