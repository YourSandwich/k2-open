/* A local socket for several clients, with a thread that takes them in: stock's local_socket.c.
   cam_app 1.1.8.0, 0x198f4-0x1ab98; webrtc, 0x19e7c-0x1b120. Neither program calls it. GPLv3. */
#include "local_socket.h"

#include <errno.h>
#include <stdlib.h>
#include <sys/time.h>
#include <unistd.h>

#include "log.h"

#define LOG_FILE "local_socket.c"

static int local_socket_server_create(local_socket_t *server)
{
    struct timeval timeout = {.tv_sec = 1, .tv_usec = 0};
    if (server == NULL) {
        LOG(ERROR, 28, "data pointer is null!");
        return -1;
    }
    struct sockaddr_un *address = &server->address;
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        LOG(ERROR, 36, "socket()");
        goto end;
    }
    int ret = setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    if (ret != 0) {
        LOG(ERROR, 42, "set accept timeout fail!");
    }
    memset(address, 0, sizeof(*address));
    address->sun_family = AF_UNIX;
    snprintf(address->sun_path, sizeof(address->sun_path), "%s", server->path);
    ret = unlink(server->path);
    if (ret != 0 && ret != -ENOENT && ret != -EPERM) {
        LOG(ERROR, 52, "unlink()");
        goto end;
    }
    ret = bind(fd, (struct sockaddr *)address, sizeof(*address));
    if (ret != 0) {
        LOG(ERROR, 58, "bind()");
        goto end;
    }
    ret = listen(fd, 128);
    if (ret != 0) {
        LOG(ERROR, 64, "listen()");
        goto end;
    }
    return fd;
end:
    return -1;
}

void *local_socket_server_thread(void *arg)
{
    local_socket_t *server = arg;
    socklen_t length = sizeof(struct sockaddr_un);
    while (server->running) {
        int fd = accept(server->fd, (struct sockaddr *)&server->address, &length);
        if (fd == -1) {
            usleep(100000);
            continue;
        }
        pthread_mutex_lock(&server->lock);
        for (int i = 0; i < LOCAL_SOCKET_CLIENTS; i++) {
            if (server->clients[i] < 0) {
                server->clients[i] = fd;
                LOG(INFO, 93, "add new client, fd = %d", fd);
                break;
            }
            if (i == LOCAL_SOCKET_CLIENTS - 1) {
                LOG(ERROR, 98, "Support %d socket client only!, close fd: %d", LOCAL_SOCKET_CLIENTS, fd);
                close(fd);
            }
        }
        pthread_mutex_unlock(&server->lock);
    }
    LOG(ERROR, 106, "socket_server_thread will exit!");
    server->running = false;
    return NULL;
}

int local_socket_server_init(local_socket_t *server)
{
    int ret;
    if (server == NULL) {
        LOG(ERROR, 117, "data pointer is null!");
        return -1;
    }
    server->fd = local_socket_server_create(server);
    if (server->fd < 0) {
        LOG(ERROR, 123, "socket_server_create failed!");
        ret = -1;
        goto end;
    }
    server->running = true;
    memset(server->clients, -1, sizeof(server->clients));
    pthread_mutex_init(&server->lock, NULL);
    ret = pthread_create(&server->thread, NULL, local_socket_server_thread, server);
    if (ret != 0) {
        LOG(ERROR, 134, "create socket_server_thread failed!");
        goto end;
    }
    return 0;
end:
    return ret;
}

int local_socket_server_uninit(local_socket_t *server)
{
    if (server == NULL) {
        LOG(ERROR, 148, "data pointer is null!");
        return -1;
    }
    if (server->thread) {
        server->running = false;
        pthread_join(server->thread, NULL);
    }
    for (int i = 0; i < LOCAL_SOCKET_CLIENTS; i++) {
        if (server->clients[i] >= 0) {
            LOG(ERROR, 159, "socket server uninit, close client fd = %d", server->clients[i]);
            close(server->clients[i]);
            server->clients[i] = -1;
        }
    }
    if (server->fd >= 0) {
        close(server->fd);
    }
    pthread_mutex_destroy(&server->lock);
    if (server->path) {
        free(server->path);
    }
    free(server);
    server = NULL;
    return 0;
}

int local_socket_client_connect(local_socket_t *client)
{
    if (client == NULL) {
        LOG(ERROR, 186, "data pointer is null!");
        return -1;
    }
    struct sockaddr_un *address = &client->address;
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1) {
        LOG(ERROR, 194, "socket()");
        goto end;
    }
    memset(address, 0, sizeof(*address));
    address->sun_family = AF_UNIX;
    snprintf(address->sun_path, sizeof(address->sun_path), "%s", client->path);
    int ret = connect(fd, (struct sockaddr *)address, sizeof(*address));
    if (ret != 0) {
        LOG(ERROR, 205, "connect()");
        goto end;
    }
    return fd;
end:
    return -1;
}

int local_socket_client_uninit(local_socket_t *client)
{
    if (client == NULL) {
        LOG(ERROR, 219, "data pointer is null!");
        return -1;
    }
    if (client->fd >= 0) {
        close(client->fd);
    }
    if (client->path) {
        free(client->path);
    }
    free(client);
    client = NULL;
    return 0;
}
