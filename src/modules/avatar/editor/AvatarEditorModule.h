#pragma once
#include "common/Export.h"

#include "common/Module.h"

#include <memory>

namespace eve::editing {
class PlannedCommandRegistration;
}

namespace eve::avatar_editor {

/** @brief Composition adapter that contributes avatar editing commands and automation targets. */
class EVENGINE_API_EDITORS AvatarEditorModule final : public Module {
public:
    Module_REG(AvatarEditorModule);
    /** @brief Avatar editor module. */
    AvatarEditorModule();
    /** @brief Avatar editor module. */
    ~AvatarEditorModule() override;

private:
    class TargetFactory;
    std::unique_ptr<TargetFactory> factory_;
    std::unique_ptr<editing::PlannedCommandRegistration> commands_;
};

}  // namespace eve::avatar_editor
