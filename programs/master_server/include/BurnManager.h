/* master-server 1.1.7.0's Burn/BurnManager.c: the manager thread of the burn-server queues. Names are ours (stock is
 * stripped). */
#ifndef BURNMANAGER_H
#define BURNMANAGER_H

#include <pthread.h>
#include <stddef.h>

typedef struct {
    pthread_t thread;
    int (*post)(void *msg, size_t size);
} BurnManagerHandle;

BurnManagerHandle *BurnManagerInit(void *arg);
int BurnManagerPost(void *msg, size_t size);
int BurnManagerSendToServer(void *msg, size_t size);
int BurnManagerExceptionHandleSemPost(void); /* 1.1.8.0 0x4191c: does nothing */

#endif
