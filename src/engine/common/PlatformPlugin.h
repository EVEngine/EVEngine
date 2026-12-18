#pragma once

#include "common/Result.h"
#include "common/RuntimeHandle.h"
#include "common/Value.h"

#include <memory>

namespace eve {
class Runtime;

/** @brief Process-local identity of one attached VM; never serialize or reuse after detach. */
struct PlatformPluginVmTag;
using PlatformPluginVm = RuntimeHandle<PlatformPluginVmTag>;

/** @brief Startup policy passed explicitly by the host; acceptance forbids external writes/restarts. */
enum class PlatformPluginLaunch { Game, Acceptance };
/** @brief An unavailable service is distinct from a broken plugin or invalid configuration. */
enum class PlatformPluginStartup { Ready, Unavailable, RestartRequested };

/** @brief Consumer-owned lifecycle contract for a process-resident native platform integration.
 * @ownership The host exclusively owns the session returned by the C factory; the library stays resident.
 * @lifetime start precedes any VM attachment; all attachments detach before shutdown and destruction.
 * @thread Main/composition thread only, including pump; implementations invoke no script from SDK callbacks.
 * @reentrancy Host lifecycle operations cannot be re-entered. Queue SDK completions for a later script phase.
 * @note Registration and session creation must not initialize SDKs; only start may perform external startup.
 * This is an experimental, exact-SDK C++ contract, not a cross-version binary ABI.
 */
class IPlatformPluginSession {
public:
    /** @brief Releases local resources only; never submit network or persistence work in destruction. */
    virtual ~IPlatformPluginSession() = default;
    /** @brief Start once, copying any configuration needed after return.
     * @param configuration Validated owning configuration, borrowed for this call only.
     * @param launch Explicit game/acceptance policy; acceptance never restarts a client or writes remote state.
     * @return Ready, an explicitly unavailable external service (with diagnostics), a restart request, or failure.
     * @cost One platform SDK initialization per process session; no implicit retry in queries or pump.
     */
    [[nodiscard]] virtual Result<PlatformPluginStartup> start(const Value&         configuration,
                                                              PlatformPluginLaunch launch) = 0;
    /** @brief Attach one initialized Runtime; create generation-checked proxies if needed.
     * @param runtime Borrowed only for this call; do not retain its address or an unowned VM pointer.
     * @param epoch Host-owned identity, valid until detach; callbacks must check its validity before dispatch.
     * @return Success or failure; detach is also called on a failed attachment to release partial roots.
     */
    [[nodiscard]] virtual Result<void> attach(Runtime& runtime, PlatformPluginVm epoch) = 0;
    /** @brief Pump SDK callbacks once per host frame, including paused gameplay.
     * @return Success or a fatal service failure; do not silently drop failures or re-enter pump.
     * @note No per-frame module/capability/string-key discovery; inputs/services are resolved during startup.
     */
    [[nodiscard]] virtual Result<void> pump() = 0;
    /** @brief Stop accepting new work; called before game quit hooks or emergency teardown.
     * @return Success or a diagnostic; repeated calls must be harmless.
     */
    [[nodiscard]] virtual Result<void> beginStop() = 0;
    /** @brief Revoke callbacks/proxies for one epoch before its Runtime is destroyed.
     * @param epoch Previously attached identity; late completions must never call its script closures.
     * @return Success or a diagnostic; safe after a failed attach and while stopping.
     * @note All VM roots must be released even when another cleanup step reports failure.
     */
    [[nodiscard]] virtual Result<void> detach(PlatformPluginVm epoch) = 0;
    /** @brief Release the platform SDK after all VM epochs have detached.
     * @return Success or a diagnostic; pending remote writes are not implicitly committed.
     */
    [[nodiscard]] virtual Result<void> shutdown() = 0;
};

/** @brief C symbol `eve_platform_plugin_v1` transfers one session; the host immediately adopts ownership.
 * @ownership C ABI boundary only: returns an owned non-null object with a virtual destructor.
 * @lifetime The host destroys the object after shutdown; its code image remains resident for the process.
 * @thread Main thread; factory registers no new modules and initializes no external SDK.
 */
using PlatformPluginFactory = IPlatformPluginSession* (*)();
}  // namespace eve
