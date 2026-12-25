/* The mutex calls of stock 1.1.8.0's libCrLog.so. The file's name was chosen here. GPLv3. */
#include "CrLog.h"

int CrPthreadMutexInit(pthread_mutex_t *mutex, const pthread_mutexattr_t *attributes)
{
    return pthread_mutex_init(mutex, attributes);
}

int CrPthreadMutexLock(pthread_mutex_t *mutex)
{
    return pthread_mutex_lock(mutex);
}

int CrPthreadMutexUnLock(pthread_mutex_t *mutex)
{
    return pthread_mutex_unlock(mutex);
}

int CrPthreadMutexDestroy(pthread_mutex_t *mutex)
{
    return pthread_mutex_destroy(mutex);
}
