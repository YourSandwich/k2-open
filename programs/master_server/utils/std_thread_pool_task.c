/* A pool of threads that work off a queue, and a result that another thread waits for. GPLv3. */
#define _GNU_SOURCE
#include "std_thread_pool_task.h"

#include <stdio.h>
#include <stdlib.h>

#include "logc.h"

static void Clear(ThreadPool *self)
{
    pthread_mutex_lock(&self->mutex);
    while (!LinkedQueueIsEmpty(&self->tasks)) {
        QueueNode *node = LinkedQueueTakeFirst(&self->tasks);

        free(node->data);
        free(node);
    }
    pthread_mutex_unlock(&self->mutex);
}

static int Queued(ThreadPool *self)
{
    int count;

    pthread_mutex_lock(&self->mutex);
    count = self->tasks.count;
    pthread_mutex_unlock(&self->mutex);
    return count;
}

static void Put(ThreadTask *self, void *result)
{
    pthread_mutex_lock(&self->mutex);
    self->result = result;
    self->done = true;
    pthread_cond_broadcast(&self->cond);
    pthread_mutex_unlock(&self->mutex);
}

static void Destroy(ThreadPool *self)
{
    pthread_mutex_lock(&self->mutex);
    self->stopped = true;
    pthread_cond_broadcast(&self->cond);
    pthread_mutex_unlock(&self->mutex);
    for (int i = 0; i < self->threadCount; i++)
        pthread_join(self->threads[i], NULL);
    free(self->threads);
    Clear(self);
    pthread_mutex_destroy(&self->mutex);
    pthread_cond_destroy(&self->cond);
    free(self);
}

static void Submit(ThreadPool *self, void (*run)(ThreadWork *work), void *arg, int number, ThreadTask *task)
{
    ThreadWork *work = malloc(sizeof(ThreadWork));

    if (work == NULL) {
        perror("Failed to allocate memory for task");
        return;
    }
    work->run = run;
    work->arg = arg;
    work->number = number;
    work->task = task;
    pthread_mutex_lock(&self->mutex);
    LinkedQueuePutLast(&self->tasks, work);
    pthread_cond_signal(&self->cond);
    pthread_mutex_unlock(&self->mutex);
}

static void *Get(ThreadTask *self)
{
    void *result;

    pthread_mutex_lock(&self->mutex);
    while (!self->done)
        pthread_cond_wait(&self->cond, &self->mutex);
    result = self->result;
    pthread_mutex_unlock(&self->mutex);
    return result;
}

static void *Work(void *arg)
{
    ThreadPool *self = arg;
    pthread_t thread = pthread_self();

    pthread_setname_np(thread, "ThreadPool");
    while (1) {
        QueueNode *node;
        ThreadWork *work;

        pthread_mutex_lock(&self->mutex);
        while (LinkedQueueIsEmpty(&self->tasks) && !self->stopped)
            pthread_cond_wait(&self->cond, &self->mutex);
        if (self->stopped && LinkedQueueIsEmpty(&self->tasks)) {
            pthread_mutex_unlock(&self->mutex);
            return NULL;
        }
        node = LinkedQueueTakeFirst(&self->tasks);
        work = node->data;
        free(node);
        pthread_mutex_unlock(&self->mutex);
        if (work != NULL) {
            if (work->run != NULL) {
                logcImpl(1, "utils/std_thread_pool_task.c:44", "Thread ID: %lu Task %d start", thread, work->number);
                work->run(work);
                logcImpl(1, "utils/std_thread_pool_task.c:46", "Task %d completed", work->number);
            }
            free(work);
        }
    }
}

static void Init(ThreadPool *self, int threads)
{
    self->threadCount = threads;
    self->stopped = false;
    self->threads = malloc(threads * sizeof(pthread_t));
    if (self->threads == NULL) {
        perror("Failed to allocate memory for threads");
        exit(1);
    }
    pthread_mutex_init(&self->mutex, NULL);
    pthread_cond_init(&self->cond, NULL);
    LinkedQueueInit(&self->tasks);
    for (int i = 0; i < threads; i++) {
        if (pthread_create(&self->threads[i], NULL, Work, self) != 0) {
            perror("Failed to create thread");
            self->stopped = true;
            for (int j = 0; j < i; j++)
                pthread_cancel(self->threads[j]);
            free(self->threads);
            exit(1);
        }
    }
}

ThreadPool *ThreadPoolCreate(int threads)
{
    ThreadPool *pool = malloc(sizeof(ThreadPool));

    if (pool == NULL) {
        perror("Failed to allocate memory for thread pool");
        exit(1);
    }
    pool->init = Init;
    pool->submit = Submit;
    pool->destroy = Destroy;
    pool->queued = Queued;
    pool->clear = Clear;
    Init(pool, threads);
    return pool;
}

ThreadTask *ThreadTaskCreate(void)
{
    ThreadTask *task = malloc(sizeof(ThreadTask));

    if (task == NULL) {
        perror("Failed to allocate memory for promise");
        exit(1);
    }
    task->done = false;
    pthread_mutex_init(&task->mutex, NULL);
    pthread_cond_init(&task->cond, NULL);
    task->put = Put;
    task->get = Get;
    return task;
}
