#pragma once

#include <filesystem>
#include <fstream>
#include <string>

namespace eve::filesystem::hot_storage {

// The root is selected locally. Remote names must describe ordinary files below it.
inline std::filesystem::path target(const std::string& root, const std::string& name) {
    namespace fs = std::filesystem;
    if (root.empty() || name.empty() || name.find_first_of("\\:") != std::string::npos ||
        name.find('\0') != std::string::npos) return {};
    const fs::path relative(name);
    if (relative.has_root_path() || !relative.has_filename()) return {};
    fs::path path(root);
    for (const auto& part : relative) {
        if (part == "." || part == "..") return {};
#ifdef _WIN32
        const auto text = part.string();
        if (text.back() == ' ' || text.back() == '.') return {};
        if (text.find_first_of("<>\"|?*") != std::string::npos) return {};
#endif
        path /= part;
        std::error_code ec;
        const auto status = fs::symlink_status(path, ec);
        if (ec && ec != std::errc::no_such_file_or_directory) return {};
        if (fs::is_symlink(status)) return {};
    }
    std::error_code ec;
    if (fs::exists(path, ec) && (!fs::is_regular_file(path, ec) || fs::hard_link_count(path, ec) != 1)) return {};
    return ec ? fs::path{} : path;
}

inline bool write(const std::string& root, const std::string& name, const std::string& bytes) {
    const auto path = target(root, name);
    if (path.empty()) return false;
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) return false;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    file.close();
    return file.good();
}

}  // namespace eve::filesystem::hot_storage
