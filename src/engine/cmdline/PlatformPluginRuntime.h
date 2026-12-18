#pragma once

#include "cmdline/PluginProject.h"
#include "common/PlatformPlugin.h"

#include <memory>
#include <vector>

namespace eve::cmd::plugin {
/** @brief One already-registered, exclusively owned session supplied by a composition root. */
struct PlatformPluginParticipant {
    std::string                             id;
    Value                                   configuration;
    RuntimePlugin::Availability             availability = RuntimePlugin::Availability::Required;
    std::unique_ptr<IPlatformPluginSession> session;
};

/** @brief Main-thread process-session coordinator, independent of native image loading.
 * @ownership Exclusively owns all participant sessions; retains no Runtime or VM pointers.
 * @lifetime VM attachments must detach before their Runtime dies; shutdown follows all detach operations.
 * @thread Main/composition thread only. Nested start/pump/attach/shutdown is rejected.
 */
class EVENGINE_API_FOUNDATION PlatformPluginRuntime {
public:
    /** @brief Stop and release local resources on exceptional exit; diagnostics remain the host's responsibility. */
    ~PlatformPluginRuntime();
    PlatformPluginRuntime(const PlatformPluginRuntime&)            = delete;
    PlatformPluginRuntime& operator=(const PlatformPluginRuntime&) = delete;
    PlatformPluginRuntime(PlatformPluginRuntime&&)                 = delete;
    PlatformPluginRuntime& operator=(PlatformPluginRuntime&&)      = delete;

    /** @brief Start an ordered set of exclusive sessions; rolls back started participants in reverse order.
     * @param participants Owning session/configuration values, consumed on entry.
     * @param launch Explicit platform launch policy.
     * @return Coordinator, or an initialization failure with cleanup diagnostics; only one nonempty owner may run.
     * @cost One SDK initialization per selected session; call once before graphics startup.
     */
    [[nodiscard]] static Result<std::unique_ptr<PlatformPluginRuntime>> start(
        std::vector<PlatformPluginParticipant> participants, PlatformPluginLaunch launch);
    /** @brief Attach an initialized VM without retaining its address.
     * @param runtime Borrowed for this call; host guarantees detach before destruction.
     * @return Generation-qualified attachment identity or failure after partial-attachment cleanup.
     * @cost One binding operation per session, once per VM attachment; maximum 16 live attachments.
     */
    [[nodiscard]] Result<PlatformPluginVm> attach(Runtime& runtime);
    /** @brief Detach all sessions in reverse order and invalidate this identity even when cleanup fails.
     * @param epoch Owning host's attachment identity; stale/foreign epochs are rejected.
     * @return Success or aggregated cleanup diagnostics.
     */
    [[nodiscard]] Result<void> detach(PlatformPluginVm epoch);
    /** @brief Pump ready sessions exactly once per host tick, even when gameplay is paused.
     * @return Success or failure; nested calls and pumping a stopped runtime are rejected.
     */
    [[nodiscard]] Result<void> pump();
    /** @brief Stop accepting new work before quit hooks; repeated calls are no-ops.
     * @return Success or all participant stop diagnostics; subsequent cleanup remains possible.
     */
    [[nodiscard]] Result<void> beginStop();
    /** @brief Shut down started sessions after all attachments have detached.
     * @return Success or cleanup diagnostics; refuses a live VM attachment instead of invalidating it silently.
     */
    [[nodiscard]] Result<void> shutdown();
    /** @brief Whether startup requested a client-controlled relaunch; no VM or graphics should be created. */
    [[nodiscard]] bool isRestartRequested() const;
    /** @brief Whether a process session is active or cleanup requires restart; no SDK calls are made. */
    [[nodiscard]] static bool hasActiveProcessSession();
    /** @brief Owning state/diagnostic snapshot; never calls an SDK or implicitly retries startup.
     * @return Versioned local runtime report.
     * @cost Copies a bounded participant list once per explicit diagnostic query, not per frame.
     */
    [[nodiscard]] Value snapshot() const;

private:
    struct State;
    explicit PlatformPluginRuntime(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
};

/** @brief Register verified native packages, then start their optional lifecycle sessions.
 * @param plan Owning verified package plan, borrowed for registration/startup only.
 * @param launch Explicit game or package-acceptance policy.
 * @return Owning session coordinator; registration-only plugins need no lifecycle factory.
 * @thread Main/composition thread; invokes native code only after the caller verified its plan and host SDK.
 * @cost Maps each selected image once and starts each platform SDK once per game process.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<std::unique_ptr<PlatformPluginRuntime>> startProjectPlugins(
    const RuntimePluginPlan& plan, PlatformPluginLaunch launch);
}  // namespace eve::cmd::plugin
