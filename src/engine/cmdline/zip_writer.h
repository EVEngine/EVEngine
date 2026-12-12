#pragma once

/**
 * @brief Minimal streaming ZIP writer used by `eve zip` / `eve package` to produce a
 * PhysFS-mountable game archive (.eve). Entries are DEFLATE-compressed (method 8)
 * using zlib's raw deflate. The output is a standard ZIP readable by PhysFS.
 */

#include "common/Result.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include <zlib.h>

namespace eve::cmdline {

/** @brief 0 = STORED（不压缩），8 = DEFLATE。 */
#define EVE_ZIP_METHOD 8

namespace detail {

/** @brief Raw deflate（无 zlib/gzip 包装），ZIP method 8 条目需要。 */
inline bool rawDeflate(const char* in, size_t inLen, std::vector<char>& out) {
    if (inLen >= std::numeric_limits<uint32_t>::max() || inLen > std::numeric_limits<uInt>::max()) return false;
    z_stream stream = {};
    stream.next_in  = reinterpret_cast<Bytef*>(const_cast<char*>(in));
    stream.avail_in = static_cast<uInt>(inLen);

    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK)
        return false;
    struct DeflateScope {
        z_stream& stream;
        ~DeflateScope() { deflateEnd(&stream); }
    } cleanup{stream};
    const auto bound = deflateBound(&stream, static_cast<uLong>(inLen));
    if (bound >= std::numeric_limits<uint32_t>::max() || bound > std::numeric_limits<uInt>::max() || bound < inLen)
        return false;
    out.resize(static_cast<size_t>(bound));

    stream.next_out  = reinterpret_cast<Bytef*>(out.data());
    stream.avail_out = static_cast<uInt>(out.size());

    int ret = deflate(&stream, Z_FINISH);
    bool ok  = (ret == Z_STREAM_END);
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
        if (!outFile_ || !outFile_.is_open() || relPath.empty() ||
            relPath.size() > std::numeric_limits<uint16_t>::max() || size >= std::numeric_limits<uint32_t>::max() ||
            size > std::numeric_limits<uInt>::max() || entries_.size() >= std::numeric_limits<uint16_t>::max() - 1u ||
            (size != 0 && data == nullptr)) {
            outFile_.setstate(std::ios::failbit);
            return false;
        }
        const uint32_t localOffset = static_cast<uint32_t>(offset_);
        uint32_t crc = static_cast<uint32_t>(crc32(0, reinterpret_cast<const Bytef*>(data),
                                                   static_cast<uInt>(size)));

        std::vector<char> compressed;
#if EVE_ZIP_METHOD == 8
        if (!detail::rawDeflate(data, size, compressed)) {
            outFile_.setstate(std::ios::failbit);
            return false;
        }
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
        if (!outFile_ || !outFile_.is_open()) return false;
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
        return static_cast<bool>(outFile_);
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
        if (!outFile_ || !outFile_.is_open()) return false;
        if (data.size() >= std::numeric_limits<uint32_t>::max() - offset_) {
            outFile_.setstate(std::ios::failbit);
            return false;
        }
        outFile_.write(data.data(), static_cast<std::streamsize>(data.size()));
        offset_ += data.size();
        return static_cast<bool>(outFile_);
    }

    std::ofstream outFile_;
    uint64_t      offset_ = 0;
    std::vector<CentralEntry> entries_;
};

/**
 * @brief Create a ZIP32 game archive; any unreadable input or unrepresentable size fails the operation.
 * @param gameDir Borrowed source directory, stable throughout this synchronous call.
 * @param outArchive Output file to create or truncate; excluded from traversal when inside gameDir.
 * @param generatedEntries Borrowed name/content pairs appended after the directory's files.
 * @return Applied on success; InvalidArgument, Unsupported or Failed diagnostic with the offending path otherwise.
 * @ownership The archive owns copied bytes. Failure may leave incomplete output, which must not be published.
 * @thread Caller must exclude concurrent source/output mutations; no callbacks are invoked.
 * @cost Filesystem traversal plus compression is much more expensive than a query, linear in input bytes;
 * amortize once per package build. Peak scratch memory holds one source file and its compressed representation.
 * @throws std::bad_alloc If scratch storage cannot be allocated.
 */
[[nodiscard]] inline Result<void> createGameArchive(
    const std::filesystem::path& gameDir, const std::filesystem::path& outArchive,
    const std::vector<std::pair<std::string, std::string>>& generatedEntries = {}) try {
    namespace fs       = std::filesystem;
    const auto failure = [](DiagnosticCode code, std::string message, const fs::path& path) {
        return Result<void>::failure(Diagnostic::error(code, std::move(message), path.string(), {}, "cmdline.zip"));
    };
    if (!fs::is_directory(gameDir))
        return failure(DiagnosticCode::InvalidArgument, "archive source is not a directory", gameDir);
    ZipWriter writer;
    if (!writer.open(outArchive.string()))
        return failure(DiagnosticCode::Failed, "cannot open archive output", outArchive);

    // Exclude our output, but never silently omit a source because traversal or reading failed.
    const auto            outAbs = fs::absolute(outArchive).lexically_normal();
    std::vector<fs::path> files;
    for (auto it = fs::recursive_directory_iterator(gameDir); it != fs::recursive_directory_iterator(); ++it) {
        const auto relative = it->path().lexically_relative(gameDir);
        if (!relative.empty() && *relative.begin() == ".eve") {
            if (it->is_directory()) it.disable_recursion_pending();
            continue;
        }
        if (relative == "eve-project.json" || relative == "eve-plugins.lock" || relative == "steam_appid.txt") continue;
        if (!it->is_regular_file() || fs::absolute(it->path()).lexically_normal() == outAbs) continue;
        files.push_back(it->path());
    }
    std::sort(files.begin(), files.end(), [&](const auto& left, const auto& right) {
        return left.lexically_relative(gameDir).generic_string() < right.lexically_relative(gameDir).generic_string();
    });
    constexpr size_t maxEntries = std::numeric_limits<uint16_t>::max() - 1u;
    if (files.size() > maxEntries || generatedEntries.size() > maxEntries - files.size())
        return failure(DiagnosticCode::Unsupported, "archive entry count requires ZIP64", outArchive);
    for (const auto& file : files) {
        const std::string rel = file.lexically_relative(gameDir).generic_string();
        if (rel.empty()) return failure(DiagnosticCode::InvalidArgument, "empty archive entry path", file);
        if (rel.size() > std::numeric_limits<uint16_t>::max())
            return failure(DiagnosticCode::Unsupported, "archive entry name exceeds ZIP32 limits", file);
        std::ifstream input(file, std::ios::binary | std::ios::ate);
        if (!input) return failure(DiagnosticCode::Failed, "cannot open archive input", file);
        const std::streamoff length = input.tellg();
        if (length < 0) return failure(DiagnosticCode::Failed, "cannot determine archive input size", file);
        if (static_cast<uint64_t>(length) >= std::numeric_limits<uint32_t>::max() ||
            static_cast<uint64_t>(length) > std::numeric_limits<size_t>::max() ||
            static_cast<uint64_t>(length) > static_cast<uint64_t>(std::numeric_limits<std::streamsize>::max()))
            return failure(DiagnosticCode::Unsupported, "archive input size exceeds ZIP32 or host limits", file);
        input.seekg(0, std::ios::beg);
        if (!input) return failure(DiagnosticCode::Failed, "cannot seek archive input", file);
        auto bytes = std::vector<char>(static_cast<size_t>(length));
        if (!bytes.empty()) input.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!input) return failure(DiagnosticCode::Failed, "cannot read complete archive input", file);
        if (!writer.addFile(rel, bytes.data(), bytes.size()))
            return failure(DiagnosticCode::Failed, "cannot compress or write ZIP32 entry", file);
    }
    for (const auto& [name, contents] : generatedEntries) {
        if (name.empty() || name.front() == '/' || name.find("..") != std::string::npos)
            return failure(DiagnosticCode::InvalidArgument, "unsafe generated archive entry path", name);
        if (name.size() > std::numeric_limits<uint16_t>::max() ||
            contents.size() >= std::numeric_limits<uint32_t>::max())
            return failure(DiagnosticCode::Unsupported, "generated archive entry exceeds ZIP32 limits", name);
        if (!writer.addFile(name, contents.data(), contents.size()))
            return failure(DiagnosticCode::Failed, "cannot compress or write generated ZIP32 entry", name);
    }
    if (!writer.finish()) return failure(DiagnosticCode::Failed, "cannot finish archive output", outArchive);
    return Result<void>::success(Status::success(StatusCode::Applied));
} catch (const std::filesystem::filesystem_error& error) {
    return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, error.what(),
                                                   (error.path1().empty() ? outArchive : error.path1()).string(), {},
                                                   "cmdline.zip"));
}

}  // namespace eve::cmdline
