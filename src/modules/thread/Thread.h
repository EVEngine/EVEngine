#pragma once
#include "common/Export.h"


#include "common/Module.h"
#include "common/AsyncWork.h"
#include "thread/Channel.h"
#include "thread/JobSystem.h"
#include "thread/Task.h"
#include "thread/ThreadPool.h"

#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace eve {
namespace thread {

/**
 * @brief Thread module: default pool, named channels, pool factory.
 * Script: eve.Thread() → getPool / newThreadPool / getChannel / newChannel.
 */
class EVENGINE_API_FOUNDATION Thread : public Module {
public:
    Module_REG(Thread);

    /** @brief Thread. */
    Thread();
    /** @brief Thread. */
    ~Thread() override;

    /** @brief Hardware concurrency hint (at least 1). */
    int getHardwareConcurrency() const;

    /**
     * @brief Shared default pool (created lazily with hardwareConcurrency workers).
     * @ownership Borrowed from this Thread module; callers must not delete it.
     * @lifetime Valid until this Thread module is destroyed.
     */
    ThreadPool *getPool();

    /**
     * @brief Create an independent pool.
     * @ownership Owned; caller must delete when done.
     * @lifetime Valid until the caller deletes it.
     */
    ThreadPool *newThreadPool(int workerCount = 0);

    /**
     * @brief Shared engine-wide JobSystem (created lazily with hardware
     * concurrency workers). Use it for dependency graphs, parallel_for and
     * frame-scoped jobs; the pool below remains for simple async work.
     * @ownership Borrowed from this Thread module; callers must not delete it.
     * @lifetime Valid until this Thread module is destroyed.
     */
    JobSystem *getJobSystem();

    /**
     * @brief Named shared channel (love2d-style). Same name → same Channel instance
     * for the lifetime of the module.
     * @ownership Borrowed from this Thread module; callers must not delete it.
     * @lifetime Valid until this Thread module is destroyed. Calls that create or
     *           query other named channels do not invalidate the returned pointer.
     */
    Channel *getChannel(std::string channelName);

    /**
     * @brief Anonymous channel (not registered in the name map).
     * @ownership Owned; caller must delete when done.
     * @lifetime Valid until the caller deletes it.
     */
    Channel *newChannel();

    /**
     * @brief Enqueue to the initialized main-thread event provider from any thread.
     * The main loop consumes the queued message with event.poll / pollData.
     * @throws eve::Exception If the queue is absent or retired, or the name is empty.
     */
    void postMain(std::string eventName, std::string data = "");

private:
    std::mutex mu_;
    std::unique_ptr<ThreadPool> defaultPool_;
    std::unique_ptr<JobSystem> defaultJobSystem_;
    std::unique_ptr<eve::caps::IAsyncWorkExecutor> executor_;
    std::map<std::string, std::unique_ptr<Channel>> namedChannels_;
};

}  // namespace thread
}  // namespace eve
