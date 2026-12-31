// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "default": "concurrency",
  "module": "thread",
  "modules": ["common", "data", "database", "filesystem", "hexmap", "map", "scene", "thread"],
  "cases": {
    "script-binding": [
      "async.script.checkedHandlesAndOwnedValues",
      "async.script.awaitKeepsUpdatesRunning",
      "async.script.databaseAndJson"
    ]
  }
}
*/
// clang-format on
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <future>
#include <simplesquirrel/simplesquirrel.hpp>
#include <stdexcept>
#include <thread>
#include "common/AsyncTask.h"
#include "common/Resource.h"
#include "common/Runtime.h"
#include "filesystem/AsyncFile.h"
#include "filesystem/Filesystem.h"
#include "filesystem/PreparedFile.h"
#include "hexmap/HexMapModule.h"
#include "map/Pathfinder.h"
#include "scene/loader/SceneLoader.h"
#include "scripts.h"
#include "thread/Thread.h"
#include "zeroerr/unittest.h"

namespace {
using namespace eve;
class ManualExecutor final : public caps::IAsyncWorkExecutor {
public:
    std::function<void()> queued;
    Result<void>          submit(std::function<void()> work) override {
        if (queued) return Result<void>::failure(Diagnostic::error(DiagnosticCode::Conflict, "Busy"));
        queued = std::move(work);
        return Result<void>::success();
    }
    void run() {
        auto next = std::move(queued);
        queued    = {};
        next();
    }
};

template <class T>
Result<T> finish(Result<AsyncTask<T>> submitted) {
    if (!submitted) return Result<T>::failure(submitted.status());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!submitted.value().isDone() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return submitted.value().takeResult();
}

TEST_CASE("async.task.admissionCancellationAndConsumption") {
    ManualExecutor executor;
    int            calls = 0;
    auto           work  = [&] { return Result<int>::success(++calls); };
    CHECK(!AsyncTask<int>::submit(nullptr, work).ok());
    auto task = AsyncTask<int>::submit(&executor, work).takeValue();
    CHECK(!AsyncTask<int>::submit(&executor, work).ok());
    CHECK(!task.takeResult().ok());
    CHECK(task.cancel().ok());
    executor.run();
    CHECK_EQ(calls, 0);
    CHECK(task.phase() == AsyncPhase::Cancelled);
    CHECK(task.takeResult().status().code() == StatusCode::Cancelled);
    CHECK(!task.takeResult().ok());
    auto accepted = AsyncTask<int>::submit(&executor, work).takeValue();
    auto moved    = std::move(accepted);
    CHECK(accepted.isDone());
    CHECK(!accepted.takeResult().ok());
    CHECK(!accepted.cancel().ok());
    auto copy = moved;
    executor.run();
    CHECK(!copy.cancel().ok());
    auto completed = moved.takeResult().takeValue();
    CHECK_EQ(completed, 1);
    CHECK(!copy.takeResult().ok());
    auto failing =
        AsyncTask<int>::submit(&executor, []() -> Result<int> { throw std::runtime_error("broken"); }).takeValue();
    executor.run();
    CHECK(failing.phase() == AsyncPhase::Failed);
    CHECK(!failing.takeResult().ok());
    CHECK(AsyncTask<int>::submit(&executor, work).ok());
    executor.run();
    CHECK_EQ(calls, 2);
    std::optional<AsyncTask<int>> active;
    bool                          rejected = false;
    active                                 = AsyncTask<int>::submit(&executor, [&] {
                 rejected = !active->cancel().ok();
                 return Result<int>::success(5);
             }).takeValue();
    executor.run();
    CHECK(rejected);
    CHECK(active->takeResult().ok());

    // Race cancellation against dispatch, then race two independent consumers.
    for (int round = 0; round < 32; ++round) {
        const int          before = calls;
        auto               shared = AsyncTask<int>::submit(&executor, work).takeValue();
        std::promise<void> start;
        auto               worker = std::async(std::launch::async, [&, gate = start.get_future()] {
            gate.wait();
            executor.run();
        });
        start.set_value();
        const bool cancelled = shared.cancel().ok();
        worker.get();
        CHECK_EQ(calls, before + (cancelled ? 0 : 1));
        CHECK(shared.phase() == (cancelled ? AsyncPhase::Cancelled : AsyncPhase::Ready));

        std::promise<void> consume;
        auto               other = std::async(std::launch::async, [shared, gate = consume.get_future()] {
            gate.wait();
            return shared.takeResult().status().code();
        });
        consume.set_value();
        const auto first  = shared.takeResult().status().code();
        const auto second = other.get();
        const auto winner = cancelled ? StatusCode::Cancelled : StatusCode::Ok;
        const bool exactlyOnce =
            (first == winner && second == StatusCode::Conflict) || (second == winner && first == StatusCode::Conflict);
        REQUIRE(exactlyOnce);
        CHECK(shared.phase() == AsyncPhase::Consumed);
    }
}

TEST_CASE("async.files.orderedBinaryAndAtomicSave") {
    auto* fs = filesystem::Filesystem::create();
    REQUIRE(fs->setIdentity("eve_async_file_test", true));
    REQUIRE(fs->setupWriteDirectory());
    REQUIRE(thread::Thread::create() != nullptr);
    std::string payload("a\0b", 3);
    auto        write = filesystem::writeAsync("bytes.bin", payload);
    auto        read  = filesystem::readAsync("bytes.bin");
    REQUIRE(finish(std::move(write)).ok());
    CHECK(finish(std::move(read)).takeValue() == payload);
    REQUIRE(finish(filesystem::writeAsync("empty.bin", "")).ok());
    CHECK(finish(filesystem::readAsync("empty.bin")).takeValue().empty());
    CHECK(!finish(filesystem::readAsync("missing.bin")).ok());
    CHECK(!filesystem::writeTextAtomicAsync(*fs, "../escape", "bad").ok());
    CHECK(!filesystem::writeAsync(std::string("bad\0name", 8), "bad").ok());
    auto first  = filesystem::writeTextAtomicAsync(*fs, "slot.sav", "old");
    auto second = filesystem::writeTextAtomicAsync(*fs, "slot.sav", "新进度");
    auto latest = filesystem::readAsync("slot.sav");
    REQUIRE(finish(std::move(first)).ok());
    REQUIRE(finish(std::move(second)).ok());
    auto saved = finish(std::move(latest)).takeValue();
    CHECK_EQ(saved, std::string("新进度"));
    CHECK(!finish(filesystem::writeTextAtomicAsync(*fs, "missing/slot.sav", "bad")).ok());
    CHECK_EQ(fs->readText("slot.sav"), std::string("新进度"));
    for (const auto* name : {"slot.sav", "bytes.bin", "empty.bin"}) CHECK(fs->remove(name));
}

TEST_CASE("async.path.snapshotOwnershipAndParity") {
    REQUIRE(thread::Thread::create() != nullptr);
    auto route = [] {
        map::Pathfinder grid(4, 1);
        auto            task = grid.findPathAsync(0, 0, 3, 0);
        grid.setBlocked(2, 0, true);
        return task;
    }();
    auto detached = finish(std::move(route)).takeValue();
    CHECK_EQ(detached.getLength(), 4);
    map::Pathfinder grid(6, 5);
    grid.setDiagonal(true);
    grid.setBlocked(3, 3, true);
    grid.setCellCost(2, 2, 12.f);
    std::unique_ptr<map::Path> expected(grid.findPath(0, 0, 5, 4));
    auto                       result = finish(grid.findPathAsync(0, 0, 5, 4)).takeValue();
    REQUIRE_EQ(result.getLength(), expected->getLength());
    CHECK_EQ(result.getTotalCost(), expected->getTotalCost());
    for (int i = 0; i < result.getLength(); ++i) {
        CHECK_EQ(result.getX(i), expected->getX(i));
        CHECK_EQ(result.getY(i), expected->getY(i));
    }
    auto                       field = finish(grid.buildFlowFieldAsync(5, 4)).takeValue();
    std::unique_ptr<map::Path> followed(grid.followFlow(&field, 0, 0));
    auto                       group = finish(grid.findGroupPathAsync(0, 0, 5, 4)).takeValue();
    CHECK_EQ(group.getLength(), followed->getLength());
    grid.setBlocked(5, 4, true);
    CHECK(finish(grid.findPathAsync(0, 0, 5, 4)).takeValue().empty());
    CHECK(!map::Pathfinder().findPathAsync(0, 0, 1, 1).ok());
}

TEST_CASE("async.hex.capturedMapAndScratch") {
    REQUIRE(thread::Thread::create() != nullptr);
    hexmap::HexMapModule hex;
    REQUIRE(hex.map().reset(20, 15, 1234).ok());
    auto start = hexmap::HexCoordinates::fromOffset(3, 3);
    auto goal  = hexmap::HexCoordinates::fromOffset(4, 3);
    REQUIRE(hex.map().setExplored(start, true).ok());
    REQUIRE(hex.map().setExplored(goal, true).ok());
    auto route = hex.findPathAsync(start, goal);
    REQUIRE(hex.map().reset(10, 10, 5678).ok());
    auto path = finish(std::move(route));
    REQUIRE(path.ok());
    CHECK_EQ(path.value().gridWidth, 20);
    CHECK_EQ(path.value().cells.back(), 64);
    CHECK(!finish(hex.findPathAsync(start, goal)).ok());
}

TEST_CASE("async.script.checkedHandlesAndOwnedValues") {
    ssq::VM vm(2048, ssq::Libs::ALL);
    ModuleManager::expose(vm);
    using Clock = std::chrono::steady_clock;
    vm.addFunc("elapsedMilliseconds", [start = Clock::now()] {
        return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
    });
    vm.addFunc("yieldToWorker", [] { std::this_thread::sleep_for(std::chrono::milliseconds(1)); });
    vm.run(vm.compileSource(eve::async_content));
    vm.run(vm.compileSource(R"(
        local threads=eve.Thread();
        local fs=eve.Filesystem();
        assert(fs.setIdentity("eve_async_script_test",true));
        assert(fs.setupWriteDirectory());
        function finishTask(r) {
            assert(r.ok && r.hasValue);
            local t=r.value;
            local deadline=elapsedMilliseconds()+5000;
            while(!t.isDone() && elapsedMilliseconds()<deadline) yieldToWorker();
            assert(t.isDone());
            local out=t.takeResult();
            assert(t.getStatus()=="consumed" && !t.takeResult().ok);
            return out;
        }
        assert(!fs.writeTextAtomicAsync("../invalid","a").ok);
        assert(finishTask(fs.writeTextAtomicAsync("slot","快照")).ok);
        assert(finishTask(fs.readTextAsync("slot")).value=="快照");
        assert(finishTask(fs.writeTextAsync("slot","text")).ok);
        local raw="a\0b";
        assert(finishTask(fs.writeAsync("slot",raw)).ok);
        local bytes=finishTask(fs.readAsync("slot"));
        assert(bytes.ok && bytes.value.len()==3 && bytes.value==raw);
        assert(fs.remove("slot"));
        assert(!finishTask(fs.readAsync("slot")).ok);
        local pf=eve.Map().newPathfinderSize(4,4);
        local start=pf.findPathAsync(0,0,3,3);
        local group=pf.findGroupPathAsync(0,0,3,3);
        local field=pf.buildFlowFieldAsync(3,3);
        pf=null;
        collectgarbage();
        assert(finishTask(start).value.getLength()==7);
        assert(finishTask(group).value.getLength()>0);
        assert(finishTask(field).value.getGoalX()==3);
        local pending=eve.Map().newPathfinderSize(2,2).findPathAsync(0,0,1,1);
        local resolved=null;
        asyncTaskResult(pending).then(function(r){resolved=r;});
        local deadline=elapsedMilliseconds()+5000;
        while(resolved==null && elapsedMilliseconds()<deadline) {
            async_pump();
            if(resolved==null) yieldToWorker();
        }
        assert(resolved.ok && resolved.value.getLength()==3);
        assert(pending.value.getStatus()=="consumed");
        local bad=null;
        asyncTaskResult(fs.readAsync("../bad")).then(function(r){bad=r;});
        async_pump();
        assert(!bad.ok && bad.diagnostics.len()>0);
        local stale=false;
        local old=fs.readAsync("slot");
        asyncTaskResult(old).then(null,function(reason){stale=true;});
        async_cancel_continuations();
        async_pump();
        assert(stale);
        local forged=false;
        try {eve.FileReadTask();} catch(e) {forged=true;}
        assert(forged);
        assert(!finishTask(eve.HexMap().findPathAsync(0,0,1,1)).ok);
    )"));
}

// Hold the real pool behind a bounded barrier, without substituting an executor.
// A synchronous operation either fails the queued-state checks or hits the watchdog.
struct WorkerBarrier {
    std::promise<void>                 release;
    std::shared_ptr<std::atomic<bool>> timeout = std::make_shared<std::atomic<bool>>(false);

    WorkerBarrier() {
        auto* threads  = thread::Thread::create();
        auto* executor = cap::query<caps::IAsyncWorkExecutor>();
        if (!executor) throw std::runtime_error("Thread executor missing");
        auto signal = release.get_future().share();
        for (int i = 0; i < std::min(8, threads->getHardwareConcurrency()); ++i) {
            auto admitted = executor->submit([signal, expired = timeout] {
                if (signal.wait_for(std::chrono::seconds(5)) == std::future_status::timeout) expired->store(true);
            });
            if (!admitted) throw std::runtime_error(admitted.status().describe());
        }
    }
};

TEST_CASE("async.script.awaitKeepsUpdatesRunning") {
    using Clock      = std::chrono::steady_clock;
    const auto start = Clock::now();
    Runtime    runtime(4096, ssq::Libs::ALL);
    runtime.initialize();
    runtime.vm().addFunc("elapsedUs", [start]() -> int {
        return static_cast<int>(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count());
    });
    runtime.runSource(async_content, "async.nut");
    runtime.runSource(R"SQ(
        local fs = eve.Filesystem();
        local saves = null;
        local route = null;
        phase <- "pending";
        frames <- 0;
        queuedFrames <- 0;
        submitUs <- 0;

        async function verify() {
            saves = [fs.writeTextAtomicAsync("slot.sav", "first"),
                     fs.writeTextAtomicAsync("slot.sav", "second")];
            assert(saves[0].ok && saves[1].ok);
            local cancelled = fs.writeTextAtomicAsync("slot.sav", "cancelled");
            assert(cancelled.ok && cancelled.value.cancel().ok);
            local pf = eve.Map().newPathfinderSize(256, 256);
            local before = elapsedUs();
            route = pf.findPathAsync(0, 0, 255, 0);
            submitUs = elapsedUs() - before;
            assert(route.ok);
            pf.setBlocked(255, 0, true);
            pf = null;
            collectgarbage();

            local first = await asyncTaskResult(saves[0]);
            assert(first.ok);
            local second = await asyncTaskResult(saves[1]);
            assert(second.ok);
            local path = await asyncTaskResult(route);
            assert(path.ok && path.value.getLength() == 256);
            assert(!route.value.takeResult().ok);
            local skipped = await asyncTaskResult(cancelled);
            assert(!skipped.ok && skipped.code == "cancelled");
            local read = await asyncTaskResult(fs.readTextAsync("slot.sav"));
            assert(read.ok && read.value == "second");
            local missing = await asyncTaskResult(fs.readTextAsync("absent.sav"));
            assert(!missing.ok && missing.diagnostics.len() > 0);
            local invalid = await asyncTaskResult(fs.writeTextAtomicAsync("../outside", "bad"));
            assert(!invalid.ok);
            return "ok";
        }

        function eve_init() {
            assert(fs.setIdentity("eve_async_await_test", true));
            assert(fs.setupWriteDirectory());
            verify().then(function(result) { phase = result; },
                          function(error) { phase = "error: " + error; });
        }

        function eve_update(dt) {
            frames++;
            if (phase == "pending" && saves[0].value.getStatus() == "queued" &&
                saves[1].value.getStatus() == "queued" &&
                route.value.getStatus() == "queued")
                queuedFrames++;
        }
        function eve_quit() {
            local finalSave = fs.writeTextAtomicAsync("slot.sav", "on quit");
            assert(finalSave.ok && !finalSave.value.isDone());
        }
    )SQ",
                      "async-acceptance.nut");
    const auto    frame = runtime.compileSource("async_pump(); eve_update(0.016); async_pump();", "async-frame.nut");
    WorkerBarrier busy;
    runtime.runSource("eve_init();", "async-start.nut");
    for (int i = 0; i < 3; ++i) runtime.execute(frame);
    const auto initial = runtime.vm().get<std::string>("phase");
    REQUIRE_EQ(initial, std::string("pending"));
    const int queued = runtime.vm().get<int>("queuedFrames");
    REQUIRE_EQ(queued, 3);
    busy.release.set_value();
    const auto deadline = Clock::now() + std::chrono::seconds(5);
    while (runtime.vm().get<std::string>("phase") == "pending" && Clock::now() < deadline) {
        runtime.execute(frame);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const auto outcome = runtime.vm().get<std::string>("phase");
    REQUIRE_EQ(outcome, std::string("ok"));
    const int frames   = runtime.vm().get<int>("frames");
    const int submitUs = runtime.vm().get<int>("submitUs");
    CHECK(frames > queued);
    REQUIRE(!busy.timeout->load());
    WorkerBarrier quitting;
    runtime.runSource("eve_quit();", "async-quit.nut");
    runtime.shutdown();
    quitting.release.set_value();
    auto saved = finish(filesystem::readAsync("slot.sav"));
    REQUIRE(saved.ok());
    REQUIRE_EQ(saved.value(), std::string("on quit"));
    REQUIRE(!quitting.timeout->load());
    REQUIRE(filesystem::Filesystem::create()->remove("slot.sav"));
    std::printf(
        "[async-receipt] queued_updates=%d total_updates=%d grid=256x256 capture_and_submit_us=%d shutdown_save=ok\n",
        queued, frames, submitUs);
}
}  // namespace

TEST_CASE("async.script.databaseAndJson") {
    Runtime runtime(4096, ssq::Libs::ALL);
    runtime.initialize();
    runtime.runSource(async_content, "async.nut");
    WorkerBarrier barrier;
    runtime.runSource(R"SQ(
        phase <- "pending";
        local db = eve.DatabaseConnection();
        local data = eve.DataModule();
        local create = db.executeAsync("CREATE TABLE t(n INTEGER)");
        local insert = db.executeAsync("INSERT INTO t VALUES (42)");
        local skip = db.executeAsync("INSERT INTO t VALUES (7)");
        assert(skip.value.cancel().ok);
        local broken = db.queryJsonAsync("SELECT * FROM absent");
        local query = db.queryJsonAsync("SELECT n FROM t");
        db.close();
        assert(!db.executeAsync("SELECT 1").ok);
        local input = { nums = [3,4] };
        local encoded = data.encodeJsonAsync(input);
        input.nums[0] = 9;
        assert(encoded.ok && !encoded.value.isDone() && !query.value.isDone());
        async function verifyData() {
            local made = await asyncTaskResult(create);
            assert(made.ok);
            local wrote = await asyncTaskResult(insert);
            assert(wrote.ok && wrote.value == 1);
            local errorRow = await asyncTaskResult(broken);
            assert(!errorRow.ok);
            local rows = await asyncTaskResult(query);
            assert(rows.ok);
            local decoded = await asyncTaskResult(data.decodeJsonAsync(rows.value));
            assert(decoded.ok && decoded.value.len() == 1 && decoded.value[0].n == 42);
            local text = await asyncTaskResult(encoded);
            local copy = await asyncTaskResult(data.decodeJsonAsync(text.value));
            assert(copy.ok && copy.value.nums[0] == 3);
            local invalid = await asyncTaskResult(data.decodeJsonAsync("{"));
            assert(!invalid.ok);
            return "ok";
        }
        verifyData().then(function(v){phase=v;},function(e){phase="error " + e;});
    )SQ",
                      "database-json.nut");
    barrier.release.set_value();
    const auto frame    = runtime.compileSource("async_pump();", "pump.nut");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (runtime.vm().get<std::string>("phase") == "pending" && std::chrono::steady_clock::now() < deadline) {
        runtime.execute(frame);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const auto outcome = runtime.vm().get<std::string>("phase");
    REQUIRE_EQ(outcome, std::string("ok"));
    CHECK(!barrier.timeout->load());
}

TEST_CASE("async.scene.progressAndBudget") {
    auto* fs = filesystem::Filesystem::create();
    REQUIRE(fs->setIdentity("eve_async_budget", true));
    REQUIRE(fs->setupWriteDirectory());
    const char obj[] = "o test\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    for (auto path : {"first.obj", "second.obj", "third.obj"}) fs->write(path, obj, sizeof(obj) - 1);
    auto&         cache = ResourceManager::getInstance();
    WorkerBarrier barrier;
    const auto    key = ResourceManager::makeKey("first.obj", "filedata=1");
    const auto    bad = ResourceManager::makeKey("absent.obj", "filedata=1");
    REQUIRE(filesystem::requestPreparedFile("first.obj").ok());
    REQUIRE(filesystem::requestPreparedFile("absent.obj").ok());
    CHECK(cache.loadProgress(key) == "loading");
    REQUIRE(cache.isPending(key));
    barrier.release.set_value();
    auto* loader    = sceneloader::SceneLoader::create();
    int   callbacks = 0;
    bool  rejected  = true;
    for (auto path : {"first.obj", "second.obj", "third.obj"}) {
        REQUIRE(loader->loadAsync(path, {}, [&](scene::SceneHost*) {
            ++callbacks;
            rejected = rejected && !loader->pollAsyncBudget(1, 100).ok();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }));
    }
    REQUIRE(loader->prewarm("absent.obj"));
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline &&
           (loader->asyncProgress("first.obj") == "decoding" || loader->asyncProgress("second.obj") == "decoding" ||
            loader->asyncProgress("third.obj") == "decoding" || loader->asyncProgress("absent.obj") == "decoding" ||
            cache.loadProgress(bad) == "loading" || cache.loadProgress(key) == "loading"))
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(cache.loadProgress(key) == "ready");
    CHECK(cache.loadProgress(bad) == "failed");
    REQUIRE(!cache.isPending(bad));
    CHECK(!filesystem::readPreparedFile("absent.obj", 1024).ok());
    CHECK(cache.loadProgress(bad) == "missing");
    CHECK(loader->asyncProgress("absent.obj") == "failed");
    REQUIRE(loader->asyncProgress("first.obj") == "ready");
    REQUIRE(loader->asyncProgress("second.obj") == "ready");
    CHECK(!loader->loadAsync("first.obj"));
    CHECK(!loader->pollAsyncBudget(0, 1).ok());
    auto first = loader->pollAsyncBudget(1, 100000);
    REQUIRE(first.ok());
    CHECK(first.value() == 1);
    CHECK(loader->pendingAsyncCount() == 2);
    auto second = loader->pollAsyncBudget(2, 1000);
    REQUIRE(second.ok());
    CHECK(second.value() == 1);
    CHECK(loader->pendingAsyncCount() == 1);
    const int remaining = loader->pollAsync();
    CHECK(remaining == 1);
    CHECK(callbacks == 3);
    CHECK(rejected);
    for (auto path : {"first.obj", "second.obj", "third.obj"}) {
        CHECK(loader->asyncProgress(path) == "loaded");
        loader->unload(path);
    }
}
