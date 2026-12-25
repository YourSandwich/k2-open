/* A thread that sends one file after the other, as slow as the service's limit says. web-server 1.1.8.0's sendFile, inline
 * from 0xb7294; the names of its members are ours. GPLv3. */
#ifndef SEND_FILE_H
#define SEND_FILE_H

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "HttpService.h"

struct SendFileTask {
    HttpContextPtr ctx;
    std::string path;
};

class sendFile {
private:
    bool take(SendFileTask &task)
    {
        std::lock_guard<std::mutex> lock(m_tasksMutex);
        if (m_tasks.size() > 0) {
            task = std::move(m_tasks.front());
            m_tasks.erase(m_tasks.begin());
            return true;
        }
        return false;
    }

    void run()
    {
        while (m_isRunning) {
            wait();
            if (sendNext() != 0) {
                break;
            }
        }
    }

    int wait()
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_cond.wait_for(lock, std::chrono::seconds(m_waitSeconds), [this] { return m_isNotified; });
        m_isNotified = false;
        return 0;
    }

    void notify()
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_isNotified = true;
        m_cond.notify_one();
    }

    int sendNext();

public:
    sendFile()
    {
        m_waitSeconds = 10;
        m_isRunning = true;
        m_isNotified = true;
        m_thread = std::thread(&sendFile::run, this);
    }

    virtual ~sendFile()
    {
        if (m_isRunning) {
            m_isRunning = false;
            notify();
            if (m_thread.joinable()) {
                m_thread.join();
            }
        }
    }

    void add(const HttpContextPtr &ctx, const std::string &path)
    {
        std::lock_guard<std::mutex> lock(m_tasksMutex);
        SendFileTask task;
        task.path = path;
        task.ctx = ctx;
        m_tasks.push_back(std::move(task));
        notify();
    }

private:
    std::thread m_thread;
    std::mutex m_mutex;
    std::condition_variable m_cond;
    unsigned int m_waitSeconds;
    bool m_isNotified;
    bool m_isRunning;
    std::vector<SendFileTask> m_tasks;
    std::mutex m_tasksMutex;
};

#endif
