#include "thread/JobSystemThreadPool.h"

#include "common/Exception.h"
#include "thread/ThreadPool.h"

#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

namespace eve {
namespace thread {

namespace {

enum class JobStatus { Pending, Scheduled, Running, Done, Failed, Cancelled };
enum class JobScope { Heap, Frame };

struct JobImpl;

thread_local const void *tlsCurrentState = nullptr;
thread_local JobImpl *tlsCurrentJob = nullptr;

bool isDoneStatus(JobStatus status) {
    return status == JobStatus::Done || status == JobStatus::Failed || status == JobStatus::Cancelled;
}

}  // namespace

namespace {

/**
 * @brief Simple bump allocator for frame-scoped jobs.
 * Grows in fixed-size blocks; reset() destroys every tracked object and
 * recycles the blocks, so per-frame job submission never calls new/delete.
 */
class FrameArena {
public:
    struct Checkpoint {
        size_t block;
        size_t offset;
    };

    FrameArena() = default;
    ~FrameArena() { reset(); }

    /**
     * @brief Allocate aligned memory from the current block.
     * @param size  Object size in bytes.
     * @param align Alignment (power of two).
     * @return Raw memory; the caller placement-news into it and must track it.
     */
    void *alloc(size_t size, size_t align) {
        if (size > kArenaBlockSize)
            throw eve::Exception("JobSystem arena allocation exceeds block size");
        if (blocks_.empty())
            blocks_.emplace_back(kArenaBlockSize);
        size_t aligned = (offset_ + align - 1) & ~(align - 1);
        if (aligned + size > blocks_[block_].size()) {
            if (block_ + 1 == blocks_.size()) blocks_.emplace_back(kArenaBlockSize);
            ++block_;
            aligned = 0;
        }
        void *ptr = blocks_[block_].data() + aligned;
        offset_ = aligned + size;
        return ptr;
    }

    /**
     * @brief Register a constructed object for destruction at reset().
     * @param ptr     Pointer to the constructed object.
     * @param destroy Function that calls its destructor.
     */
    void reserveTracking(size_t additional) {
        if (additional > tracked_.max_size() - tracked_.size())
            throw eve::Exception("JobSystem arena tracking limit exceeded");
        const auto required = tracked_.size() + additional;
        if (required <= tracked_.capacity()) return;
        const auto growth = std::min(tracked_.capacity() / 2 + 1, tracked_.max_size() - tracked_.capacity());
        tracked_.reserve(std::max(required, tracked_.capacity() + growth));
    }

    void track(void *ptr, void (*destroy)(void *)) noexcept { tracked_.push_back({ptr, destroy}); }

    Checkpoint checkpoint() const noexcept { return {block_, offset_}; }

    void rewind(Checkpoint checkpoint) noexcept {
        block_  = checkpoint.block;
        offset_ = checkpoint.offset;
    }

    /** @brief Destroy every tracked object and recycle the blocks. */
    void reset() {
        for (auto &entry : tracked_)
            entry.destroy(entry.ptr);
        tracked_.clear();
        block_  = 0;
        offset_ = 0;
    }

    void swap(FrameArena &other) noexcept {
        blocks_.swap(other.blocks_);
        tracked_.swap(other.tracked_);
        std::swap(block_, other.block_);
        std::swap(offset_, other.offset_);
    }

    bool unused() const noexcept { return tracked_.empty() && block_ == 0 && offset_ == 0; }

private:
    static constexpr size_t kArenaBlockSize = 64 * 1024;

    struct Tracked {
        void *ptr;
        void (*destroy)(void *);
    };

    std::vector<std::vector<std::byte>> blocks_;
    std::vector<Tracked> tracked_;
    size_t                              block_  = 0;
    size_t offset_ = 0;
};

}  // namespace

struct JobSystemThreadPool::State : std::enable_shared_from_this<JobSystemThreadPool::State> {
    mutable std::mutex mu;
    std::condition_variable cv;
    JobImpl                *readyFirst       = nullptr;
    JobImpl                *readyLast        = nullptr;
    JobImpl                *accepted         = nullptr;
    int                     readyCount       = 0;
    int                     running          = 0;
    int outstanding = 0;
    int outstandingFrame = 0;
    // Number of jobs currently between status=Done/Failed and the tail of
    // completeJob (fireCompletion / releaseDependents / counter decrement).
    // waitFrameJobs() must not reset the frame arena while this is > 0:
    // a child releases its join before its own counters are decremented, so
    // another thread can finish the join, drive outstandingFrame to 0 and
    // reset the arena while this worker is still touching the child (a
    // use-after-free that shows up as a null std::function call in
    // fireCompletion under concurrent GPU work).
    int completing = 0;
    int workerCount = 0;
    bool stopping = false;
    FrameArena arena;
    std::vector<JobImpl *> frameJobs;

    JobImpl     *createJobLocked(JobScope scope, JobFunc &&body, JobFunc &&onComplete);
    void         checkAdmissionLocked(int count) const;
    void         scheduleLocked(JobImpl *job) noexcept;
    void         enqueueLocked(JobImpl *job) noexcept;
    JobImpl     *takeReadyLocked() noexcept;
    void         removeAcceptedLocked(JobImpl *job) noexcept;
    bool         cancelLocked(JobImpl *job) noexcept;
    void         requestStopLocked() noexcept;
    void runJob(JobImpl *job);
    void completeJob(JobImpl *job, bool ok);
    void         fireCompletion(JobImpl *job, const JobFunc &callback);
    void         recordError(JobImpl *job, std::string_view message, std::string_view prefix = {}) noexcept;
    void releaseDependents(JobImpl *job);
    void waitJob(JobImpl *job);
    void waitFrameJobs();
    std::int64_t autoChunk(std::int64_t count) const;

    static void workerLoop(State *state);
};

namespace {

struct JobImpl final : public Job {
    JobImpl(JobSystemThreadPool::State *owner, JobScope scope_, JobFunc fn, JobFunc onDone) noexcept
        : state(owner),
          stateOwner(scope_ == JobScope::Heap ? owner->weak_from_this().lock() : nullptr),
          scope(scope_),
          body(std::move(fn)),
          onComplete(std::move(onDone)) {}

    ~JobImpl() override;

    void wait() override;
    bool isDone() const override;
    bool hasFailed() const override;
    std::string getError() const override;
    int getPendingDependencyCount() const override;
    void addDependency(Job *predecessor) override;
    void setCompletionCallback(JobFunc callback) override;

    JobSystemThreadPool::State *state;
    std::shared_ptr<JobSystemThreadPool::State> stateOwner;
    JobScope scope;
    JobFunc body;
    JobFunc onComplete;
    std::vector<JobImpl *>                      predecessors;
    std::vector<JobImpl *> dependents;
    std::vector<JobImpl *> ownedChildren;
    JobImpl                                    *readyNext           = nullptr;
    JobImpl                                    *acceptedPrevious    = nullptr;
    JobImpl                                    *acceptedNext        = nullptr;
    JobImpl                                    *parallelJoin        = nullptr;
    JobImpl                                    *failedChild         = nullptr;
    int                                         parallelOrder       = 0;
    int                                         parallelRemaining   = 0;
    JobStatus status = JobStatus::Pending;
    bool scheduled = false;
    bool                                        exposedPausedHandle = false;
    bool enqueued = false;
    // Set under mu at the very end of completeJob. waitJob() waits on this
    // (not just status) so a caller that deletes a join job never frees a
    // child while a worker is still in the child's completeJob tail.
    bool completionDone = false;
    bool        callbackFailed             = false;
    bool        diagnosticAllocationFailed = false;
    std::string error;
};

class TaskGroupImpl final : public TaskGroup {
public:
    TaskGroupImpl(JobSystemThreadPool::State *owner, JobScope scope_)
        : state(owner),
          stateOwner(scope_ == JobScope::Heap ? owner->weak_from_this().lock() : nullptr),
          scope(scope_) {}
    ~TaskGroupImpl() override = default;

    Job *fork(JobFunc body) override { return fork(std::move(body), JobFunc{}); }

    Job *fork(JobFunc body, JobFunc onComplete) override {
        if (!body)
            throw eve::Exception("TaskGroup::fork: null function");
        JobImpl *job = nullptr;
        {
            std::lock_guard<std::mutex> lock(state->mu);
            state->checkAdmissionLocked(1);
            children.push_back(nullptr);
            try {
                job = state->createJobLocked(scope, std::move(body), std::move(onComplete));
            } catch (...) {
                children.pop_back();
                throw;
            }
            state->scheduleLocked(job);
            children.back() = job;
        }
        state->cv.notify_one();
        return job;
    }

    void wait() override {
        std::vector<JobImpl *> snapshot;
        {
            std::lock_guard<std::mutex> lock(state->mu);
            snapshot = children;
        }
        for (JobImpl *child : snapshot)
            state->waitJob(child);
        std::lock_guard<std::mutex> lock(state->mu);
        std::erase_if(children, [](const JobImpl *child) { return child->completionDone; });
    }

    int getPendingCount() const override {
        std::lock_guard<std::mutex> lock(state->mu);
        int pending = 0;
        for (JobImpl *child : children) {
            if (!child->completionDone) ++pending;
        }
        return pending;
    }

    JobSystemThreadPool::State *state;
    std::shared_ptr<JobSystemThreadPool::State> stateOwner;
    JobScope scope;
    std::vector<JobImpl *> children;
};

}  // namespace

// ---- State ----

JobImpl *JobSystemThreadPool::State::createJobLocked(JobScope scope, JobFunc &&body, JobFunc &&onComplete) {
    if (scope == JobScope::Frame) {
        frameJobs.push_back(nullptr);
        try {
            arena.reserveTracking(1);
            void *mem = arena.alloc(sizeof(JobImpl), alignof(JobImpl));
            auto *job = new (mem) JobImpl(this, scope, std::move(body), std::move(onComplete));
            arena.track(job, [](void *ptr) { static_cast<JobImpl *>(ptr)->~JobImpl(); });
            frameJobs.back() = job;
            return job;
        } catch (...) {
            frameJobs.pop_back();
            throw;
        }
    }
    return new JobImpl(this, scope, std::move(body), std::move(onComplete));
}

void JobSystemThreadPool::State::checkAdmissionLocked(int count) const {
    if (stopping) throw eve::Exception("JobSystem is stopped");
    if (count > (std::numeric_limits<int>::max)() - outstanding)
        throw eve::Exception("JobSystem: too many outstanding jobs");
}

void JobSystemThreadPool::State::scheduleLocked(JobImpl *job) noexcept {
    job->scheduled = true;
    job->status       = JobStatus::Scheduled;
    job->acceptedNext = accepted;
    if (accepted) accepted->acceptedPrevious = job;
    accepted = job;
    ++outstanding;
    if (job->scope == JobScope::Frame)
        ++outstandingFrame;
    if (job->predecessors.empty() && job->parallelRemaining == 0) enqueueLocked(job);
}

void JobSystemThreadPool::State::enqueueLocked(JobImpl *job) noexcept {
    job->enqueued = true;
    if (readyLast)
        readyLast->readyNext = job;
    else
        readyFirst = job;
    readyLast = job;
    ++readyCount;
}

JobImpl *JobSystemThreadPool::State::takeReadyLocked() noexcept {
    JobImpl *job = readyFirst;
    if (job) {
        readyFirst = job->readyNext;
        if (!readyFirst) readyLast = nullptr;
        job->readyNext = nullptr;
        job->status    = JobStatus::Running;
        ++running;
        --readyCount;
    }
    return job;
}

void JobSystemThreadPool::State::removeAcceptedLocked(JobImpl *job) noexcept {
    if (job->acceptedPrevious)
        job->acceptedPrevious->acceptedNext = job->acceptedNext;
    else
        accepted = job->acceptedNext;
    if (job->acceptedNext) job->acceptedNext->acceptedPrevious = job->acceptedPrevious;
    --outstanding;
    if (job->scope == JobScope::Frame) --outstandingFrame;
}

bool JobSystemThreadPool::State::cancelLocked(JobImpl *job) noexcept {
    // An unreachable predecessor blocks every descendant. None is on the ready FIFO.
    bool cancelledFrame = false;
    while (job) {
        for (JobImpl *predecessor : job->predecessors) std::erase(predecessor->dependents, job);
        job->predecessors.clear();
        for (JobImpl *dependent : job->dependents) {
            std::erase(dependent->predecessors, job);
            if (dependent->status == JobStatus::Cancelled) continue;
            dependent->status    = JobStatus::Cancelled;
            dependent->readyNext = job->readyNext;
            job->readyNext       = dependent;
        }
        job->dependents.clear();
        if (job->scheduled) {
            cancelledFrame |= job->scope == JobScope::Frame;
            removeAcceptedLocked(job);
        }
        job->completionDone = true;
        JobImpl *next       = job->readyNext;
        job->readyNext      = nullptr;
        job                 = next;
    }
    return cancelledFrame;
}

void JobSystemThreadPool::State::requestStopLocked() noexcept {
    stopping             = true;
    JobImpl *unreachable = nullptr;
    for (JobImpl *job = accepted; job; job = job->acceptedNext) {
        if (std::none_of(job->predecessors.begin(), job->predecessors.end(),
                         [](const JobImpl *predecessor) { return !predecessor->scheduled; }))
            continue;
        job->status    = JobStatus::Cancelled;
        job->readyNext = unreachable;
        unreachable    = job;
    }
    cancelLocked(unreachable);
}

void JobSystemThreadPool::State::runJob(JobImpl *job) {
    // A job body that calls waitAll()/stop() must be treated as a worker even
    // when it is help-executed inline by a waiting thread (fork/join path),
    // otherwise those calls would re-enter the wait they are running inside.
    const void *previousState = tlsCurrentState;
    if (previousState != this)
        tlsCurrentState = this;

    JobImpl *previous = tlsCurrentJob;
    tlsCurrentJob = job;
    bool ok = true;
    if (job->body) {
        try {
            job->body();
        } catch (const eve::Exception &e) {
            ok = false;
            recordError(job, e.what());
        } catch (const std::exception &e) {
            ok = false;
            recordError(job, e.what());
        } catch (...) {
            ok = false;
            recordError(job, "unknown exception");
        }
    }
    completeJob(job, ok);
    tlsCurrentJob   = previous;
    tlsCurrentState = previousState;
}

void JobSystemThreadPool::State::completeJob(JobImpl *job, bool ok) {
    JobFunc callback;
    {
        std::lock_guard<std::mutex> lock(mu);
        job->status = ok && !job->failedChild ? JobStatus::Done : JobStatus::Failed;
        callback.swap(job->onComplete);
        ++completing;
    }
    cv.notify_all();

    // Completion callback runs before dependents are released so it can
    // publish results downstream jobs consume.
    fireCompletion(job, callback);
    callback = {};

    // Decrement the outstanding counters while the job is still pinned by
    // `completing` (waitFrameJobs waits on it too), release dependents, then
    // mark the job's own memory as finished. All of this stays inside one
    // critical section: a waiter can only return once completionDone is set,
    // so it cannot delete the job (heap jobs are owned by the caller) while
    // this worker is still iterating job->dependents. The dependents are
    // released before completionDone so a join can never become runnable (and
    // later be deleted) while this job is still writing its own fields.
    {
        std::lock_guard<std::mutex> lock(mu);
        if (job->callbackFailed) job->status = JobStatus::Failed;
        if (JobImpl *join = job->parallelJoin) {
            if (job->status == JobStatus::Failed &&
                (!join->failedChild || job->parallelOrder < join->failedChild->parallelOrder))
                join->failedChild = job;
            if (--join->parallelRemaining == 0) enqueueLocked(join);
        }
        removeAcceptedLocked(job);
        releaseDependents(job);
        job->completionDone = true;
    }
    {
        std::lock_guard<std::mutex> lock(mu);
        --completing;
        --running;
    }
    cv.notify_all();
}

void JobSystemThreadPool::State::fireCompletion(JobImpl *job, const JobFunc &callback) {
    if (!callback) return;
    try {
        callback();
    } catch (const eve::Exception &e) {
        recordError(job, e.what(), "completion callback: ");
    } catch (const std::exception &e) {
        recordError(job, e.what(), "completion callback: ");
    } catch (...) {
        recordError(job, "unknown exception", "completion callback: ");
    }
}

void JobSystemThreadPool::State::recordError(JobImpl *job, std::string_view message, std::string_view prefix) noexcept {
    std::lock_guard<std::mutex> lock(mu);
    if (!prefix.empty()) job->callbackFailed = true;
    try {
        if (!job->error.empty()) job->error += "; ";
        job->error += prefix;
        job->error += message;
    } catch (...) {
        // Even if the diagnostic cannot be allocated, finish publishing the job.
        job->diagnosticAllocationFailed = true;
    }
}

void JobSystemThreadPool::State::releaseDependents(JobImpl *job) {
    // Caller holds mu; clearing the last dependency makes the job runnable.
    bool woke = false;
    for (JobImpl *dep : job->dependents) {
        std::erase(dep->predecessors, job);
        if (dep->predecessors.empty() && dep->scheduled && !dep->enqueued) {
            enqueueLocked(dep);
            woke = true;
        }
    }
    job->dependents.clear();
    if (woke)
        cv.notify_all();
}

void JobSystemThreadPool::State::waitJob(JobImpl *job) {
    std::unique_lock<std::mutex> lock(mu);
    if (job->completionDone)
        return;
    if (tlsCurrentJob == job)
        throw eve::Exception("JobSystem: a job cannot wait on itself");

    for (;;) {
        if (job->completionDone)
            return;
        if (JobImpl *next = takeReadyLocked()) {
            lock.unlock();
            runJob(next);
            lock.lock();
            continue;
        }
        if (stopping && !job->scheduled) {
            job->status = JobStatus::Cancelled;
            cancelLocked(job);
            lock.unlock();
            cv.notify_all();
            return;
        }
        cv.wait(lock);
    }
}

void JobSystemThreadPool::State::waitFrameJobs() {
    if (tlsCurrentState == this) throw eve::Exception("JobSystem: a worker cannot retire its frame");
    std::unique_lock<std::mutex> lock(mu);
    JobImpl                     *abandoned = nullptr;
    for (JobImpl *job : frameJobs) {
        if (job->scheduled || job->completionDone) continue;
        job->status    = JobStatus::Cancelled;
        job->readyNext = abandoned;
        abandoned      = job;
    }
    bool cancelledFrame = cancelLocked(abandoned);
    cv.notify_all();
    while (outstandingFrame > 0 || completing > 0) {
        if (JobImpl *next = takeReadyLocked()) {
            lock.unlock();
            runJob(next);
            lock.lock();
            continue;
        }
        if (running == 0) {
            // No accepted work can release a prerequisite that has not been submitted.
            JobImpl *blocked = nullptr;
            for (JobImpl *job = accepted; job; job = job->acceptedNext) {
                if (job->scope != JobScope::Frame) continue;
                job->status    = JobStatus::Cancelled;
                job->readyNext = blocked;
                blocked        = job;
            }
            cancelledFrame |= cancelLocked(blocked);
            cv.notify_all();
            break;
        }
        cv.wait(lock);
    }
    // A running job may have created a paused frame job while we helped drain.
    for (JobImpl *job : frameJobs) {
        if (job->completionDone) continue;
        job->status = JobStatus::Cancelled;
        cancelLocked(job);
    }
    frameJobs.clear();
    FrameArena retired;
    arena.swap(retired);
    lock.unlock();
    cv.notify_all();
    // Destructors of captured objects may call back into JobSystem.
    retired.reset();
    lock.lock();
    if (arena.unused()) arena.swap(retired);
    if (cancelledFrame) throw eve::Exception("JobSystem: frame retired with a never-submitted dependency");
}

std::int64_t JobSystemThreadPool::State::autoChunk(std::int64_t count) const {
    const auto target = static_cast<std::int64_t>(workerCount) * 4;
    return (count + target - 1) / target;
}

void JobSystemThreadPool::State::workerLoop(State *state) {
    tlsCurrentState = state;
    for (;;) {
        JobImpl *job = nullptr;
        {
            std::unique_lock<std::mutex> lock(state->mu);
            state->cv.wait(lock, [state] { return state->stopping || state->readyFirst != nullptr; });
            job = state->takeReadyLocked();
            if (!job) break;
        }
        if (job)
            state->runJob(job);
    }
    tlsCurrentState = nullptr;
}

// ---- JobImpl ----

JobImpl::~JobImpl() {
    if (exposedPausedHandle) {
        {
            std::lock_guard<std::mutex> lock(state->mu);
            if (!scheduled && !completionDone) {
                status = JobStatus::Cancelled;
                state->cancelLocked(this);
            }
        }
        state->cv.notify_all();
    }
    // The join becomes runnable only after every child completes publication.
    for (JobImpl *child : ownedChildren) delete child;
}

void JobImpl::wait() {
    state->waitJob(this);
}

bool JobImpl::isDone() const {
    std::lock_guard<std::mutex> lock(state->mu);
    return completionDone;
}

bool JobImpl::hasFailed() const {
    std::lock_guard<std::mutex> lock(state->mu);
    return status == JobStatus::Failed || status == JobStatus::Cancelled || callbackFailed;
}

std::string JobImpl::getError() const {
    std::lock_guard<std::mutex> lock(state->mu);
    if (status == JobStatus::Cancelled) return "JobSystem: job cancelled because a dependency could not be scheduled";
    if (error.empty() && failedChild)
        return failedChild->diagnosticAllocationFailed ? "JobSystem: child diagnostic allocation failed"
                                                       : failedChild->error;
    if (diagnosticAllocationFailed) return "JobSystem: diagnostic allocation failed";
    return error;
}

int JobImpl::getPendingDependencyCount() const {
    std::lock_guard<std::mutex> lock(state->mu);
    return static_cast<int>(predecessors.size()) + parallelRemaining;
}

void JobImpl::addDependency(Job *predecessor) {
    auto *pred = dynamic_cast<JobImpl *>(predecessor);
    if (!pred || pred->state != state)
        throw eve::Exception("JobSystem::addDependency: job does not belong to this system");
    if (pred == this)
        throw eve::Exception("JobSystem::addDependency: a job cannot depend on itself");

    std::lock_guard<std::mutex> lock(state->mu);
    if (scheduled || completionDone || state->stopping)
        throw eve::Exception("JobSystem::addDependency: job already scheduled");
    if (pred->status == JobStatus::Cancelled)
        throw eve::Exception("JobSystem::addDependency: predecessor was cancelled");
    if (pred->completionDone) return;  // Predecessor already finished; nothing to wait for.
    if (std::find(predecessors.begin(), predecessors.end(), pred) != predecessors.end()) return;

    if (!pred->predecessors.empty()) {
        std::vector<JobImpl *>        pending{pred};
        std::unordered_set<JobImpl *> seen;
        while (!pending.empty()) {
            JobImpl *node = pending.back();
            pending.pop_back();
            if (node == this) throw eve::Exception("JobSystem::addDependency: cyclic job dependency");
            if (seen.insert(node).second)
                pending.insert(pending.end(), node->predecessors.begin(), node->predecessors.end());
        }
    }
    pred->dependents.push_back(this);
    try {
        predecessors.push_back(pred);
    } catch (...) {
        pred->dependents.pop_back();
        throw;
    }
}

void JobImpl::setCompletionCallback(JobFunc callback) {
    bool alreadyDone = false;
    JobFunc previous;
    {
        std::lock_guard<std::mutex> lock(state->mu);
        if (status == JobStatus::Cancelled) {
            return;
        } else if (isDoneStatus(status)) {
            alreadyDone = true;
        } else {
            previous   = std::move(onComplete);
            onComplete = std::move(callback);
            return;
        }
    }
    if (alreadyDone) state->fireCompletion(this, callback);
}

// ---- JobSystemThreadPool ----

namespace {

JobImpl *castJob(JobSystemThreadPool::State *state, Job *job) {
    if (!job)
        throw eve::Exception("JobSystem: null job");
    auto *impl = dynamic_cast<JobImpl *>(job);
    if (!impl || impl->state != state)
        throw eve::Exception("JobSystem: job does not belong to this system");
    return impl;
}

}  // namespace

JobSystemThreadPool::JobSystemThreadPool(int workerCount) {
    if (workerCount <= 0) {
        workerCount = static_cast<int>(std::thread::hardware_concurrency());
        if (workerCount <= 0)
            workerCount = 1;
    }
    state_ = std::make_shared<State>();
    pool_ = std::make_unique<ThreadPool>(workerCount);
    state_->workerCount = pool_->getWorkerCount();
    poolTasks_.reserve(static_cast<size_t>(state_->workerCount));
    try {
        for (int i = 0; i < state_->workerCount; ++i) {
            auto state = state_;
            poolTasks_.push_back(pool_->submit([state] { State::workerLoop(state.get()); }));
        }
    } catch (...) {
        {
            std::lock_guard<std::mutex> lock(state_->mu);
            state_->requestStopLocked();
        }
        state_->cv.notify_all();
        if (pool_)
            pool_->stop();
        for (Task *task : poolTasks_)
            delete task;
        poolTasks_.clear();
        throw;
    }
}

JobSystemThreadPool::~JobSystemThreadPool() {
    try {
        const bool fromWorker = tlsCurrentState == state_.get();
        {
            std::lock_guard<std::mutex> lock(state_->mu);
            state_->requestStopLocked();
        }
        state_->cv.notify_all();

        if (fromWorker) {
            // Destroyed from inside one of our jobs: joining any worker could
            // deadlock (another worker may wait on this task). Mirror
            // ThreadPool's worker-caller path — detach; worker loops only
            // touch shared State, which outlives them through their capture.
            std::lock_guard<std::mutex> lifecycleLock(lifecycleMu_);
            for (Task *task : poolTasks_)
                delete task;
            poolTasks_.clear();
            pool_.reset();
            return;
        }
        waitAll();
        std::lock_guard<std::mutex> lifecycleLock(lifecycleMu_);
        if (pool_)
            pool_->stop();
        for (Task *task : poolTasks_)
            delete task;
        poolTasks_.clear();
    } catch (...) {
    }
}

int JobSystemThreadPool::getWorkerCount() const {
    return state_->workerCount;
}

bool JobSystemThreadPool::isRunning() const {
    std::lock_guard<std::mutex> lock(state_->mu);
    return !state_->stopping;
}

int JobSystemThreadPool::getPendingCount() const {
    std::lock_guard<std::mutex> lock(state_->mu);
    return state_->readyCount;
}

int JobSystemThreadPool::getOutstandingCount() const {
    std::lock_guard<std::mutex> lock(state_->mu);
    return state_->outstanding;
}

Job *JobSystemThreadPool::submit(JobFunc body) {
    JobImpl *job = nullptr;
    {
        std::lock_guard<std::mutex> lock(state_->mu);
        state_->checkAdmissionLocked(1);
        job = state_->createJobLocked(JobScope::Heap, std::move(body), JobFunc{});
        state_->scheduleLocked(job);
    }
    state_->cv.notify_one();
    return job;
}

Job *JobSystemThreadPool::createJob(JobFunc body) {
    std::lock_guard<std::mutex> lock(state_->mu);
    auto                       *job = state_->createJobLocked(JobScope::Heap, std::move(body), JobFunc{});
    job->exposedPausedHandle        = true;
    return job;
}

void JobSystemThreadPool::schedule(Job *job) {
    JobImpl *impl = castJob(state_.get(), job);
    {
        std::lock_guard<std::mutex> lock(state_->mu);
        state_->checkAdmissionLocked(1);
        if (impl->scheduled || impl->completionDone) throw eve::Exception("JobSystem::schedule: job already scheduled");
        state_->scheduleLocked(impl);
    }
    state_->cv.notify_one();
}

Job *JobSystemThreadPool::parallelFor(int first, int last, ParallelForBody body, int chunk) {
    return parallelForImpl(first, last, std::move(body), chunk, false);
}

TaskGroup *JobSystemThreadPool::createTaskGroup() {
    return new TaskGroupImpl(state_.get(), JobScope::Heap);
}

Job *JobSystemThreadPool::submitFrame(JobFunc body) {
    JobImpl *job = nullptr;
    {
        std::lock_guard<std::mutex> lock(state_->mu);
        state_->checkAdmissionLocked(1);
        job = state_->createJobLocked(JobScope::Frame, std::move(body), JobFunc{});
        state_->scheduleLocked(job);
    }
    state_->cv.notify_one();
    return job;
}

Job *JobSystemThreadPool::createFrameJob(JobFunc body) {
    std::lock_guard<std::mutex> lock(state_->mu);
    return state_->createJobLocked(JobScope::Frame, std::move(body), JobFunc{});
}

Job *JobSystemThreadPool::parallelForFrame(int first, int last, ParallelForBody body, int chunk) {
    return parallelForImpl(first, last, std::move(body), chunk, true);
}

TaskGroup *JobSystemThreadPool::createFrameTaskGroup() {
    std::lock_guard<std::mutex> lock(state_->mu);
    state_->arena.reserveTracking(1);
    void *mem = state_->arena.alloc(sizeof(TaskGroupImpl), alignof(TaskGroupImpl));
    auto *group = new (mem) TaskGroupImpl(state_.get(), JobScope::Frame);
    state_->arena.track(group, [](void *ptr) { static_cast<TaskGroupImpl *>(ptr)->~TaskGroupImpl(); });
    return group;
}

void JobSystemThreadPool::beginFrame() {
    state_->waitFrameJobs();
}

void JobSystemThreadPool::endFrame() {
    state_->waitFrameJobs();
}

void JobSystemThreadPool::waitAll() {
    if (tlsCurrentState == state_.get())
        throw eve::Exception("JobSystem::waitAll cannot be called from its worker");
    State *state = state_.get();
    std::unique_lock<std::mutex> lock(state->mu);
    while (state->outstanding > 0 || state->completing > 0) {
        if (JobImpl *next = state->takeReadyLocked()) {
            lock.unlock();
            state->runJob(next);
            lock.lock();
            continue;
        }
        state->cv.wait(lock);
    }
}

void JobSystemThreadPool::stop() {
    if (tlsCurrentState == state_.get())
        throw eve::Exception("JobSystem::stop cannot be called from its worker");
    {
        std::lock_guard<std::mutex> lock(state_->mu);
        state_->requestStopLocked();
    }
    state_->cv.notify_all();
    waitAll();
    std::lock_guard<std::mutex> lifecycleLock(lifecycleMu_);
    if (pool_)
        pool_->stop();
    for (Task *task : poolTasks_)
        delete task;
    poolTasks_.clear();
}

Job *JobSystemThreadPool::parallelForImpl(int first, int last, ParallelForBody body, int chunk,
                                          bool frameScope) {
    if (!body)
        throw eve::Exception("JobSystem::parallelFor: null function");
    if (last <= first)
        return frameScope ? submitFrame(JobFunc{}) : submit(JobFunc{});

    const JobScope scope = frameScope ? JobScope::Frame : JobScope::Heap;
    const auto     count          = static_cast<std::int64_t>(last) - first;
    const auto     chunkSize      = chunk <= 0 ? state_->autoChunk(count) : chunk;
    const auto     requestedTasks = (count + chunkSize - 1) / chunkSize;

    if (requestedTasks >= (std::numeric_limits<int>::max)())
        throw eve::Exception("JobSystem::parallelFor: too many jobs for the requested chunk size");
    const auto taskCount = static_cast<int>(requestedTasks);
    {
        std::lock_guard<std::mutex> lock(state_->mu);
        state_->checkAdmissionLocked(taskCount + 1);
    }
    std::vector<JobFunc> bodies;
    bodies.reserve(static_cast<size_t>(taskCount));
    for (int t = 0; t < taskCount; ++t) {
        const auto begin = static_cast<int>(first + t * chunkSize);
        const auto end   = static_cast<int>(std::min<std::int64_t>(last, begin + chunkSize));
        // Copy user callables before locking or admitting any of the batch.
        bodies.emplace_back([body, begin, end] { body(begin, end); });
    }

    std::unique_ptr<JobImpl> heapJoin;
    std::vector<JobImpl *> children;
    children.reserve(static_cast<size_t>(taskCount));
    std::vector<void *> frameStorage;
    if (scope == JobScope::Frame) frameStorage.reserve(static_cast<size_t>(taskCount) + 1);

    std::lock_guard<std::mutex> lock(state_->mu);
    state_->checkAdmissionLocked(taskCount + 1);
    JobImpl *join = nullptr;
    if (scope == JobScope::Frame) {
        const auto arenaCheckpoint = state_->arena.checkpoint();
        const auto frameJobCount   = state_->frameJobs.size();
        const auto total           = static_cast<size_t>(taskCount) + 1;
        state_->arena.reserveTracking(total);
        state_->frameJobs.resize(frameJobCount + total);
        try {
            for (size_t i = 0; i < total; ++i)
                frameStorage.push_back(state_->arena.alloc(sizeof(JobImpl), alignof(JobImpl)));
        } catch (...) {
            state_->frameJobs.resize(frameJobCount);
            state_->arena.rewind(arenaCheckpoint);
            throw;
        }
        const auto install = [&](size_t index, JobFunc work) {
            auto *job = new (frameStorage[index]) JobImpl(state_.get(), scope, std::move(work), JobFunc{});
            state_->arena.track(job, [](void *ptr) { static_cast<JobImpl *>(ptr)->~JobImpl(); });
            state_->frameJobs[frameJobCount + index] = job;
            return job;
        };
        join = install(0, {});
        for (size_t i = 0; i < bodies.size(); ++i) children.push_back(install(i + 1, std::move(bodies[i])));
    } else {
        heapJoin = std::make_unique<JobImpl>(state_.get(), scope, JobFunc{}, JobFunc{});
        heapJoin->ownedChildren.reserve(bodies.size());
        for (auto &work : bodies) {
            auto *child = new JobImpl(state_.get(), scope, std::move(work), JobFunc{});
            heapJoin->ownedChildren.push_back(child);
            children.push_back(child);
        }
        join = heapJoin.release();
    }

    join->parallelRemaining = taskCount;
    for (int t = 0; t < taskCount; ++t) {
        JobImpl *child       = children[static_cast<size_t>(t)];
        child->parallelJoin  = join;
        child->parallelOrder = t;
    }
    // The commit is allocation-free. No job is visible until the whole batch is wired.
    state_->scheduleLocked(join);
    for (JobImpl *child : children)
        state_->scheduleLocked(child);
    state_->cv.notify_all();
    return join;
}

}  // namespace thread
}  // namespace eve
