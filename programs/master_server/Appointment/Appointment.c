/* A queue for print appointments that nobody writes to: it knows a test message and no other. master-server 1.1.8.0's
 * Appointment/Appointment.c (0x259d4-0x25d94), 1:1 reference in stock's function order. GPLv3. */
#define _GNU_SOURCE
#include "Appointment.h"

#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "logc.h"

enum { APPOINTMENT_QUEUE = 0x010540ef, QUEUE_FLAGS = 0x3b6 };

static int appointmentQueue = -1;
static ManagerHandle appointmentHandle;

static int AppointmentSend(void *msg, size_t len);

static void AppointmentOnTest(MsgFrame *msg)
{
    ManagerTest *request = manager_test__unpack(NULL, msg->len, msg->data);
    if (request == NULL) {
        logcImpl(2, "Appointment/Appointment.c:46", "unpack failed\n");
        return;
    }
    logcImpl(1, "Appointment/Appointment.c:50", "dialogue = %s\n", request->dialogue);
    manager_test__free_unpacked(request, NULL);
}

static void AppointmentDispatch(void)
{
    MsgFrame msg;
    ssize_t size = msgrcv(appointmentQueue, &msg, sizeof(msg), 0, 0);
    if (size > 0) {
        logcImpl(1, "Appointment/Appointment.c:66", "package len = %ld, origin %d, cmd %d, message len %ld", size,
                 msg.origin, msg.cmd, msg.len);
        switch (msg.cmd) {
        case 5000:
            AppointmentOnTest(&msg);
            break;
        default:
            logcImpl(2, "Appointment/Appointment.c:74", "msg cmd file !!! origin %d, cmd %d\n", msg.origin, msg.cmd);
            break;
        }
    }
}

static void *AppointmentThread(void *arg)
{
    (void)arg;
    pthread_setname_np(pthread_self(), "Appointment");
    appointmentQueue = msgget(APPOINTMENT_QUEUE, QUEUE_FLAGS);
    if (appointmentQueue == -1) {
        logcImpl(3, "Appointment/Appointment.c:94", "errno = %s\n", strerror(errno));
        logcImpl(3, "Appointment/Appointment.c:95", "create manager msg queue fail\n");
    }
    while (1) {
        AppointmentDispatch();
        usleep(10000);
    }
    return NULL;
}

ManagerHandle *AppointmentInit(void *arg)
{
    logcImpl(1, "Appointment/Appointment.c:115", "appointment init");
    int ret = pthread_create(&appointmentHandle.thread, NULL, AppointmentThread, arg);
    if (ret != 0) {
        logcImpl(3, "Appointment/Appointment.c:119", "create pthread error!\n");
        return NULL;
    }
    appointmentHandle.send = AppointmentSend;
    return &appointmentHandle;
}

static int AppointmentSend(void *msg, size_t len)
{
    if (appointmentQueue == -1) {
        logcImpl(2, "Appointment/Appointment.c:137", "message queue or semaphore not created\n");
        return -1;
    }
    int ret = msgsnd(appointmentQueue, msg, len, IPC_NOWAIT);
    if (ret == -1) {
        logcImpl(2, "Appointment/Appointment.c:144", "send msg fail, %s\n", strerror(errno));
    }
    return ret;
}

int AppointmentExceptionHandleSemPost(void)
{
    return 0;
}
