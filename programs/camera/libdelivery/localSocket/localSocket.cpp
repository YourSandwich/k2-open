/* One connection on a local socket. libdelivery.so 1.1.8.0, 0x11f68-0x135ec. GPLv3. */
#include "localSocket/localSocket.h"

#include <errno.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <iostream>

#include "logc.h"

int localSocket::defaultCacheSize = 150 * 1024;
int localSocket::askCacheSize = 50 * 1024;

localSocket::localSocket(const std::string &path, std::shared_ptr<localEpoll> &epoll,
                         const std::function<int(std::shared_ptr<localData> &)> &callback, int fd)
{
    this->path = path;
    this->fd = fd;
    this->epoll = epoll;
    update_status(SOCKET_NONE);
    unpacker.set_callback(callback);
    if (fd != -1) {
        update_status(SOCKET_CONNECTED);
        reset_buffer(defaultCacheSize, askCacheSize);
    }
}

localSocket::~localSocket()
{
    close_connection();
}

bool localSocket::connect_to_server()
{
    return true;
}

int localSocket::set_default_cache_size(int size)
{
    defaultCacheSize = size;
    askCacheSize = size / 3;
    return size;
}

void localSocket::update_status(socketStatus status)
{
    if (this->status == status)
        return;
    this->status = status;
    if (status_callback)
        status_callback(fd, this->status);
}

void localSocket::reset_buffer(int send_size, int receive_size)
{
    if (setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &send_size, sizeof(send_size)) < 0)
        logcImpl(3, "localSocket/localSocket.cpp:48", "getsockopt SO_SNDBUF");
    if (setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &receive_size, sizeof(receive_size)) < 0)
        logcImpl(3, "localSocket/localSocket.cpp:53", "getsockopt SO_RCVBUF");
}

void localSocket::get_buffer()
{
    int send_size, receive_size;
    socklen_t length = sizeof(send_size);
    if (getsockopt(fd, SOL_SOCKET, SO_SNDBUF, &send_size, &length) < 0)
        logcImpl(3, "localSocket/localSocket.cpp:62", "getsockopt SO_SNDBUF");
    logcImpl(1, "localSocket/localSocket.cpp:64", "id %d send cach buffer size: %d\n", fd, send_size);
    length = sizeof(receive_size);
    if (getsockopt(fd, SOL_SOCKET, SO_RCVBUF, &receive_size, &length) < 0)
        logcImpl(3, "localSocket/localSocket.cpp:68", "getsockopt SO_RCVBUF");
    logcImpl(1, "localSocket/localSocket.cpp:70", "id %d recv cach buffer size: %d\n", fd, receive_size);
}

int localSocket::get_fd()
{
    return fd;
}

bool localSocket::set_epoll()
{
    on_event.set([this](struct epoll_event *event) { epoll_callback(event); });
    epoll->set_non_blocking(fd);
    if (!epoll->add(fd, &on_event)) {
        logcImpl(3, "localSocket/localSocket.cpp:83", "epoll add fd failed");
        return false;
    }
    return true;
}

void localSocket::registor_status_callback(std::function<void(unsigned int, socketStatus &)> callback)
{
    status_callback = callback;
}

int localSocket::check_pending(int max, std::shared_ptr<localData> &message)
{
    (void)max;
    std::lock_guard<std::mutex> lock(pending_mutex);
    if (pending_messages.size() > 0) {
        if (pending_messages.size() > (size_t)max_pending) {
            logcImpl(3, "localSocket/localSocket.cpp:98", "pendingMessages size: %zd, max: %zd\n", pending_messages.size(), max_pending);
            return -1;
        }
        pending_messages.push(message);
        return 1;
    }
    return 0;
}

bool localSocket::send_message(const char *data, unsigned int length, unsigned int topic)
{
    if (fd == -1 || status != SOCKET_CONNECTED) {
        logcImpl(3, "localSocket/localSocket.cpp:110", "Not connected to server, socketId: %d,status: %d\n", fd, status);
        return false;
    }
    std::lock_guard<std::mutex> lock(send_mutex);
    std::shared_ptr<localData> message = packData::pack(data, length, topic);
    if (message == nullptr) {
        logcImpl(3, "localSocket/localSocket.cpp:118", "pack data failed");
        return false;
    }
    int result = check_pending(max_pending, message);
    if (result == -1)
        return false;
    if (result == 1)
        return true;
    if (safe_send(message, false, 3) == -1) {
        logcImpl(3, "localSocket/localSocket.cpp:131", "write failed, socketId: %d\n", fd);
        return false;
    }
    return true;
}

bool localSocket::send_message(const std::string &data, unsigned int topic)
{
    return send_message(data.c_str(), data.size(), topic);
}

bool localSocket::reply(unsigned short topic, const char *data, int length)
{
    return send_message(data, length, topic);
}

bool localSocket::reply(unsigned short topic, const std::string &data)
{
    return send_message(data, topic);
}

int localSocket::epoll_callback(struct epoll_event *event)
{
    if (event->events & EPOLLIN) {
        char buffer[1024];
        int length;
        do {
            length = recv(fd, buffer, sizeof(buffer), MSG_NOSIGNAL);
            if (length == -1) {
                if (errno == EAGAIN)
                    break;
                logcImpl(3, "localSocket/localSocket.cpp:153", "Client %d read failed, errno: %d\n", fd, errno);
                return length;
            }
            if (length == 0) {
                logcImpl(1, "localSocket/localSocket.cpp:157", "Client %d Server disconnected\n", fd);
                close_connection();
                return length;
            }
            unpacker.process_data(buffer, length);
        } while (length > 0);
    }
    if (event->events & EPOLLOUT) {
        process_pending_messages();
        std::lock_guard<std::mutex> lock(pending_mutex);
        if (pending_messages.empty())
            epoll->change(fd, &on_event, EPOLLIN);
    }
    return 0;
}

void localSocket::disconnect()
{
    if (fd == -1)
        return;
    logcImpl(1, "localSocket/localSocket.cpp:182", "Client %d disconnected\n", fd);
    epoll->remove(fd);
    update_status(SOCKET_DISCONNECTED);
}

void localSocket::close_connection()
{
    if (fd == -1)
        return;
    logcImpl(1, "localSocket/localSocket.cpp:191", "Client %d closed\n", fd);
    epoll->remove(fd);
    close(fd);
    update_status(SOCKET_CLOSED);
    fd = -1;
    unpacker.reset();
    std::lock_guard<std::mutex> lock(pending_mutex);
    pending_messages = std::queue<std::shared_ptr<localData>>();
}

socketStatus localSocket::get_status()
{
    return status;
}

bool localSocket::is_write_ready(int timeout)
{
    if (fd == -1 || status != SOCKET_CONNECTED)
        return false;
    fd_set writable;
    FD_ZERO(&writable);
    FD_SET(fd, &writable);
    struct timeval wait;
    wait.tv_sec = timeout / 1000;
    wait.tv_usec = (timeout % 1000) * 1000;
    int result = select(fd + 1, NULL, &writable, NULL, &wait);
    return result > 0 && FD_ISSET(fd, &writable);
}

void localSocket::enable_write_monitoring()
{
    epoll->change(fd, &on_event, EPOLLIN | EPOLLOUT);
}

int localSocket::safe_send(std::shared_ptr<localData> &message, bool pending, int retries)
{
    if (message == nullptr || message->length == 0)
        return -1;
    size_t left = message->length;
    char *data = message->data;
    int retry = 0;
    while (left > 0) {
        if (fd == -1 || status != SOCKET_CONNECTED) {
            logcImpl(3, "localSocket/localSocket.cpp:245", "Not connected to server, socketId: %d,status: %d\n", fd, status);
            return -1;
        }
        int sent = send(fd, data, left, MSG_NOSIGNAL);
        if (sent > 0) {
            left -= sent;
            data += sent;
            retry = 0;
        } else if (sent == 0) {
            logcImpl(3, "localSocket/localSocket.cpp:255", "Client %d Connection closed while sending data\n", fd);
            return -1;
        } else {
            int error = errno;
            if (error == EAGAIN) {
                if (retry < retries) {
                    if (!is_write_ready(write_timeout)) {
                        std::lock_guard<std::mutex> lock(pending_mutex);
                        if (pending_messages.empty())
                            enable_write_monitoring();
                        message->shorten(data, left);
                        if (!pending)
                            pending_messages.push(message);
                        return 1;
                    }
                    retry++;
                    continue;
                }
            } else if (error == EPIPE) {
                logcImpl(3, "localSocket/localSocket.cpp:279", "Client %d Connection closed while sending data\n", fd);
                return -1;
            }
            logcImpl(3, "localSocket/localSocket.cpp:284", "Write failed, errno: %d, message: %s\n", error, strerror(error));
            return -1;
        }
    }
    return 0;
}

bool localSocket::process_pending_messages()
{
    {
        std::lock_guard<std::mutex> lock(pending_mutex);
        if (pending_messages.empty())
            return true;
    }
    int result = safe_send(pending_messages.front(), true, 3);
    if (result == 0)
        pending_messages.pop();
    return result != 0;
}

void localSocket::clear_socket_buffer()
{
    char buffer[1024];
    while (recv(fd, buffer, sizeof(buffer), 0) > 0)
        ;
}
