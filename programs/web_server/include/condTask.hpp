/* condTask: a thread that runs a task every few seconds, or at once when it is told. web-server 1.1.8.0 has it inline from
 * 0x22fb0; master-server has the same class in Control/MultiColor, with its functions in another order. GPLv3. */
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

public:
    void notify()
    {
        std::unique_lock<std::mutex> lock(condMutex);
        notified = true;
        cond.notify_one();
    }

private:
    std::thread worker;
    std::mutex condMutex;
    std::condition_variable cond;
    unsigned int waitSeconds;
    bool notified;
    bool running;
};

#endif
