#include "b64.h"
#include "Exception.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <memory>

namespace eve {
namespace {

constexpr char   alphabet[]    = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
constexpr size_t maxBufferSize = static_cast<size_t>(std::numeric_limits<std::ptrdiff_t>::max());

void validateInput(const char* source, size_t size) {
    if ((!source && size != 0) || size > maxBufferSize)
        throw eve::Exception("Base64 input exceeds the supported buffer range.");
}

std::unique_ptr<char[]> allocateBuffer(size_t size) {
    try {
        return std::unique_ptr<char[]>(new char[size]);
    } catch (const std::bad_alloc&) {
        throw eve::Exception("Out of memory.");
    }
}

int sextet(unsigned char value) {
    if (value >= 'A' && value <= 'Z') return value - 'A';
    if (value >= 'a' && value <= 'z') return value - 'a' + 26;
    if (value >= '0' && value <= '9') return value - '0' + 52;
    if (value == '+') return 62;
    if (value == '/') return 63;
    return -1;
}

}  // namespace

char* b64_encode(const char* src, size_t srclen, size_t linelen, size_t& dstlen) {
    validateInput(src, srclen);
    const size_t blocks = srclen / 3 + (srclen % 3 != 0 ? 1 : 0);
    if (blocks > maxBufferSize / 4) throw eve::Exception("Base64 output exceeds the supported buffer range.");
    const size_t paddedSize = blocks * 4;
    // The encoder has always wrapped at complete four-character groups.
    const size_t blocksPerLine = linelen == 0 ? 0 : std::max<size_t>(1, linelen / 4);
    const size_t newlines      = blocksPerLine == 0 ? 0 : blocks / blocksPerLine;
    if (paddedSize >= maxBufferSize || newlines > maxBufferSize - paddedSize - 1)
        throw eve::Exception("Base64 output exceeds the supported buffer range.");
    const size_t outputSize = paddedSize + newlines;
    if (outputSize == 0) {
        dstlen = 0;
        return nullptr;
    }
    auto   output     = allocateBuffer(outputSize + 1);
    size_t sourcePos  = 0;
    size_t outputPos  = 0;
    size_t lineBlocks = 0;
    while (sourcePos < srclen) {
        const size_t count = std::min<size_t>(3, srclen - sourcePos);
        const auto   a     = static_cast<unsigned char>(src[sourcePos]);
        const auto   b     = count > 1 ? static_cast<unsigned char>(src[sourcePos + 1]) : 0;
        const auto   c     = count > 2 ? static_cast<unsigned char>(src[sourcePos + 2]) : 0;
        sourcePos += count;
        output[outputPos++] = alphabet[a >> 2];
        output[outputPos++] = alphabet[((a & 3) << 4) | (b >> 4)];
        output[outputPos++] = count > 1 ? alphabet[((b & 15) << 2) | (c >> 6)] : '=';
        output[outputPos++] = count > 2 ? alphabet[c & 63] : '=';
        if (blocksPerLine != 0 && ++lineBlocks == blocksPerLine) {
            output[outputPos++] = '\n';
            lineBlocks          = 0;
        }
    }
    output[outputPos] = '\0';
    dstlen            = outputPos;
    return output.release();
}

char* b64_decode(const char* src, size_t srclen, size_t& size) {
    validateInput(src, srclen);
    // Non-alphabet bytes can only reduce the number of complete or partial groups.
    const size_t remainder   = srclen % 4;
    const size_t capacity    = (srclen / 4) * 3 + (remainder > 1 ? remainder - 1 : 0);
    auto         output      = allocateBuffer(capacity);
    size_t       written     = 0;
    unsigned     accumulator = 0;
    unsigned     digits      = 0;
    for (size_t index = 0; index < srclen; ++index) {
        const int value = sextet(static_cast<unsigned char>(src[index]));
        // Preserve the legacy tolerant decoder, including padding and whitespace.
        if (value < 0) continue;
        accumulator = (accumulator << 6) | static_cast<unsigned>(value);
        if (++digits == 4) {
            output[written++] = static_cast<char>(accumulator >> 16);
            output[written++] = static_cast<char>(accumulator >> 8);
            output[written++] = static_cast<char>(accumulator);
            accumulator       = 0;
            digits            = 0;
        }
    }
    if (digits >= 2) output[written++] = static_cast<char>(accumulator >> (digits == 2 ? 4 : 10));
    if (digits == 3) output[written++] = static_cast<char>(accumulator >> 2);
    size = written;
    return output.release();
}

}  // namespace eve
