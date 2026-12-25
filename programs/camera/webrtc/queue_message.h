/* The message queues between webrtc and app-server, and what one message is: webrtc 1.1.8.0, 0x1d090 and 0x1f97c. GPLv3. */
#ifndef QUEUE_MESSAGE_H
#define QUEUE_MESSAGE_H

#include <sys/ipc.h>
#include <sys/msg.h>

#define QUEUE_MQTT_OUT 0x01054115
#define QUEUE_HTTP_ANSWERS 0x01054116
#define QUEUE_MQTT_IN 0x01054117
#define QUEUE_HTTP_OFFERS 0x01054118
#define QUEUE_KIND_WEBRTC 1099
#define QUEUE_TEXT 8192

typedef struct QueueMessage {
    long type;
    int id;
    int kind;
    int length;
    char text[QUEUE_TEXT];
} QueueMessage;

#endif
