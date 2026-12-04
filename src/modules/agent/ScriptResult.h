#pragma once

#include "common/SquirrelBinding.h"

namespace eve::agent::detail {

inline ssq::Table projectScriptValue(HSQUIRRELVM vm, const Result<Value>& result) {
    if (!result) return script::projectStatusResult(vm, result.status());
    const auto top    = sq_gettop(vm);
    auto       pushed = script::pushValue(vm, result.value());
    if (!pushed) {
        sq_settop(vm, top);
        return script::projectStatusResult(vm, pushed.status());
    }

    ssq::Object payload(vm);
    sq_getstackobj(vm, -1, &payload.getRaw());
    sq_addref(vm, &payload.getRaw());
    sq_settop(vm, top);
    return script::projectStatusResult(vm, result.status(), std::move(payload));
}

}  // namespace eve::agent::detail
