#pragma once

#include <filesystem>
#include <fstream>
#include <string>

namespace eve::filesystem::hot_storage {

enum class WriteStatus { success, invalidTarget, createDirectoryFailed, openFailed, writeFailed };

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

[[nodiscard]] inline WriteStatus write(const std::string& root, const std::string& name,
                                       const std::string& bytes) {
    const auto path = target(root, name);
    if (path.empty()) return WriteStatus::invalidTarget;
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) return WriteStatus::createDirectoryFailed;
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) return WriteStatus::openFailed;
    file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    file.close();
    return file.good() ? WriteStatus::success : WriteStatus::writeFailed;
}

}  // namespace eve::filesystem::hot_storage
