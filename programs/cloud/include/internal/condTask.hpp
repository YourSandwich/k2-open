// A thread that calls taskRun() every few seconds, or at once when it is notified.
#pragma once
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

class condTask {
public:
    virtual ~condTask() { StopTask(); }
    virtual int taskRun() { return 0; }
    virtual int preHook() { return 0; }
    virtual int afterHook() { return 0; }

    void StartTask()
    {
        if (running)
            return;
        if (thread.joinable())
            thread.join();
        notified = true;
        running = true;
        thread = std::thread(&condTask::run, this);
    }
    void StopTask()
    {
        if (!running)
            return;
        running = false;
        NotifyOne();
        if (thread.joinable())
            thread.join();
    }
    void NotifyOne()
    {
        std::unique_lock<std::mutex> lock(mutex);
        notified = true;
        condition.notify_one();
    }
    void run()
    {
        if (preHook() != 0)
            return;
        while (running) {
            {
                std::unique_lock<std::mutex> lock(mutex);
                condition.wait_for(lock, std::chrono::seconds(interval), [this] { return notified; });
                notified = false;
            }
            if (taskRun() != 0)
                break;
        }
        afterHook();
    }

    std::thread thread;
    std::mutex mutex;
    std::condition_variable condition;
    unsigned int interval = 1;
    bool notified = false;
    bool running = false;
};
