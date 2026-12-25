/* The end of a local socket that waits for others. libdelivery.so 1.1.8.0, 0x135ec-0x1438c. GPLv3. */
#include "localSocket/localServer.h"

#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <iostream>

#include "logc.h"

localServer::localServer(const std::string &path, std::shared_ptr<localEpoll> &epoll, const messageCallback &callback)
{
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1)
        logcImpl(3, "localSocket/localServer.cpp:6", "socket creation failed");
    this->callback = callback;
    this->path = path;
    this->epoll = epoll;
}

localServer::~localServer()
{
    stop();
}

bool localServer::start()
{
    if (running) {
        logcImpl(3, "localSocket/localServer.cpp:22", "server already running\n");
        return true;
    }
    struct sockaddr_un address;
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    strncpy(address.sun_path, path.c_str(), sizeof(address.sun_path) - 1);
    unlink(path.c_str());
    logcImpl(1, "localSocket/localServer.cpp:33", "start serverPath %s\n", path.c_str());
    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        logcImpl(3, "localSocket/localServer.cpp:36", "bind failed \n");
        return false;
    }
    logcImpl(1, "localSocket/localServer.cpp:40", "Server maxClient %d listening on %s\n", max_client, path.c_str());
    if (listen(fd, max_client) == -1) {
        logcImpl(3, "localSocket/localServer.cpp:44", "listen failed \n");
        return false;
    }
    if (!epoll->set_non_blocking(fd))
        return false;
    on_event.set([this](struct epoll_event *event) { epoll_callback(event); });
    running = true;
    if (!epoll->add(fd, &on_event)) {
        logcImpl(3, "localSocket/localServer.cpp:60", "epoll add fd failed\n");
        close(fd);
        fd = -1;
        return false;
    }
    return true;
}

void localServer::stop()
{
    if (!running)
        return;
    epoll->remove(fd);
    running = false;
    unlink(path.c_str());
    clients.clear();
    logcImpl(1, "localSocket/localServer.cpp:78", "Server closed\n");
    close(fd);
    fd = -1;
}

int localServer::epoll_callback(struct epoll_event *event)
{
    if (event->events & EPOLLIN) {
        struct sockaddr_un address;
        socklen_t length = sizeof(address);
        int id = accept(fd, (struct sockaddr *)&address, &length);
        if (id == -1)
            return 0;
        if (clients.size() >= (size_t)max_client) {
            logcImpl(3, "localSocket/localServer.cpp:93", "Server maxClient %d reached, reject client: %d\n", max_client, id);
            close(id);
            return 0;
        }
        std::shared_ptr<dataChannel> client = std::make_shared<dataChannel>(path, epoll, callback, id);
        client->registor_status_callback([this](unsigned int id, const socketStatus &status) {
            if (!running)
                return;
            if (status == SOCKET_CLOSED) {
                if (remove_callback)
                    remove_callback(id);
                remove_client(id);
            }
        });
        std::lock_guard<std::mutex> lock(mutex);
        clients[id] = client;
        logcImpl(1, "localSocket/localServer.cpp:107", "Server accept client: %d,now %d clients\n", id, clients.size());
    }
    return 0;
}

void localServer::remove_client(int id)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (clients.find(id) != clients.end())
        clients.erase(id);
    logcImpl(0, "localSocket/localServer.cpp:118", "localserver remove client: %d,now %d clients\n", id, clients.size());
}

std::shared_ptr<dataChannel> localServer::get_client(int id)
{
    std::lock_guard<std::mutex> lock(mutex);
    if (clients.find(id) != clients.end())
        return clients[id];
    return nullptr;
}

void localServer::registor_client_remove(std::function<void(unsigned int)> callback)
{
    remove_callback = callback;
}

void localServer::set_max_client(int count)
{
    max_client = count;
}
