#pragma once

/**
 * @brief Minimal streaming ZIP writer used by `eve zip` / `eve package` to produce a
 * PhysFS-mountable game archive (.eve). Entries are DEFLATE-compressed (method 8)
 * using zlib's raw deflate. The output is a standard ZIP readable by PhysFS.
 */

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <zlib.h>

namespace eve::cmdline {

/** @brief 0 = STORED（不压缩），8 = DEFLATE。 */
#define EVE_ZIP_METHOD 8

namespace detail {

/** @brief Raw deflate（无 zlib/gzip 包装），ZIP method 8 条目需要。 */
inline bool rawDeflate(const char* in, size_t inLen, std::vector<char>& out) {
    z_stream stream = {};
    stream.next_in  = reinterpret_cast<Bytef*>(const_cast<char*>(in));
    stream.avail_in = static_cast<uInt>(inLen);

    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        return false;

    out.resize(inLen > 0 ? static_cast<size_t>(deflateBound(&stream, static_cast<uLong>(inLen))) : 1024);

    stream.next_out  = reinterpret_cast<Bytef*>(out.data());
    stream.avail_out = static_cast<uInt>(out.size());

    int ret = deflate(&stream, Z_FINISH);
    bool ok = (ret == Z_STREAM_END);
    /** @brief Deflate end. */
    deflateEnd(&stream);

    if (!ok) return false;
    out.resize(stream.total_out);
    return true;
}

/** @brief 以小端序写入 uint16 / uint32。 */
inline void put16(std::vector<char>& b, uint16_t v) {
    b.push_back(static_cast<char>(v & 0xFF));
    b.push_back(static_cast<char>((v >> 8) & 0xFF));
}
/** @brief Put 32. */
inline void put32(std::vector<char>& b, uint32_t v) {
    b.push_back(static_cast<char>(v & 0xFF));
    b.push_back(static_cast<char>((v >> 8) & 0xFF));
    b.push_back(static_cast<char>((v >> 16) & 0xFF));
    b.push_back(static_cast<char>((v >> 24) & 0xFF));
}

}  // namespace detail

/** @brief 流式 ZIP 写入器：open → addFile×N → finish。 */
class ZipWriter {
public:
    /** @brief 打开目标归档；必须在任何 addFile() 之前调用。 */
    bool open(const std::string& outPath) {
        outFile_.open(outPath, std::ios::binary | std::ios::trunc);
        return outFile_.is_open();
    }

    /** @brief 添加一个普通文件；relPath 使用 '/' 分隔、相对归档根。 */
    bool addFile(const std::string& relPath, const char* data, size_t size) {
        const uint32_t localOffset = static_cast<uint32_t>(offset_);
        uint32_t crc = static_cast<uint32_t>(crc32(0, reinterpret_cast<const Bytef*>(data),
                                                   static_cast<uInt>(size)));

        std::vector<char> compressed;
#if EVE_ZIP_METHOD == 8
        if (!detail::rawDeflate(data, size, compressed)) return false;
#else
        compressed.assign(data, data + size);
#endif

        std::vector<char> lfh;
        lfh.reserve(30 + relPath.size());
        /** @brief Put 32. */
        detail::put32(lfh, 0x04034B50);            // local file header signature
        /** @brief Put 16. */
        detail::put16(lfh, 20);                    // version needed
        /** @brief Put 16. */
        detail::put16(lfh, 0);                     // general purpose bit flag
        /** @brief Put 16. */
        detail::put16(lfh, EVE_ZIP_METHOD);        // compression method
        /** @brief Put 16. */
        detail::put16(lfh, 0);                     // last mod time
        /** @brief Put 16. */
        detail::put16(lfh, 0x21);                  // last mod date (1980-01-01)
        /** @brief Put 32. */
        detail::put32(lfh, crc);
        /** @brief Put 32. */
        detail::put32(lfh, static_cast<uint32_t>(compressed.size()));
        /** @brief Put 32. */
        detail::put32(lfh, static_cast<uint32_t>(size));
        /** @brief Put 16. */
        detail::put16(lfh, static_cast<uint16_t>(relPath.size()));
        /** @brief Put 16. */
        detail::put16(lfh, 0);                     // extra field length
        lfh.insert(lfh.end(), relPath.begin(), relPath.end());

        if (!writeRaw(lfh)) return false;
        if (!writeRaw(compressed)) return false;

        CentralEntry e;
        e.relPath        = relPath;
        e.crc            = crc;
        e.compressedSz   = static_cast<uint32_t>(compressed.size());
        e.uncompressedSz = static_cast<uint32_t>(size);
        e.localOffset    = localOffset;
        entries_.push_back(std::move(e));

        return true;
    }

    /** @brief 写入中央目录 + EOCD 并关闭归档。 */
    bool finish() {
        if (!outFile_.is_open()) return false;
        const uint32_t cdStart = static_cast<uint32_t>(offset_);
        for (const auto& e : entries_) {
            std::vector<char> cd;
            cd.reserve(46 + e.relPath.size());
            /** @brief Put 32. */
            detail::put32(cd, 0x02014B50);         // central directory signature
            /** @brief Put 16. */
            detail::put16(cd, 20);                 // version made by
            /** @brief Put 16. */
            detail::put16(cd, 20);                 // version needed
            /** @brief Put 16. */
            detail::put16(cd, 0);                  // flags
            /** @brief Put 16. */
            detail::put16(cd, EVE_ZIP_METHOD);     // method
            /** @brief Put 16. */
            detail::put16(cd, 0);                  // mod time
            /** @brief Put 16. */
            detail::put16(cd, 0x21);               // mod date
            /** @brief Put 32. */
            detail::put32(cd, e.crc);
            /** @brief Put 32. */
            detail::put32(cd, e.compressedSz);
            /** @brief Put 32. */
            detail::put32(cd, e.uncompressedSz);
            /** @brief Put 16. */
            detail::put16(cd, static_cast<uint16_t>(e.relPath.size()));
            /** @brief Put 16. */
            detail::put16(cd, 0);                  // extra
            /** @brief Put 16. */
            detail::put16(cd, 0);                  // comment
            /** @brief Put 16. */
            detail::put16(cd, 0);                  // disk number
            /** @brief Put 16. */
            detail::put16(cd, 0);                  // internal attrs
            /** @brief Put 32. */
            detail::put32(cd, 0);                  // external attrs
            /** @brief Put 32. */
            detail::put32(cd, e.localOffset);
            cd.insert(cd.end(), e.relPath.begin(), e.relPath.end());

            if (!writeRaw(cd)) return false;
        }
        const uint32_t cdEnd = static_cast<uint32_t>(offset_);

        std::vector<char> eocd;
        /** @brief Put 32. */
        detail::put32(eocd, 0x06054B50);           // end of central directory
        /** @brief Put 16. */
        detail::put16(eocd, 0);                    // disk number
        /** @brief Put 16. */
        detail::put16(eocd, 0);                    // cd start disk
        /** @brief Put 16. */
        detail::put16(eocd, static_cast<uint16_t>(entries_.size()));
        /** @brief Put 16. */
        detail::put16(eocd, static_cast<uint16_t>(entries_.size()));
        /** @brief Put 32. */
        detail::put32(eocd, cdEnd - cdStart);
        /** @brief Put 32. */
        detail::put32(eocd, cdStart);
        /** @brief Put 16. */
        detail::put16(eocd, 0);                    // comment length
        if (!writeRaw(eocd)) return false;

        outFile_.close();
        return true;
    }

private:
    struct CentralEntry {
        std::string relPath;
        uint32_t    crc = 0;
        uint32_t    compressedSz = 0;
        uint32_t    uncompressedSz = 0;
        uint32_t    localOffset = 0;
    };

    bool writeRaw(const std::vector<char>& data) {
        if (!outFile_.is_open()) return false;
        outFile_.write(data.data(), static_cast<std::streamsize>(data.size()));
        offset_ += data.size();
        return static_cast<bool>(outFile_);
    }

    std::ofstream outFile_;
    uint64_t      offset_ = 0;
    std::vector<CentralEntry> entries_;
};

    // Walk a game directory and write every regular file into a single .eve archive.
    /** @brief Creates game archive. */
    inline bool createGameArchive(
        const std::filesystem::path& gameDir, const std::filesystem::path& outArchive,
        const std::vector<std::pair<std::string, std::string>>& generatedEntries = {}) {
        std::error_code ec;
        if (!std::filesystem::is_directory(gameDir, ec)) return false;

        ZipWriter writer;
        if (!writer.open(outArchive.string())) return false;

    // Recursively collect files, preserving relative paths with '/' separators.
    std::vector<std::filesystem::path> files;
    // Never archive the output file itself: `eve zip .` writes <cwd>.eve into
    // the directory being walked, and a mid-write snapshot of the archive would
    // be embedded (or fail to open) depending on the OS's file-sharing rules.
    std::filesystem::path outAbs;
    {
        std::error_code aec;
        outAbs = std::filesystem::absolute(outArchive, aec).lexically_normal();
        if (aec) outAbs.clear();
    }
    /** @brief It. */
    std::filesystem::recursive_directory_iterator it(
        gameDir, std::filesystem::directory_options::skip_permission_denied, ec);
    std::filesystem::recursive_directory_iterator end;
    for (; it != end; it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        const auto relative = it->path().lexically_relative(gameDir);
        // Project plugin state is local tooling data, never game content. The
        // engine's generated .eve/script-modules.manifest is added separately.
        if (!relative.empty() && *relative.begin() == ".eve") {
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }
        if (relative == "eve-project.json" || relative == "eve-plugins.lock" || relative == "steam_appid.txt") continue;
        if (!it->is_regular_file()) continue;
        if (!outAbs.empty()) {
            std::error_code aec;
            if (std::filesystem::absolute(it->path(), aec).lexically_normal() == outAbs)
                continue;
        }
        files.push_back(it->path());
    }

    std::sort(files.begin(), files.end(), [&](const auto& left, const auto& right) {
        return left.lexically_relative(gameDir).generic_string() < right.lexically_relative(gameDir).generic_string();
    });
    for (const auto& file : files) {
        std::string rel = std::filesystem::relative(file, gameDir, ec).generic_string();
        if (rel.empty()) continue;
        // Always use '/' inside the archive.
        for (char& c : rel)
            if (c == '\\') c = '/';

        /** @brief In. */
        std::ifstream in(file, std::ios::binary);
        if (!in) continue;
        in.seekg(0, std::ios::end);
        const auto size = static_cast<size_t>(in.tellg());
        in.seekg(0, std::ios::beg);

        // One owning buffer per file, released before the next archive entry.
        auto buf = std::vector<char>(size);
        if (size > 0) in.read(buf.data(), static_cast<std::streamsize>(size));
        if (!in && size > 0) continue;

        if (!writer.addFile(rel, buf.data(), buf.size())) return false;
    }

        for (const auto& [name, contents] : generatedEntries) {
            if (name.empty() || name.front() == '/' || name.find("..") != std::string::npos) return false;
            if (!writer.addFile(name, contents.data(), contents.size())) return false;
        }

        return writer.finish();
    }

}  // namespace eve::cmdline

