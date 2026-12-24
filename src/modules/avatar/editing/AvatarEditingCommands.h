#pragma once
#include "common/Export.h"


#include "editing/EditingCommandRegistry.h"

namespace eve::avatar_editing {

/**
 * @brief Register Avatar property and structure commands through the adapter's owning scope.
 * @lifetime The registration retires only the commands it successfully installs.
 * @thread Registry owner thread only.
 * @return Applied or the first registration failure. Destroy the scope to roll back a failed installation.
 */
[[nodiscard]] EVENGINE_API_ORCHESTRATION editing::Result<void> registerEditingCommands(
    editing::PlannedCommandRegistration& registration);

}  // namespace eve::avatar_editing
