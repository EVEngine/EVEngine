#include "graphics/TexturePagePackage.h"
#include <algorithm>
#include <map>
#include <mutex>
#include <stdexcept>
#include <tuple>
#include "common/Value.h"
#include "data/HashFunction.h"
#include "filesystem/File.h"
#include "filesystem/Filesystem.h"

namespace eve::graphics {
namespace {
const Value& field(const Value& value, const char* key) {
    auto* found = value.find(key);
    if (!found) throw std::runtime_error("Missing page-package field");
    return *found;
}
std::int64_t integer(const Value& value, const char* key) {
    const auto& v = field(value, key);
    if (!v.isInt64()) throw std::runtime_error("Invalid page-package integer");
    return v.asInt();
}
std::string text(const Value& value, const char* key) {
    const auto& v = field(value, key);
    if (!v.isString()) throw std::runtime_error("Invalid page-package string");
    return v.asString();
}
Diagnostic error(const std::exception& ex) { return Diagnostic::error(DiagnosticCode::ParseError, ex.what()); }
}  // namespace
struct TexturePagePackage::Impl {
    struct Page {
        std::uint64_t offset;
        std::size_t   bytes;
        std::string   hash;
    };
    std::mutex                                readMutex;
    std::unique_ptr<filesystem::File>         file;
    int                                       width = 0, height = 0, tile = 0, border = 0;
    std::uint64_t                             payload = 0;
    std::map<std::tuple<int, int, int>, Page> pages;
};
TexturePagePackage::TexturePagePackage(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
TexturePagePackage::~TexturePagePackage() = default;
int                                         TexturePagePackage::width() const { return impl_->width; }
int                                         TexturePagePackage::height() const { return impl_->height; }
int                                         TexturePagePackage::tileSize() const { return impl_->tile; }
int                                         TexturePagePackage::borderSize() const { return impl_->border; }
Result<std::unique_ptr<TexturePagePackage>> TexturePagePackage::open(const std::string& path) {
    try {
        auto p = std::make_unique<Impl>();
        p->file.reset(filesystem::Filesystem::create()->newFile(path));
        if (!p->file || !p->file->open("r"))
            return Result<std::unique_ptr<TexturePagePackage>>::failure(
                Diagnostic::error(DiagnosticCode::NotFound, "Cannot open page package"));
        const auto size = p->file->getSize();
        if (size < 20) throw std::runtime_error("Truncated page package");

        unsigned char header[20]{};
        if (p->file->read(header, 20) != 20) throw std::runtime_error("Header read failed");
        if (std::string(reinterpret_cast<char*>(header), 8) != "EVTPKG01")
            throw std::runtime_error("Unknown package magic");
        auto le = [&](int start, int count) {
            std::uint64_t v = 0;
            for (int i = 0; i < count; ++i) v |= std::uint64_t(header[start + i]) << (8 * i);
            return v;
        };
        const auto length = le(12, 8);
        if (le(8, 4) != 1 || length > 16 * 1024 * 1024 || length > std::uint64_t(size) - 20)
            throw std::runtime_error("Unsupported package header");
        std::string json(static_cast<std::size_t>(length), '\0');
        if (p->file->read(json.data(), static_cast<std::int64_t>(length)) != static_cast<std::int64_t>(length))
            throw std::runtime_error("Index read failed");
        auto parsed = Value::fromJson(json);
        if (!parsed.ok()) return Result<std::unique_ptr<TexturePagePackage>>::failure(parsed.status());
        const auto& v        = parsed.value();
        const auto& required = field(v, "requiredFeatures");
        if (!required.isArray() || required.arraySize() != 0)
            return Result<std::unique_ptr<TexturePagePackage>>::failure(
                Diagnostic::error(DiagnosticCode::Unsupported, "Unsupported package required features"));
        if (text(v, "schema") != "eve.texture-page-package" || integer(v, "version") != 1 ||
            text(v, "format") != "RGBA8" || text(v, "colorSpace") != "linear" || text(v, "codec") != "none" ||
            text(v, "addressMode") != "repeat")
            throw std::runtime_error("Unsupported page encoding");
        const auto content = text(v, "contentId");
        if (content.size() != 64 || content.find_first_not_of("0123456789abcdef") != std::string::npos)
            throw std::runtime_error("Invalid content identity");
        const auto& build = field(v, "buildSettings");
        if (text(build, "filter") != "box" || integer(build, "version") != 1)
            return Result<std::unique_ptr<TexturePagePackage>>::failure(
                Diagnostic::error(DiagnosticCode::Unsupported, "Unsupported page build settings"));
        auto w = integer(v, "width"), h = integer(v, "height"), t = integer(v, "tile"), b = integer(v, "border");
        if (w <= 0 || h <= 0 || w > 268435456 || h > 268435456 || w * h > 268435456 || t < 4 || t > 1024 || b < 0 ||
            b >= t / 2)
            throw std::runtime_error("Invalid page dimensions");
        if (w % t || h % t) throw std::runtime_error("Mip-zero dimensions must be tile aligned");
        p->width          = int(w);
        p->height         = int(h);
        p->tile           = int(t);
        p->border         = int(b);
        p->payload        = 20 + length;
        const auto& pages = field(v, "pages");
        if (!pages.isArray() || pages.arraySize() > 131072) throw std::runtime_error("Page index exceeds budget");
        std::size_t   index  = 0;
        std::uint64_t offset = 0;
        int           mip    = 0;
        for (;; ++mip) {
            for (int y = 0; y < (h + t - 1) / t; ++y)
                for (int x = 0; x < (w + t - 1) / t; ++x) {
                    if (index >= pages.arraySize()) throw std::runtime_error("Incomplete page index");
                    const auto& page  = pages.at(index++);
                    const auto  bytes = std::uint64_t((t + 2 * b) * (t + 2 * b) * 4);
                    if (integer(page, "mip") != mip || integer(page, "x") != x || integer(page, "y") != y ||
                        integer(page, "offset") != static_cast<std::int64_t>(offset) ||
                        integer(page, "length") != static_cast<std::int64_t>(bytes))
                        throw std::runtime_error("Invalid page range");
                    const auto hash = text(page, "sha256");
                    if (hash.size() != 64 || hash.find_first_not_of("0123456789abcdef") != std::string::npos ||
                        bytes > std::uint64_t(size) - p->payload - offset)
                        throw std::runtime_error("Invalid page payload");
                    p->pages.emplace(std::make_tuple(mip, x, y),
                                     Impl::Page{offset, static_cast<std::size_t>(bytes), hash});
                    offset += bytes;
                }
            if (w == 1 && h == 1) break;
            w = std::max<std::int64_t>(1, w / 2);
            h = std::max<std::int64_t>(1, h / 2);
        }
        if (index != pages.arraySize() || integer(v, "mips") != mip + 1 || offset != std::uint64_t(size) - p->payload)
            throw std::runtime_error("Unexpected package data");
        return Result<std::unique_ptr<TexturePagePackage>>::success(
            std::unique_ptr<TexturePagePackage>(new TexturePagePackage(std::move(p))));
    } catch (const std::exception& ex) {
        return Result<std::unique_ptr<TexturePagePackage>>::failure(error(ex));
    }
}
Result<std::vector<std::uint8_t>> TexturePagePackage::readPage(int mip, int x, int y) {
    try {
        const auto it = impl_->pages.find(std::make_tuple(mip, x, y));
        if (it == impl_->pages.end())
            return Result<std::vector<std::uint8_t>>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "Page outside package"));
        const auto&               p = it->second;
        std::vector<std::uint8_t> bytes(p.bytes);
        std::lock_guard           lock(impl_->readMutex);
        if (!impl_->file->seek(impl_->payload + p.offset) ||
            impl_->file->read(bytes.data(), static_cast<std::int64_t>(bytes.size())) !=
                static_cast<std::int64_t>(bytes.size()))
            return Result<std::vector<std::uint8_t>>::failure(
                Diagnostic::error(DiagnosticCode::Failed, "Page read failed"));
        data::HashFunction::Value digest{};
        data::HashFunction::getHashFunction("sha256")->hash("sha256", reinterpret_cast<const char*>(bytes.data()),
                                                            bytes.size(), digest);
        constexpr char hexDigits[] = "0123456789abcdef";
        std::string    hash(digest.size * 2, '0');
        for (std::size_t i = 0; i < digest.size; ++i) {
            const auto byte = static_cast<unsigned char>(digest.data[i]);
            hash[i * 2]     = hexDigits[byte >> 4];
            hash[i * 2 + 1] = hexDigits[byte & 15];
        }
        if (hash != p.hash)
            return Result<std::vector<std::uint8_t>>::failure(
                Diagnostic::error(DiagnosticCode::HashMismatch, "Page checksum mismatch"));
        return Result<std::vector<std::uint8_t>>::success(std::move(bytes));
    } catch (const std::exception& ex) {
        return Result<std::vector<std::uint8_t>>::failure(error(ex));
    }
}
}  // namespace eve::graphics
