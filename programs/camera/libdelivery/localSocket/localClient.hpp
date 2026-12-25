/* The end of a local socket that connects. GPLv3. */
#ifndef LOCAL_CLIENT_HPP
#define LOCAL_CLIENT_HPP

#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>

#include "localSocket/localSocket.h"
#include "logc.h"

class localClient : public localSocket {
public:
    localClient(const std::string &path, std::shared_ptr<localEpoll> &epoll, const std::function<int(std::shared_ptr<localData> &)> &callback)
        : localSocket(path, epoll, callback, -1)
    {
        is_client = 1;
        create_socket();
        logcImpl(0, "localSocket/localClient.hpp:16", "new localClient socketId %d path:%s\n", fd, path.c_str());
    }

    virtual ~localClient() {}

    void create_socket()
    {
        fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd == -1)
            logcImpl(3, "localSocket/localClient.hpp:29", "socket creation failed");
        else
            update_status(SOCKET_CREATED);
        reset_buffer(askCacheSize, defaultCacheSize);
    }

    virtual bool connect_to_server()
    {
        unpacker.reset();
        if (fd == -1)
            create_socket();
        struct sockaddr_un address;
        memset(&address, 0, sizeof(address));
        address.sun_family = AF_UNIX;
        logcImpl(1, "localSocket/localClient.hpp:45", "Client %d connected to server %s\n", fd, path.c_str());
        strncpy(address.sun_path, path.c_str(), sizeof(address.sun_path) - 1);
        update_status(SOCKET_CONNECTING);
        if (connect(fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
            update_status(SOCKET_DISCONNECTED);
            return false;
        }
        set_epoll();
        logcImpl(1, "localSocket/localClient.hpp:55", "Client %d connected to server %s suc\n", fd, path.c_str());
        update_status(SOCKET_CONNECTED);
        return true;
    }
};

#endif
