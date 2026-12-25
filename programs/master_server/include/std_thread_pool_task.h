/* A pool of threads and the tasks they work off: master-server 1.1.8.0's utils/std_thread_pool_task.c. GPLv3. */
#ifndef STD_THREAD_POOL_TASK_H
#define STD_THREAD_POOL_TASK_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>

#include "linked_queue.h"

typedef struct ThreadTask {
    void *result;
    bool done;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    void (*put)(struct ThreadTask *self, void *result);
    void *(*get)(struct ThreadTask *self); /* waits for the result */
} ThreadTask;

/* What a pool's thread is called with. */
typedef struct ThreadWork {
    void (*run)(struct ThreadWork *self);
    void *arg;
    int number;
    ThreadTask *task;
} ThreadWork;

typedef struct ThreadPool {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    LinkedQueue tasks;
    bool stopped;
    pthread_t *threads;
    int threadCount;
    void (*init)(struct ThreadPool *self, int threads);
    void (*submit)(struct ThreadPool *self, void (*run)(ThreadWork *work), void *arg, int number, ThreadTask *task);
    void (*destroy)(struct ThreadPool *self); /* lets the threads end, waits for them */
    int (*queued)(struct ThreadPool *self);
    void (*clear)(struct ThreadPool *self);
} ThreadPool;

#ifndef __cplusplus
_Static_assert(offsetof(ThreadTask, get) == 0x54, "stock offset");
_Static_assert(sizeof(ThreadTask) == 0x58, "stock size (0x1adfb4)");
_Static_assert(offsetof(ThreadPool, stopped) == 0x54, "stock offset");
_Static_assert(offsetof(ThreadPool, submit) == 0x64, "stock offset");
_Static_assert(sizeof(ThreadPool) == 0x78, "stock size (0x1adf3c)");
#endif

ThreadPool *ThreadPoolCreate(int threads); /* 0x1adf3c */
ThreadTask *ThreadTaskCreate(void);        /* 0x1adfb4 */

#endif
