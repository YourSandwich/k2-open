/* One connection on a local socket, from either end: sends whole messages and hands on those that arrive. GPLv3. */
#ifndef LOCAL_SOCKET_H
#define LOCAL_SOCKET_H

#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>

#include "interInclude/localEpoll.hpp"
#include "localData/dataProcess.h"
#include "replyChannel.h"

enum socketStatus { SOCKET_NONE, SOCKET_CREATED, SOCKET_CONNECTING, SOCKET_CONNECTED, SOCKET_DISCONNECTED, SOCKET_CLOSED };

class localSocket : public replyChannel {
public:
    localSocket(const std::string &path, std::shared_ptr<localEpoll> &epoll, const std::function<int(std::shared_ptr<localData> &)> &callback,
                int fd);
    virtual ~localSocket();
    virtual bool reply(unsigned short topic, const char *data, int length);
    virtual bool reply(unsigned short topic, const std::string &data);
    virtual int epoll_callback(struct epoll_event *event);
    virtual bool connect_to_server();

    static int set_default_cache_size(int size);

    bool send_message(const char *data, unsigned int length, unsigned int topic);
    bool send_message(const std::string &data, unsigned int topic);
    void registor_status_callback(std::function<void(unsigned int, socketStatus &)> callback);
    bool set_epoll();
    int get_fd();
    socketStatus get_status();
    void disconnect();
    void close_connection();

protected:
    void update_status(socketStatus status);
    void reset_buffer(int send_size, int receive_size);
    void get_buffer();
    bool is_write_ready(int timeout);
    void enable_write_monitoring();
    void clear_socket_buffer();
    int check_pending(int max, std::shared_ptr<localData> &message);
    int safe_send(std::shared_ptr<localData> &message, bool pending, int retries);
    bool process_pending_messages();

    static int askCacheSize;
    static int defaultCacheSize;

    std::string path;
    std::shared_ptr<localEpoll> epoll;
    epollHandler on_event;
    unpackData unpacker;
    int fd;
    socketStatus status;
    std::function<void(unsigned int, socketStatus &)> status_callback;
    int is_client = 0;
    int max_retries = 3;
    int max_pending = 15;
    int write_timeout = 10; /* ms */
    std::queue<std::shared_ptr<localData>> pending_messages;
    std::mutex pending_mutex;
    std::mutex send_mutex;
    bool unknown = false;
};

#endif
