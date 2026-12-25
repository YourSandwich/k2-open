/* A task in a thread of its own that wakes after some seconds or when it is notified: header code of stock 1.1.8.0's
 * app-server. The class and preHook, taskRun, afterHook, run and NotifyOne have stock's names. GPLv3. */
#ifndef CONDTASK_H
#define CONDTASK_H

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

class condTask
{
    void run()
    {
        if (preHook() != 0) {
            return;
        }
        while (running) {
            wait();
            if (taskRun() != 0) {
                break;
            }
        }
        if (afterHook() != 0) {
            return;
        }
    }

public:
    condTask()
    {
        running = false;
        notified = false;
        waitSeconds = 1;
    }
    virtual ~condTask() { stop(); }
    virtual int taskRun() { return 0; }
    virtual int preHook() { return 0; }
    virtual int afterHook() { return 0; }
    void start()
    {
        if (!running) {
            join();
            running = true;
            notified = true;
            worker = std::thread(&condTask::run, this);
        }
    }
    void stop()
    {
        if (running) {
            running = false;
            NotifyOne();
            if (worker.joinable()) {
                worker.join();
            }
        }
    }
    void join()
    {
        if (worker.joinable()) {
            worker.join();
        }
    }
    int wait()
    {
        std::unique_lock<std::mutex> lock(condMutex);
        cond.wait_for(lock, std::chrono::seconds(waitSeconds), [this] { return notified; });
        notified = false;
        return 0;
    }
    void NotifyOne()
    {
        std::unique_lock<std::mutex> lock(condMutex);
        notified = true;
        cond.notify_one();
    }
    void setRunning(bool value) { running = value; }
    void setWaitSeconds(const unsigned int &seconds) { waitSeconds = seconds; }

private:
    std::thread worker;
    std::mutex condMutex;
    std::condition_variable cond;
    unsigned int waitSeconds;
    bool notified;
    bool running;
};

#endif
