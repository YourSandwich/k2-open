/* A test listener for debugging: takes "pause", "resume" and "stop" as text over UDP. It starts only while a file named
 * by FileManager.c exists, which stock does not create. master-server 1.1.8.0's App/UdpTestServer.c (0x251f4-0x259d4),
 * 1:1 reference in stock's function order. GPLv3. */
#include "UdpTestServer.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "FileManager.h"
#include "MasterServer.pb-c.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "logc.h"

enum { UDP_TEST_PORT = 7766, TEST_BLOCK = 10 * 1024 * 1024 };

static int UdpTestCommand(char *text)
{
    char *rest = NULL;
    char *word = strtok_r(text, " ", &rest);
    while (word != NULL) {
        if (strstr(word, "pause") != NULL) {
            GcodeCmd cmd = GCODE_CMD__INIT;
            MSG_FRAME_PACK(MSG_ORIGIN_APP, 6006, gcode_cmd, &cmd);
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        } else if (strstr(word, "resume") != NULL) {
            GcodeCmd cmd = GCODE_CMD__INIT;
            MSG_FRAME_PACK(MSG_ORIGIN_APP, 6008, gcode_cmd, &cmd);
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        } else if (strstr(word, "stop") != NULL) {
            GcodeCmd cmd = GCODE_CMD__INIT;
            MSG_FRAME_PACK(MSG_ORIGIN_APP, 6010, gcode_cmd, &cmd);
            MSG_SEND(MSG_ORIGIN_CONTROLLER, frame, size);
        } else if (strstr(word, "malloc") != NULL) {
            void *block = malloc(TEST_BLOCK);
            if (block == NULL) {
                logcImpl(3, "App/UdpTestServer.c:59", "malloc failed");
            } else {
                memset(block, 1, TEST_BLOCK);
            }
            logcImpl(1, "App/UdpTestServer.c:62", "now test memory malloc");
        }
        word = strtok_r(NULL, " ", &rest);
    }
    return 0;
}

static void *UdpTestThread()
{
    struct sockaddr_in address;
    struct sockaddr_in peer;
    memset(&address, 0, sizeof(address));
    memset(&peer, 0, sizeof(peer));
    int sock = -1;
    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        logcImpl(3, "App/UdpTestServer.c:85", "socket creation failed\n");
        return (void *)-1;
    }
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(UDP_TEST_PORT);
    if (bind(sock, (struct sockaddr *)&address, sizeof(address)) < 0) {
        logcImpl(3, "App/UdpTestServer.c:97", "bind failed\n");
        return (void *)-1;
    }
    socklen_t length = sizeof(peer);
    while (1) {
        char text[1024] = {0};
        recvfrom(sock, text, sizeof(text), MSG_WAITALL, (struct sockaddr *)&peer, &length);
        logcImpl(1, "App/UdpTestServer.c:107", "udp server recv = %s", text);
        UdpTestCommand(text);
        sendto(sock, "ok", 2, 0, (struct sockaddr *)&peer, length);
    }
}

int UdpTestServerInit(void)
{
    if (access(FileManagerGetDebugModePath(), F_OK) != 0) {
        logcImpl(2, "App/UdpTestServer.c:124", "No Create Udp Test Server Thread");
        return 0;
    }
    logcImpl(1, "App/UdpTestServer.c:127", "Create Udp Test Server Thread");
    pthread_t thread;
    int ret = pthread_create(&thread, NULL, UdpTestThread, NULL);
    if (ret != 0) {
        logcImpl(3, "App/UdpTestServer.c:133", "create pthread error!\n");
        return -1;
    }
    return 0;
}
