/* A connection together with the function that gets its messages. GPLv3. */
#ifndef DATA_CHANNEL_HPP
#define DATA_CHANNEL_HPP

#include <functional>
#include <memory>
#include <string>

#include "localSocket/localClient.hpp"
#include "localSocket/localSocket.h"
#include "logc.h"

using messageCallback = std::function<void(std::shared_ptr<localSocket> &socket, std::shared_ptr<localData> &message)>;

class dataChannel {
public:
    /* Without a descriptor a client is made, which connects later. */
    dataChannel(const std::string &path, std::shared_ptr<localEpoll> &epoll, messageCallback callback, int fd = -1)
    {
        this->callback = callback;
        if (fd == -1) {
            socket = std::make_shared<localClient>(path, epoll, std::bind(&dataChannel::unpack_callback, this, std::placeholders::_1));
        } else {
            logcImpl(1, "localSocket/dataChannel.hpp:18", "Server Client %d connected now\n", fd);
            socket = std::make_shared<localSocket>(path, epoll, std::bind(&dataChannel::unpack_callback, this, std::placeholders::_1), fd);
            socket->set_epoll();
        }
    }

    int unpack_callback(std::shared_ptr<localData> &message)
    {
        if (callback)
            callback(socket, message);
        return 0;
    }

    void registor_status_callback(std::function<void(unsigned int, socketStatus &)> callback) { socket->registor_status_callback(callback); }
    socketStatus get_status() { return socket->get_status(); }
    bool send_message(const char *data, unsigned int length, unsigned int topic) { return socket->send_message(data, length, topic); }
    void close_connection() { socket->close_connection(); }
    bool connect_to_server() { return socket->connect_to_server(); }

    std::shared_ptr<localSocket> socket;
    messageCallback callback;
};

#endif
