#pragma once

#include "common/Module.h"

#include <memory>

namespace eve::editing {
class PlannedCommandRegistration;
}

namespace eve::biome_editor {

/**
 * @brief Composition adapter that contributes biome editing commands and automation targets.
 *
 * @ownership The automation factory is owned by this module. Registered commands are owned by the
 *            borrowed editing host and unregistered on destruction.
 * @threadaffinity Owner/composition thread only.
 * @reentrancy Do not construct or destroy while a command planner is running.
 */
class EVENGINE_API_EDITORS BiomeEditorModule final : public Module {
public:
    Module_REG(BiomeEditorModule);
    /** @brief Biome editor module. */
    BiomeEditorModule();
    /** @brief Biome editor module. */
    ~BiomeEditorModule() override;

private:
    class TargetFactory;
    std::unique_ptr<TargetFactory> factory_;
    std::unique_ptr<editing::PlannedCommandRegistration> commands_;
};

}  // namespace eve::biome_editor
