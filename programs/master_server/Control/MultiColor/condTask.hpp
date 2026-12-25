/* condTask: the worker-thread base class of master-server 1.1.8.0's Control/MultiColor (RTTI "8condTask", vtable
 * 0x1ff59c, sizeof 0x58), header-inline as stock's instances show. Header and member names are ours. GPLv3. */
#ifndef CONDTASK_HPP
#define CONDTASK_HPP

#include <chrono>
#include <thread>
#include <mutex>
#include <condition_variable>

class condTask {
public:
    condTask()
    {
        running = false;
        notified = false;
        waitSeconds = 1;
    }

    virtual ~condTask()
    {
        stop();
    }

    virtual int taskRun()
    {
        return 0;
    }

    virtual int taskInit()
    {
        return 0;
    }

    virtual int taskExit()
    {
        return 0;
    }

private:
    void run()
    {
        if (taskInit() != 0) {
            return;
        }
        while (running) {
            wait();
            if (taskRun() != 0) {
                break;
            }
        }
        if (taskExit() != 0) {
            return;
        }
    }

public:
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
            notify();
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

    void notify()
    {
        std::unique_lock<std::mutex> lock(condMutex);
        notified = true;
        cond.notify_one();
    }

    void setWaitSeconds(const unsigned int &seconds)
    {
        waitSeconds = seconds;
    }

private:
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

    std::thread worker;
    std::mutex condMutex;
    std::condition_variable cond;
    unsigned int waitSeconds;
    bool notified;
    bool running;
};

static_assert(sizeof(condTask) == 0x58, "stock size, deleting destructor 0x184418");

#endif
