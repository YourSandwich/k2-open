/* master-server 1.1.8.0's Upgrade/UpgradeManager.c: the upgrade manager's init and queue posts. Names are ours
 * (stock is stripped). */
#ifndef UPGRADEMANAGER_H
#define UPGRADEMANAGER_H

#include <stdbool.h>
#include <stddef.h>

#include "Main.h"

struct json_object;

ManagerHandle *UpgradeManagerInit(void *arg);
int UpgradeManagerPost(void *msg, size_t size);
int UpgradeManagerSendToServer(void *msg, size_t size);
int UpgradeManagerExceptionHandleSemPost(void); /* 0x11cb08: does nothing */

#endif
