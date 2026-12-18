#pragma once

#include "common/PlatformPlugin.h"
#include "common/Subscription.h"
#include "common/Time.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace eve::steam {
/** @brief Validated process configuration; main-thread-only, owns no credentials. */
struct Configuration {
    std::uint32_t appId       = 0;
    bool          development = true;
    bool          restart     = false;
};
/** @brief Validate an owning versioned config before any SDK side effect; does not retain input. */
[[nodiscard]] Result<Configuration> decodeConfiguration(const Value& input);
/** @brief Stable Steam diagnostic with a machine-readable reason; owns all text. */
[[nodiscard]] Diagnostic diagnostic(DiagnosticCode code, std::string reason, std::string message);
/** @brief An SDK-local validated write. Absolute setters only; no implicit retry. */
struct Write {
    enum class Kind { Achievement, Integer, Float } kind;
    std::string  name;
    std::int32_t integer  = 0;
    float        floating = 0;
};
/** @brief SDK callback data copied during pump; contains no VM references. */
struct Signals {
    enum class Stored { Success, InvalidParameter, Failed };
    std::optional<Stored> stored;
    std::optional<bool>   overlay;
    bool                  disconnected     = false;
    std::uint64_t         overlayCoalesced = 0;
};
/** @brief Plugin-private backend seam, owned exclusively by Core; all methods main-thread-only.
 * @lifetime No script callbacks or borrowed VM state may enter this interface.
 * @note Platform I/O is non-deterministic; replay must record results rather than invoke this interface.
 */
class Backend {
public:
    /** @brief Release local resources; no implicit remote commit. */
    virtual ~Backend() = default;
    /** @brief Initialize once; acceptance must return Unavailable without SDK initialization or restart.
     * @cost One SDK startup per process session.
     */
    [[nodiscard]] virtual Result<PlatformPluginStartup> start(Configuration config, PlatformPluginLaunch launch) = 0;
    /** @brief Copy callbacks once per frame; never invoke script here. */
    [[nodiscard]] virtual Signals pump() = 0;
    /** @brief Read local identity, with SteamID represented as a decimal string.
     * @cost Copies a small snapshot per explicit query.
     */
    [[nodiscard]] virtual Result<Value> user() = 0;
    /** @brief Read the SDK's synchronized achievement cache; failure is explicit.
     * @cost Reads one named cached achievement per query.
     */
    [[nodiscard]] virtual Result<Value> achievement(const std::string& name) = 0;
    /** @brief Validate against the SDK cache before a batch mutates it. */
    [[nodiscard]] virtual Result<void> validate(const Write& write) = 0;
    /** @brief Apply one previously validated absolute value to the local SDK cache. */
    [[nodiscard]] virtual Result<void> apply(const Write& write) = 0;
    /** @brief Submit one immutable batch; success means accepted locally, not remotely confirmed.
     * @cost One remote stats submission per batch; final acknowledgement arrives in pump.
     */
    [[nodiscard]] virtual Result<void> store() = 0;
    /** @brief Request a named Steam overlay page; does not prove it displayed. */
    [[nodiscard]] virtual Result<void> openOverlay(const std::string& page) = 0;
    /** @brief Unregister callbacks and close the SDK; no StoreStats is performed. */
    virtual void shutdown() noexcept = 0;
};
/** @brief Create the official SDK adapter without initializing the SDK.
 * @cost Allocates one adapter per process session.
 */
[[nodiscard]] std::unique_ptr<Backend> makeSdkBackend();
struct OperationTag;
using Operation = RuntimeHandle<OperationTag>;
/** @brief Typed operation status; projected as a snapshot, never an operation identity. */
enum class Phase { Queued, Submitted, Succeeded, Failed, Cancelled, OutcomeUnknown };
/** @brief Static phase spelling, valid for process lifetime; no SDK work. */
[[nodiscard]] std::string_view phaseName(Phase phase) noexcept;
/** @brief Owning operation report; terminalStatus distinguishes remote acknowledgement from failure/cancellation.
 * @note Empty terminalStatus means pending. A successful terminal confirms one SDK batch, not per-device visibility.
 */
struct OperationSnapshot {
    Phase                 phase;
    std::uint64_t         batch;
    std::string           reason;
    bool                  remoteEffectMayOccur;
    std::optional<Status> terminalStatus;
};
/** @brief Session-owned Steam state; inject monotonic time, never simulation time.
 * @ownership Owns backend, operation slots and callback roots. Proxies hold only weak references and VM epochs.
 * @thread Main thread; SDK callbacks copy data, then pump dispatches outside the SDK callback phase.
 * @reentrancy Listener mutations are safe; lifecycle/pump reentry is rejected.
 */
class Core {
public:
    using Now = std::function<MonotonicTimestamp()>;
    /** @brief Adopt backend and clock; construction has no SDK side effects.
     * @throws std::invalid_argument If backend or clock is empty; both must outlive every call through their owned
     * values.
     */
    Core(std::unique_ptr<Backend> backend, Now now);
    /** @brief Emergency local release; does not commit stats. */
    ~Core();
    Core(const Core&)            = delete;
    Core& operator=(const Core&) = delete;
    /** @brief Validate/start once before any VM exists.
     * @cost One SDK initialization per session; unavailable is observable.
     */
    [[nodiscard]] Result<PlatformPluginStartup> start(const Value& config, PlatformPluginLaunch launch);
    /** @brief Admit one host-owned VM epoch, without retaining Runtime or VM pointers. */
    [[nodiscard]] Result<void> attach(PlatformPluginVm epoch);
    /** @brief Invalidate one epoch, release its operations and clear every retained callback before VM destruction. */
    [[nodiscard]] Result<void> detach(PlatformPluginVm epoch);
    /** @brief Pump SDK then dispatch one coalesced overlay notification and one stats batch per tick. */
    [[nodiscard]] Result<void> pump();
    /** @brief Reject new writes before game quit hooks; queries and completion reads remain available. */
    [[nodiscard]] Result<void> beginStop();
    /** @brief Require all epochs detached, unregister callbacks, shut down without remote writes. */
    [[nodiscard]] Result<void> shutdown();
    /** @brief Validate an epoch for a proxy; never initializes an SDK. */
    [[nodiscard]] Result<void> check(PlatformPluginVm epoch) const;
    /** @brief Local owning status report; never retries initialization.
     * @cost Copies one bounded local snapshot per query.
     */
    [[nodiscard]] Value state() const;
    /** @brief Owning cached identity for a live epoch.
     * @cost Copies one small identity snapshot per query.
     */
    [[nodiscard]] Result<Value> user(PlatformPluginVm epoch);
    /** @brief Read synchronized achievement state without network refresh.
     * @cost One named SDK cache read per query.
     */
    [[nodiscard]] Result<Value> achievement(PlatformPluginVm epoch, const std::string& name);
    /** @brief Queue a validated absolute write; caller must release its terminal operation.
     * @cost Bounded admission and one cache validation per request; batches amortize remote submission.
     */
    [[nodiscard]] Result<Operation> enqueue(PlatformPluginVm epoch, Write write);
    /** @brief Repeatable local status lookup; no additional submission.
     * @cost Copies a small receipt per explicit query.
     */
    [[nodiscard]] Result<OperationSnapshot> operationStatus(PlatformPluginVm epoch, Operation operation) const;
    /** @brief Cancel local observation; a submitted remote effect cannot be undone. */
    [[nodiscard]] Result<void> cancel(PlatformPluginVm epoch, Operation operation);
    /** @brief Release a terminal slot; queued/submitted operations must first be cancelled. */
    [[nodiscard]] Result<void> release(PlatformPluginVm epoch, Operation operation);
    /** @brief Submit an overlay-open request; restricted to documented page names. */
    [[nodiscard]] Result<void> openOverlay(PlatformPluginVm epoch, const std::string& page);
    /** @brief Register an epoch-owned listener; token disposal or detach releases its callable roots.
     * @ownership Owns a copy of listener until cancellation/detach. Returned token never prolongs VM roots after
     * detach.
     * @cost One bounded observer registration per subscription, at most 128 across the session.
     */
    [[nodiscard]] Result<Subscription> subscribeOverlay(PlatformPluginVm epoch, std::function<void(bool)> listener);

private:
    struct State;
    std::unique_ptr<State> state_;
};
}  // namespace eve::steam
