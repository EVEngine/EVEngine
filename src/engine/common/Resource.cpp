#include "common/Resource.h"
#include "common/AsyncWork.h"
#include "common/Capability.h"
#include "common/Diagnostic.h"
#include "common/Exception.h"

#include <memory>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

namespace eve {

ResourceManager& ResourceManager::getInstance() {
    // Intentionally leaked: cached CPU resources may own third-party handles
    // (FreeType faces, Assimp scenes, image decode handlers) whose libraries
    // are torn down at process exit in an unspecified TU order. Destroying
    // cached entries from the singleton destructor can therefore crash at
    // exit. Keeping the singleton alive until the OS reclaims it avoids
    // exit-time destructors entirely; explicit unload()/clear() still release
    // entries during the run.
    static ResourceManager* instance = new ResourceManager();
    instance->ensureRegistered();
    return *instance;
}

std::string ResourceManager::normalizePath(std::string path) {
    for (char &c : path) {
        if (c == '\\') c = '/';
    }
    while (path.size() >= 2 && path[0] == '.' && path[1] == '/') path.erase(0, 2);
    while (path.size() > 1 && path.back() == '/') path.pop_back();
    return path;
}

std::string ResourceManager::makeKey(const std::string &path, const std::string &query) {
    std::string key = normalizePath(path);
    if (!query.empty()) {
        key += '?';
        key += query;
    }
    return key;
}

std::string ResourceManager::pathOfKey(const std::string &key) {
    const auto q = key.find('?');
    return normalizePath(q == std::string::npos ? key : key.substr(0, q));
}

void ResourceManager::ensureRegistered() {
    std::lock_guard<std::mutex> lock(mu_);
    if (registered_) return;
    eve::cap::addListener<eve::caps::IAssetReloader>(this, eve::caps::IAssetReloader::kCache);
    registered_ = true;
}

size_t ResourceManager::count() const {
    std::lock_guard<std::mutex> lock(mu_);
    return resources.size();
}

Resource *ResourceManager::loadUncached(const std::string &norm) {
    Resource *loaded = nullptr;
    eve::cap::forEachUntil<eve::caps::IAssetReloader>([&](eve::caps::IAssetReloader *r) {
        if (r == this) return false;
        if (!r->handlesPath(norm)) return false;
        loaded = r->load(norm);
        return loaded != nullptr;
    });
    if (loaded) loaded->setUri(norm);
    return loaded;
}

void ResourceManager::runLoadJob(std::string norm, uint64_t epoch,
                                 const std::function<Resource *(const std::string &)> &loader) {
    // The candidate is owned from the moment the provider hands it over, so every
    // early return below releases it exactly once without an explicit delete.
    script::Owned<Resource> loaded;
    std::string error;
    try {
        loaded.reset(loader ? loader(norm) : loadUncached(norm));
        if (loader && loaded) loaded->setUri(norm);
    } catch (const std::exception &ex) {
        error = ex.what();
    } catch (...) {
        error = "unknown resource load failure";
    }

    std::lock_guard<std::mutex> lock(mu_);
    auto pendingIt = pending_.find(norm);
    if (epoch_ != epoch) {
        if (pendingIt != pending_.end()) {
            pendingIt->second->done = true;
            pending_.erase(pendingIt);
        }
        cv_.notify_all();
        return;
    }
    if (!error.empty() || !loaded) {
        if (pendingIt != pending_.end()) {
            pendingIt->second->done = true;
            pendingIt->second->failed = true;
            pendingIt->second->error  = error.empty() ? std::string("no provider claimed key") : std::move(error);
        }
        cv_.notify_all();
        return;
    }
    // Check the map before registering: a concurrent load of the same key may have won the
    // race while this candidate decoded. Registering first and erasing afterwards would
    // leave the candidate stranded in the registry whenever that erase cannot complete.
    if (resources.find(norm) != resources.end()) {
        if (pendingIt != pending_.end()) {
            pendingIt->second->done = true;
            pending_.erase(pendingIt);
        }
        cv_.notify_all();
        return;  // `loaded` destroys the losing candidate
    }
    auto entry = registry_.emplace(std::move(loaded));
    if (!entry.ok()) {
        if (pendingIt != pending_.end()) {
            pendingIt->second->done   = true;
            pendingIt->second->failed = true;
            pendingIt->second->error  = entry.status().describe();
        }
        cv_.notify_all();
        return;
    }
    // No second element can appear for `norm` between the check above and this insert:
    // both run under mu_.
    resources.emplace(norm, entry.value());
    if (pendingIt != pending_.end()) {
        pendingIt->second->done = true;
        pending_.erase(pendingIt);
    }
    cv_.notify_all();
}

Resource *ResourceManager::get(std::string key) {
    auto waited = waitFor(std::move(key));
    if (waited.ok()) return &waited.value().get();
    if (waited.code() == eve::StatusCode::NotFound) return nullptr;
    const std::string detail = waited.status().describe();
    throw eve::Exception("%s", detail.c_str());
}

bool ResourceManager::isPending(const std::string &key) const {
    const auto                  norm = makeKey(key);
    std::lock_guard<std::mutex> lock(mu_);
    const auto                  it = pending_.find(norm);
    return it != pending_.end() && !it->second->done;
}

eve::Result<void> ResourceManager::request(std::string key) { return requestWithLoader(std::move(key), {}); }

eve::Result<void> ResourceManager::requestWithLoader(std::string                                    key,
                                                     std::function<Resource *(const std::string &)> loader) {
    const std::string norm = makeKey(std::move(key));
    if (norm.empty()) {
        return eve::Result<void>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "empty resource key"));
    }
    ensureRegistered();

    std::shared_ptr<AsyncLoad> job;
    uint64_t epoch = 0;
    {
        std::lock_guard<std::mutex> lock(mu_);
        auto cached = resources.find(norm);
        if (cached != resources.end())
            return eve::Result<void>::success(eve::Status::success(eve::StatusCode::NoOp));
        auto pendingIt = pending_.find(norm);
        if (pendingIt != pending_.end() && !pendingIt->second->done)
            return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Pending));
        if (pendingIt != pending_.end()) pending_.erase(pendingIt);

        bool claimed = false;
        eve::cap::forEachUntil<eve::caps::IAssetReloader>([&](eve::caps::IAssetReloader *r) {
            if (r == this) return false;
            if (!r->handlesPath(norm)) return false;
            claimed = true;
            return true;
        });
        if (!claimed) {
            return eve::Result<void>::failure(
                eve::Diagnostic::error(eve::DiagnosticCode::NotFound, "no provider claimed key", norm));
        }

        job = std::make_shared<AsyncLoad>();
        job->epoch = epoch_;
        epoch = epoch_;
        pending_.emplace(norm, job);
    }

    auto *executor = eve::cap::query<eve::caps::IAsyncWorkExecutor>();
    if (!executor) {
        runLoadJob(norm, epoch, loader);
        std::lock_guard<std::mutex> lock(mu_);
        if (resources.find(norm) != resources.end())
            return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
        return eve::Result<void>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Failed, "inline resource load failed", norm));
    }

    auto submitted =
        executor->submit([this, norm, epoch, loader = std::move(loader)] { runLoadJob(norm, epoch, loader); });
    if (!submitted.ok()) {
        std::lock_guard<std::mutex> lock(mu_);
        pending_.erase(norm);
        cv_.notify_all();
        return submitted;
    }
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

eve::Result<void> ResourceManager::requestAll(std::span<const std::string> keys) {
    for (const auto &key : keys) {
        auto one = request(key);
        if (!one.ok()) return one;
        one.ignore("queued or already cached/pending");
    }
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

std::string ResourceManager::loadProgress(const std::string &key) const {
    const auto      norm = makeKey(key);
    std::lock_guard lock(mu_);
    if (resources.count(norm)) return "ready";
    auto it = pending_.find(norm);
    if (it == pending_.end()) return "missing";
    return it->second->failed ? "failed" : "loading";
}

OptionalRef<Resource> ResourceManager::peek(const std::string &key) {
    const std::string norm = makeKey(key);
    std::lock_guard<std::mutex> lock(mu_);
    auto it = resources.find(norm);
    if (it == resources.end()) return std::nullopt;
    Resource *live = borrowLocked(it->second);
    if (live == nullptr) return std::nullopt;
    return std::ref(*live);
}

ResultRef<Resource> ResourceManager::waitFor(std::string key) {
    const std::string norm = makeKey(std::move(key));
    if (norm.empty()) {
        return ResultRef<Resource>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "empty resource key"));
    }
    ensureRegistered();

    std::shared_ptr<AsyncLoad> job;
    {
        std::unique_lock<std::mutex> lock(mu_);
        auto cached = resources.find(norm);
        if (cached != resources.end()) {
            if (Resource *live = borrowLocked(cached->second)) {
                return ResultRef<Resource>::success(std::ref(*live));
            }
        }
        auto pendingIt = pending_.find(norm);
        if (pendingIt != pending_.end()) job = pendingIt->second;
        if (job) {
            cv_.wait(lock, [&] { return job->done || resources.find(norm) != resources.end(); });
            cached = resources.find(norm);
            if (cached != resources.end()) {
                if (Resource *live = borrowLocked(cached->second)) {
                    return ResultRef<Resource>::success(std::ref(*live));
                }
            }
            if (job->failed) {
                auto current = pending_.find(norm);
                if (current != pending_.end() && current->second == job) pending_.erase(current);
                return ResultRef<Resource>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::Failed,
                    job->error.empty() ? "async resource load failed" : job->error, norm));
            }
        }
    }

    if (job && job->done) {
        std::lock_guard<std::mutex> lock(mu_);
        auto cached = resources.find(norm);
        if (cached != resources.end()) {
            if (Resource *live = borrowLocked(cached->second)) {
                return ResultRef<Resource>::success(std::ref(*live));
            }
        }
        if (job->failed) {
            return ResultRef<Resource>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::Failed,
                job->error.empty() ? "async resource load failed" : job->error, norm));
        }
    }

    script::Owned<Resource> loaded;
    try {
        loaded.reset(loadUncached(norm));
    } catch (const std::exception &ex) {
        return ResultRef<Resource>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Failed, ex.what(), norm));
    }
    if (!loaded) {
        return ResultRef<Resource>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::NotFound, "no provider claimed key", norm));
    }

    std::lock_guard<std::mutex> lock(mu_);
    // The decode ran outside the lock, so another thread may have cached the key
    // meanwhile: keep that entry and drop this candidate instead of inserting twice.
    auto existing = resources.find(norm);
    if (existing != resources.end()) {
        if (Resource *live = borrowLocked(existing->second)) {
            return ResultRef<Resource>::success(std::ref(*live));
        }
    }
    auto entry = registry_.emplace(std::move(loaded));
    if (!entry.ok()) {
        return ResultRef<Resource>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Failed, entry.status().describe(), norm));
    }
    resources.emplace(norm, entry.value());
    Resource *live = borrowLocked(entry.value());
    if (live == nullptr) {
        return ResultRef<Resource>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Failed, "cached resource could not be resolved", norm));
    }
    return ResultRef<Resource>::success(std::ref(*live));
}

eve::Result<ResourcePin> ResourceManager::pin(Resource *resource) {
    if (resource == nullptr) {
        return eve::Result<ResourcePin>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, "cannot pin a null resource"));
    }
    std::lock_guard<std::mutex> lock(mu_);
    for (auto &kv : resources) {
        if (borrowLocked(kv.second) != resource) continue;
        return registry_.pin(kv.second);
    }
    // Deliberately does not name the resource: the caller's borrowed pointer may already
    // have been destroyed by a concurrent unload() before this call ran.
    return eve::Result<ResourcePin>::failure(
        eve::Diagnostic::error(eve::DiagnosticCode::NotFound, "resource is not cached"));
}

size_t ResourceManager::pendingCount() const {
    std::lock_guard<std::mutex> lock(mu_);
    return pending_.size();
}

void ResourceManager::unload(std::string key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto                        it = resources.find(makeKey(std::move(key)));
    if (it == resources.end()) return;
    // The handle goes stale at once; a pinned payload is destroyed when the last pin is
    // released, which is what keeps a playing SoundData alive. A failed erase (free-list
    // bookkeeping could not grow) keeps the payload owned by a reachable slot, so the
    // mapping stays: dropping it would strand the resource until clear() or process exit.
    if (registry_.erase(it->second).ok()) resources.erase(it);
}

void ResourceManager::unloadPath(const std::string &path) {
    const std::string norm = normalizePath(path);
    std::lock_guard<std::mutex> lock(mu_);
    for (auto it = resources.begin(); it != resources.end();) {
        if (pathOfKey(it->first) != norm) {
            ++it;
            continue;
        }
        // Same rule as unload(): keep the mapping when the payload could not be released.
        if (registry_.erase(it->second).ok()) {
            it = resources.erase(it);
        } else {
            ++it;
        }
    }
}

void ResourceManager::clear() {
    {
        std::unique_lock<std::mutex> lock(mu_);
        ++epoch_;
        cv_.wait(lock, [&] {
            for (const auto &kv : pending_) {
                if (!kv.second->done) return false;
            }
            return true;
        });
        pending_.clear();
        registry_.clear();
        resources.clear();
    }
    if (registered_) {
        eve::cap::removeListener<eve::caps::IAssetReloader>(this);
        registered_ = false;
    }
}

bool ResourceManager::handlesPath(const std::string &normPath) const {
    const std::string norm = normalizePath(normPath);
    if (norm.empty()) return false;
    std::lock_guard<std::mutex> lock(mu_);
    for (const auto &kv : resources) {
        if (pathOfKey(kv.first) == norm) return true;
    }
    return false;
}

eve::Result<bool> ResourceManager::reload(const std::string &normPath) {
    const std::string norm = normalizePath(normPath);
    if (norm.empty()) return eve::Result<bool>::success(false);

    struct Prepared {
        std::string             key;
        ResourceRef             reference;
        script::Owned<Resource> replacement;
        Resource               *cached = nullptr;
    };

    std::vector<Prepared> prepared;
    {
        std::lock_guard<std::mutex> lock(mu_);
        std::set<std::string>       selectedKeys;
        std::set<Resource *>        selectedResources;
        const auto                  select = [&](const auto &entry, Resource *resource) {
            prepared.push_back({entry.first, entry.second, {}});
            selectedKeys.insert(entry.first);
            selectedResources.insert(resource);
        };
        for (const auto &entry : resources) {
            if (pathOfKey(entry.first) != norm) continue;
            if (auto *resource = borrowLocked(entry.second)) select(entry, resource);
        }
        if (prepared.empty()) return eve::Result<bool>::success(false);

        // Compute the root-first closure against one generation of each selected resource.
        bool expanded = true;
        while (expanded) {
            expanded = false;
            for (const auto &entry : resources) {
                if (selectedKeys.contains(entry.first)) continue;
                Resource *resource = borrowLocked(entry.second);
                if (resource == nullptr) continue;
                for (Resource *dependency : resource->getDependencies()) {
                    if (!selectedResources.contains(dependency)) continue;
                    select(entry, resource);
                    expanded = true;
                    break;
                }
            }
        }
    }

    for (auto &item : prepared) {
        item.replacement.reset(loadReplacement(item.key));
        if (!item.replacement) return eve::Result<bool>::success(false);
    }

    std::lock_guard<std::mutex> lock(mu_);
    for (auto &item : prepared) {
        const auto current = resources.find(item.key);
        if (current == resources.end() || current->second != item.reference) return eve::Result<bool>::success(false);
        item.cached = borrowLocked(item.reference);
        if (item.cached == nullptr) return eve::Result<bool>::success(false);
    }

    size_t committed = 0;
    try {
        for (; committed < prepared.size(); ++committed)
            prepared[committed].cached->adopt(*prepared[committed].replacement);
    } catch (...) {
        // adopt() is a payload swap. Candidates therefore hold the old state
        // after a successful commit and can restore it in reverse order.
        while (committed > 0) {
            --committed;
            try {
                prepared[committed].cached->adopt(*prepared[committed].replacement);
            } catch (...) {
                // The adopt contract requires a non-mutating failure. Keep
                // unwinding other entries even if a broken implementation
                // violates it.
            }
        }
        return eve::Result<bool>::success(false);
    }
    return eve::Result<bool>::success(true, eve::Status::success(eve::StatusCode::Applied));
}

Resource *ResourceManager::loadReplacement(const std::string &key) {
    try {
        return loadUncached(key);
    } catch (...) {
        return nullptr;
    }
}

std::vector<Resource *> Resource::getDependencies() const {
    std::vector<Resource *> borrowed;
    borrowed.reserve(dependencies.size());
    for (const auto &pin : dependencies) borrowed.push_back(pin.get());
    return borrowed;
}

eve::Result<void> Resource::addDependency(Resource &dependency) {
    // Address-based, never dereferenced: the dependency may have been unloaded since the
    // caller borrowed its reference.
    auto pinned = ResourceManager::getInstance().pin(&dependency);
    if (!pinned.ok()) return eve::Result<void>::failure(pinned.status());
    dependencies.push_back(std::move(pinned).takeValue());
    return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
}

}  // namespace eve
