// Run with a unique temporary directory as argv[1].
#include "../../src/modules/filesystem/HotReloadStorage.h"
#include <cassert>

int main(int argc, char** argv) {
    assert(argc == 2);
    namespace fs = std::filesystem;
    using eve::filesystem::hot_storage::write;
    const fs::path parent(argv[1]), root = parent / "cache", outside = parent / "outside";
    fs::create_directories(outside);
    assert(write(root.string(), "scripts/main.nut", "ok"));
    assert(!write(root.string(), "../outside/file", "unexpected"));
    assert(!write(root.string(), (outside / "file").string(), "unexpected"));
#ifndef _WIN32
    fs::create_directory_symlink(outside, root / "linked");
    assert(!write(root.string(), "linked/file", "unexpected"));
    fs::create_symlink(outside / "file", root / "dangling");
    assert(!write(root.string(), "dangling", "unexpected"));
#endif
    assert(!fs::exists(outside / "file"));
    std::string contents;
    std::ifstream(root / "scripts/main.nut") >> contents;
    assert(contents == "ok");
}
