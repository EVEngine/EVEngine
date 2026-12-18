#pragma once

#include "common/Utf8Validation.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>

namespace eve::animation::detail {
class AnimationBinaryReader {
public:
    explicit AnimationBinaryReader(std::span<const std::byte> input) : data(input) {}
    void skip(std::size_t count) {
        require(count);
        offset += count;
    }
    std::uint32_t integer() {
        require(4);
        std::uint32_t value = 0;
        if constexpr (std::endian::native == std::endian::little) {
            std::memcpy(&value, data.data() + offset, 4);
            offset += 4;
        } else {
            for (int i = 0; i < 4; ++i) value |= std::to_integer<std::uint32_t>(data[offset++]) << (i * 8);
        }
        return value;
    }
    float number() {
        const float value = std::bit_cast<float>(integer());
        if (!std::isfinite(value)) throw std::runtime_error("nonfinite track value");
        return value;
    }
    std::string string() {
        const auto length = integer();
        if (length == 0 || length > 4096) throw std::runtime_error("invalid track name length");
        require(length);
        std::string value(reinterpret_cast<const char*>(data.data() + offset), length);
        offset += length;
        if (!eve::isValidUtf8(value, eve::Utf8NullPolicy::Reject)) throw std::runtime_error("invalid UTF-8 name");
        return value;
    }
    void require(std::size_t count) const {
        if (count > data.size() - offset) throw std::runtime_error("truncated animation tracks");
    }
    bool finished() const { return offset == data.size(); }

private:
    std::span<const std::byte> data;
    std::size_t                offset = 0;
};
}  // namespace eve::animation::detail
