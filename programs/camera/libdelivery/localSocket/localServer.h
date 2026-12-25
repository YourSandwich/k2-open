/* The end of a local socket that waits for others. GPLv3. */
#ifndef LOCAL_SERVER_H
#define LOCAL_SERVER_H

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "interInclude/localEpoll.hpp"
#include "localSocket/dataChannel.hpp"

class localServer {
public:
    localServer(const std::string &path, std::shared_ptr<localEpoll> &epoll, const messageCallback &callback);
    virtual ~localServer();
    virtual int epoll_callback(struct epoll_event *event);
    bool start();
    void stop();
    void set_max_client(int count);
    void registor_client_remove(std::function<void(unsigned int)> callback);
    std::shared_ptr<dataChannel> get_client(int id);
    void remove_client(int id);

private:
    int fd;
    messageCallback callback;
    std::string path;
    std::shared_ptr<localEpoll> epoll;
    epollHandler on_event;
    std::map<int, std::shared_ptr<dataChannel>> clients;
    std::mutex mutex;
    bool running = false;
    std::function<void(unsigned int)> remove_callback;
    int max_client = 32;
};

#endif
