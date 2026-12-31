#pragma once

#include "common/ValueRead.h"

#include <cmath>
#include <limits>

namespace eve::growth::detail {

[[nodiscard]] inline Result<int> readExactGrowthInt(const Value& value, const char* path) {
    auto numeric = readNumericDoubleValue(value);
    if (numeric) {
        const double number = numeric.value();
        if (number >= std::numeric_limits<int>::min() && number <= std::numeric_limits<int>::max() &&
            std::trunc(number) == number) {
            return Result<int>::success(static_cast<int>(number));
        }
    }
    return Result<int>::failure(
        Diagnostic::error(DiagnosticCode::InvalidArgument, "expected an integer in native int range", path));
}

}  // namespace eve::growth::detail
