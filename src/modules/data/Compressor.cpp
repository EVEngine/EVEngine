#include "Compressor.h"
#include "common/config.h"
#include "common/Exception.h"

#include "lz4/lz4.h"
#include "lz4/lz4hc.h"

#include <zlib.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

namespace eve
{
namespace data
{
namespace {
std::unique_ptr<char[]> allocateBytes(size_t size) {
    try {
        return std::unique_ptr<char[]>(new char[size]);
    } catch (const std::bad_alloc&) {
        throw eve::Exception("Out of memory.");
    }
}
}  // namespace

class LZ4Compressor : public Compressor
{
public:

	char *compress(std::string format, const char *data, size_t dataSize, int level, size_t &compressedSize) override
	{
		if (format != "lz4")
			throw eve::Exception("Invalid format (expecting LZ4)");

                if ((!data && dataSize != 0) || dataSize > LZ4_MAX_INPUT_SIZE)
                    throw eve::Exception("Data is too large for LZ4 compressor.");

                // We use a custom header to store some info with the compressed data.
                const size_t headersize = sizeof(uint32_t);

                int    maxdestsize     = LZ4_compressBound((int)dataSize);
                size_t maxsize         = headersize + (size_t)maxdestsize;
                char*  compressedbytes = nullptr;

                try {
                    compressedbytes = new char[maxsize];
                } catch (std::bad_alloc&) {
                    throw eve::Exception("Out of memory.");
                }

                // The existing four-byte header is always little-endian, with no alignment requirement.
                const auto originalSize = static_cast<uint32_t>(dataSize);
                for (unsigned byte = 0; byte < 4; ++byte)
                    compressedbytes[byte] = static_cast<char>((originalSize >> (byte * 8)) & 0xff);

                // Use LZ4-HC for compression level 9 and higher.
                int csize = 0;
                if (level > 8)
                    csize = LZ4_compress_HC(data, compressedbytes + headersize, (int)dataSize, maxdestsize,
                                            LZ4HC_CLEVEL_DEFAULT);
                else
                    csize = LZ4_compress_default(data, compressedbytes + headersize, (int)dataSize, maxdestsize);

                if (csize <= 0) {
                    delete[] compressedbytes;
                    throw eve::Exception("Could not LZ4-compress data.");
                }

                // We allocated space for the maximum possible amount of data, but the
                // actual compressed size might be much smaller, so we should shrink the
                // data buffer if so.
                if ((double)maxsize / (double)(csize + headersize) >= 1.2) {
                    char* cbytes = new (std::nothrow) char[csize + headersize];
                    if (cbytes) {
                        memcpy(cbytes, compressedbytes, csize + headersize);
                        delete[] compressedbytes;
                        compressedbytes = cbytes;
                    }
                }

                compressedSize = (size_t)csize + headersize;
                return compressedbytes;
        }

        char* decompress(std::string format, const char* data, size_t dataSize, size_t& decompressedSize) override {
            if (format != "lz4") throw eve::Exception("Invalid format (expecting LZ4)");

            constexpr size_t headersize = sizeof(uint32_t);
            if (!data || dataSize <= headersize ||
                dataSize - headersize > static_cast<size_t>(std::numeric_limits<int>::max()))
                throw eve::Exception("Invalid LZ4-compressed data size.");
            uint32_t rawsize = 0;
            for (unsigned byte = 0; byte < 4; ++byte)
                rawsize |= static_cast<uint32_t>(static_cast<unsigned char>(data[byte])) << (byte * 8);
            if (rawsize > static_cast<uint32_t>(LZ4_MAX_INPUT_SIZE))
                throw eve::Exception("LZ4 output size exceeds the supported range.");
            auto      rawbytes = allocateBytes(std::max<size_t>(rawsize, 1));
            const int result   = LZ4_decompress_safe(data + headersize, rawbytes.get(),
                                                     static_cast<int>(dataSize - headersize), static_cast<int>(rawsize));
            if (result < 0 || static_cast<uint32_t>(result) != rawsize)
                throw eve::Exception("Could not decompress LZ4-compressed data.");
            decompressedSize = static_cast<size_t>(result);
            return rawbytes.release();
        }

        bool isSupported(std::string format) const override { return format == "lz4"; }

}; // LZ4Compressor


class zlibCompressor : public Compressor {
    static void validateInput(const char* data, size_t size) {
        if ((!data && size != 0) || size > std::numeric_limits<uInt>::max())
            throw eve::Exception("Input exceeds the zlib buffer range.");
    }

public:
    char* compress(std::string format, const char* data, size_t dataSize, int level, size_t& compressedSize) override {
        if (!isSupported(format)) throw eve::Exception("Invalid compression format.");
        validateInput(data, dataSize);
        const int windowBits = format == "gzip" ? 31 : format == "deflate" ? -15 : 15;
        z_stream  stream{};
        if (deflateInit2(&stream, level < 0 ? Z_DEFAULT_COMPRESSION : std::min(level, 9), Z_DEFLATED, windowBits, 8,
                         Z_DEFAULT_STRATEGY) != Z_OK)
            throw eve::Exception("Could not initialize zlib compressor.");
        struct EndDeflate {
            z_stream& stream;
            ~EndDeflate() { deflateEnd(&stream); }
        } cleanup{stream};
        const uLong bound = deflateBound(&stream, static_cast<uLong>(dataSize));
        if (bound < dataSize || bound > std::numeric_limits<uInt>::max())
            throw eve::Exception("Compressed output exceeds the zlib buffer range.");
        auto output      = allocateBytes(bound);
        stream.next_in   = reinterpret_cast<Bytef*>(const_cast<char*>(data));
        stream.avail_in  = static_cast<uInt>(dataSize);
        stream.next_out  = reinterpret_cast<Bytef*>(output.get());
        stream.avail_out = static_cast<uInt>(bound);
        if (deflate(&stream, Z_FINISH) != Z_STREAM_END) throw eve::Exception("Could not zlib/gzip-compress data.");
        compressedSize = static_cast<size_t>(stream.total_out);
        return output.release();
    }

    char* decompress(std::string format, const char* data, size_t dataSize, size_t& decompressedSize) override {
        if (!isSupported(format)) throw eve::Exception("Invalid compression format.");
        validateInput(data, dataSize);
        constexpr size_t limit = std::numeric_limits<uInt>::max();
        if (decompressedSize > limit) throw eve::Exception("Output exceeds the zlib buffer range.");
        z_stream stream{};
        // Preserve the existing auto-detection of zlib/gzip envelopes.
        if (inflateInit2(&stream, format == "deflate" ? -15 : 47) != Z_OK)
            throw eve::Exception("Could not initialize zlib decompressor.");
        struct EndInflate {
            z_stream& stream;
            ~EndInflate() { inflateEnd(&stream); }
        } cleanup{stream};
        size_t capacity = decompressedSize != 0 ? decompressedSize : std::max<size_t>(dataSize, 256);
        auto   output   = allocateBytes(capacity);
        stream.next_in  = reinterpret_cast<Bytef*>(const_cast<char*>(data));
        stream.avail_in = static_cast<uInt>(dataSize);
        while (true) {
            const size_t written = static_cast<size_t>(stream.total_out);
            stream.next_out      = reinterpret_cast<Bytef*>(output.get() + written);
            stream.avail_out     = static_cast<uInt>(capacity - written);
            const int status     = inflate(&stream, Z_NO_FLUSH);
            if (status == Z_STREAM_END) {
                decompressedSize = static_cast<size_t>(stream.total_out);
                return output.release();
            }
            if ((status != Z_OK && status != Z_BUF_ERROR) || stream.avail_out != 0)
                throw eve::Exception("Could not decompress zlib/gzip-compressed data.");
            if (capacity == limit) throw eve::Exception("Output exceeds the zlib buffer range.");
            const size_t nextCapacity = capacity > limit / 2 ? limit : capacity * 2;
            auto         grown        = allocateBytes(nextCapacity);
            std::memcpy(grown.get(), output.get(), static_cast<size_t>(stream.total_out));
            output   = std::move(grown);
            capacity = nextCapacity;
        }
    }

    bool isSupported(std::string format) const override {
        return format == "zlib" || format == "gzip" || format == "deflate";
    }
};

Compressor *Compressor::getCompressor(std::string format)
{
	static LZ4Compressor lz4compressor;
	static zlibCompressor zlibcompressor;

	Compressor *compressors[] = {&lz4compressor, &zlibcompressor};

	for (Compressor *c : compressors)
	{
		if (c->isSupported(format))
			return c;
	}

	return nullptr;
}

} // data
} // eve
