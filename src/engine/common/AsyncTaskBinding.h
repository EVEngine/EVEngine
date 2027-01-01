#pragma once

#include <simplesquirrel/simplesquirrel.hpp>
#include "common/AsyncTask.h"
#include "common/SquirrelBinding.h"
#include "common/SquirrelOwnership.h"

namespace eve::script {
/** @brief Transfer a task or native result to the owner VM with checked GC ownership. */
template <class T>
[[nodiscard]] ssq::Table projectAsyncObject(HSQUIRRELVM vm, Result<T> result) {
    if (!result) return projectStatusResult(vm, result.status());
    auto status = result.status();
    auto object = makeOwnedSquirrelInstance<T>(vm, std::make_unique<T>(std::move(result).takeValue()));
    if (!object) return projectStatusResult(vm, object.status());
    return projectStatusResult(vm, status, std::move(object).takeValue());
}

/** @brief Register a typed single-consumer task on the VM thread. No worker touches the VM. */
template <class T, class Projector = std::nullptr_t>
void exposeAsyncTask(ssq::Table& table, const char* name, Projector project = nullptr) {
    using Task = AsyncTask<T>;
    auto cls   = table.addClass<Task>(name, std::function<Task*()>([]() -> Task* {
                                        throw ssq::RuntimeException("Submit an operation to obtain a task");
                                    }),
                                      true);
    cls.addFunc("isDone", [](Task* self) -> bool { return self->isDone(); });
    cls.addFunc("getStatus", [](Task* self) -> std::string {
        constexpr const char* names[] = {"queued", "running", "ready", "failed", "cancelled", "consumed"};
        return std::string(names[static_cast<unsigned>(self->phase())]);
    });
    const auto vm = table.getHandle();
    cls.addFunc("cancel", [vm](Task* self) -> ssq::Table { return projectResult(vm, self->cancel()); });
    cls.addFunc("takeResult", [vm, project](Task* self) -> ssq::Table {
        if constexpr (std::is_void_v<T>)
            return projectResult(vm, self->takeResult());
        else if constexpr (std::is_same_v<T, std::string>)
            return projectResult(vm, self->takeResult(), [](std::string bytes) { return Value(std::move(bytes)); });
        else if constexpr (!std::is_same_v<Projector, std::nullptr_t>)
            return projectResult(vm, self->takeResult(), project);
        else
            return projectAsyncObject(vm, self->takeResult());
    });
}
}  // namespace eve::script
