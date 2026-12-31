#pragma once

#include "editing/EditingValueRead.h"

#include <cmath>
#include <limits>
#include <optional>

namespace eve::fluids_editing::detail {

inline std::optional<double> readSolverNumber(const editing::Value* value) {
    if (!value) return std::nullopt;
    auto number = editing::numericValue(*value);
    if (!number || !std::isfinite(number.value()) || std::abs(number.value()) > (std::numeric_limits<float>::max)())
        return std::nullopt;
    return number.value();
}

}  // namespace eve::fluids_editing::detail
