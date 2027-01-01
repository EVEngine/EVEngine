#pragma once

#include "common/Result.h"

#include <exception>
#include <string>

namespace eve::agent::detail {

template <class Callback>
auto callbackResult(const char* source, const char* failure, Callback&& callback) -> decltype(callback()) {
    using CallbackResult = decltype(callback());
    try {
        return callback();
    } catch (const std::exception& error) {
        return CallbackResult::failure(Diagnostic::error(DiagnosticCode::CallbackFailure,
                                                         std::string(failure) + ": " + error.what(), {}, {}, source));
    } catch (...) {
        return CallbackResult::failure(Diagnostic::error(DiagnosticCode::CallbackFailure, failure, {}, {}, source));
    }
}

}  // namespace eve::agent::detail
