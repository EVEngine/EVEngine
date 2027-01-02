#pragma once

#include "asset/Evpack.h"

namespace eve::asset::detail {

inline constexpr std::size_t kHeaderSize = 128;

struct EvpackHeaderPlan {
    PersistentId                 packageId;
    PersistentId                 buildId;
    std::uint64_t                tocOffset       = 0;
    std::uint64_t                tocSize         = 0;
    std::uint64_t                manifestOffset  = 0;
    std::uint64_t                manifestSize    = 0;
    std::uint64_t                signatureOffset = 0;
    std::uint64_t                signatureSize   = 0;
    std::uint64_t                metadataEnd     = 0;
    std::array<std::uint8_t, 32> metadataHash{};
};

// Validates the fixed header and every extent needed for a metadata range request.
[[nodiscard]] Result<EvpackHeaderPlan> planEvpackHeader(std::span<const std::uint8_t> bytes, std::uint64_t packageSize,
                                                        const EvpackLimits& limits);

}  // namespace eve::asset::detail
