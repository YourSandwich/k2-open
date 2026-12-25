/* A local socket for several clients, with a thread that takes them in. GPLv3. */
#ifndef LOCAL_SOCKET_H
#define LOCAL_SOCKET_H

#include <pthread.h>
#include <stdbool.h>
#include <sys/socket.h>
#include <sys/un.h>

#define LOCAL_SOCKET_CLIENTS 6

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char *path;
    int fd;
    int clients[LOCAL_SOCKET_CLIENTS]; /* -1: free */
    pthread_mutex_t lock;
    struct sockaddr_un address;
    pthread_t thread;
    bool running;
} local_socket_t;

int local_socket_server_init(local_socket_t *server);
int local_socket_server_uninit(local_socket_t *server); /* frees server and its path */
int local_socket_client_connect(local_socket_t *client);
int local_socket_client_uninit(local_socket_t *client);

#ifdef __cplusplus
}
#endif

#endif
