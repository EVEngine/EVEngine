#pragma once

#include "common/Export.h"
#include "common/PlatformPlugin.h"

#include <string>

namespace eve {
/** @brief Manual reloadable images and immutable process-resident project images have distinct policies. */
enum class NativePluginLoad { Load, Reload, Resident };

/** @brief Load/register a native library through the engine's single canonical loader.
 * @param path Library path, copied and canonicalized; registration publishes now or on later VM initialization.
 * @param mode Explicit manual load/reload or immutable project registration.
 * @return Applied/NoOp or a diagnostic. Resident libraries reject reload and require process restart on failure.
 * @ownership Code images and registered module generations remain resident until process exit.
 * @thread Main/composition thread only; registration cannot be nested; invokes native registration code.
 * @cost Maps one library and registers/binds its classes once per load; manual reload copies a unique image.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<void> loadNativePlugin(const std::string& path, NativePluginLoad mode);

/** @brief Test whether a canonical library identity has completed registration.
 * @param path Path borrowed only during this query.
 * @return True only after successful registration; never loads or executes code.
 * @thread Main thread; no callbacks or retained references.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION bool isNativePluginLoaded(const std::string& path);

/** @brief Create a lifecycle session from a successfully registered resident library.
 * @param path Registered library identity, borrowed for this call only.
 * @return Exclusive owning session or a structured missing-entry/ABI failure; never initializes an SDK.
 * @thread Main/composition thread only; invokes the C factory outside any registry lock.
 * @cost One native session allocation per process integration.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<std::unique_ptr<IPlatformPluginSession>> createNativePluginSession(
    const std::string& path);
}  // namespace eve
