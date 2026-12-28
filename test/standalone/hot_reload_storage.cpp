// eve-test-policy: {"schema":"evengine.test-policy","version":1,"module":"filesystem","role":"probe","default":"platform-file"}
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../../src/modules/filesystem/HotReloadStorage.h"
#include <cassert>
#include <chrono>

int main() {
    namespace fs = std::filesystem;
    using eve::filesystem::hot_storage::WriteStatus;
    using eve::filesystem::hot_storage::write;
    const auto parent = fs::temp_directory_path() / ("eve-hot-storage-" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()));
    assert(fs::create_directory(parent));
    const auto root = parent / "cache", outside = parent / "outside";
    fs::create_directories(outside);
    assert(write(root.string(), "scripts/main.nut", "ok") == WriteStatus::success);
    assert(write(root.string(), "../outside/file", "unexpected") == WriteStatus::invalidTarget);
    assert(write(root.string(), (outside / "file").string(), "unexpected") == WriteStatus::invalidTarget);
#ifndef _WIN32
    fs::create_directory_symlink(outside, root / "linked");
    assert(write(root.string(), "linked/file", "unexpected") == WriteStatus::invalidTarget);
    fs::create_symlink(outside / "file", root / "dangling");
    assert(write(root.string(), "dangling", "unexpected") == WriteStatus::invalidTarget);
#endif
    assert(!fs::exists(outside / "file"));
    std::string contents;
    std::ifstream(root / "scripts/main.nut") >> contents;
    assert(contents == "ok");
    fs::remove_all(parent);
}
