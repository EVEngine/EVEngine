#pragma once
#include "common/Export.h"


#include "thread/Task.h"

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

namespace eve {
namespace thread {

class Channel;

/**
 * @brief Fixed-size worker pool. Owns worker std::threads; tasks run FIFO.
 * Squirrel VM is not thread-safe — do not call into scripts from workers.
 */
class EVENGINE_API_FOUNDATION ThreadPool {
public:
    /** @brief Thread pool. */
    explicit ThreadPool(int workerCount);
    /** @brief Thread pool. */
    ~ThreadPool();

    ThreadPool(const ThreadPool &) = delete;
    ThreadPool &operator=(const ThreadPool &) = delete;

    /** @brief Returns the worker count. */
    int getWorkerCount() const;
    /** @brief Returns the pending count. */
    int getPendingCount() const;
    /** @brief True when running. */
    bool isRunning() const;

    /** @brief Submit a C++ callable. Caller owns the Task wrapper; work owns its shared state. */
    Task *submit(std::function<void()> fn);

    /** @brief Sleep on a worker, then mark done — useful from scripts / tests. */
    Task *submitSleep(int ms);

    /** @brief Sleep, then push a message onto a channel (cross-thread signalling). */
    Task *submitPush(Channel *channel, std::string message, int delayMs = 0);

    /**
     * @brief Sleep, then post an Event on the main queue (thread-safe).
     * Scripts poll via event.poll / event.pollData, or async helpers.
     * @return Caller-owned Task. The task fails if its captured queue generation retires.
     * @ownership Scripts own the returned Task through VM collection.
     * @throws eve::Exception If no queue is initialized when the task is submitted.
     */
    Task *submitPost(std::string name, std::string data = "", int delayMs = 0);

    /** @brief Block until idle. Throws when called by a worker belonging to this pool. */
    void waitAll();

    /** @brief Stop accepting work and join workers. Worker calls are rejected. Idempotent. */
    void stop();

private:
    struct State;

    static void workerMain(std::shared_ptr<State> state);
    void stopImpl(bool allowWorkerCaller);

    int workerCount_ = 0;
    std::vector<std::thread> workers_;
    std::shared_ptr<State> state_;
    std::mutex lifecycleMu_;
};

}  // namespace thread
}  // namespace eve
