#pragma once
#include "common/Export.h"


#include "editing/EditingCommandRegistry.h"
#include "editor/EditorCommandService.h"
#include "editor/EditorTarget.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace eve::editor {

class EditorSession;
class IEditorTransactionBackend;

/**
 * @brief Coordinates editable targets, per-target histories and domain commands.
 *
 * The coordinator knows no concrete domain target. Domain satellites register
 * planners through IEditingCommandRegistry; targets remain borrowed.
 * @thread Owner-thread only.
 */
class EVENGINE_API_ORCHESTRATION EditorTargetCoordinator final : public eve::editing::IEditingCommandRegistry {
public:
    /** @brief Editor target coordinator. */
    explicit EditorTargetCoordinator(EditorCommandService& commands);
    /** @brief Editor target coordinator. */
    ~EditorTargetCoordinator();

    EditorTargetCoordinator(const EditorTargetCoordinator&)            = delete;
    EditorTargetCoordinator& operator=(const EditorTargetCoordinator&) = delete;

    /**
     * @brief Registers a planned command and optionally returns its exact service generation.
     * @ownership A non-null issuedGeneration output is borrowed from the caller.
     * @lifetime The output must stay valid for the call and is written only on success.
     * @thread Owner thread only.
     */
    [[nodiscard]] eve::editing::Result<void> registerPlannedCommand(eve::editing::EditingCommandDescriptor descriptor,
                                                                    eve::editing::EditingCommandPlanner    planner,
                                                                    std::uint64_t* issuedGeneration = nullptr) override;
    /** @brief Removes an exact planner registration made through this coordinator. */
    [[nodiscard]] eve::editing::Result<void> unregisterPlannedCommand(
        const eve::editing::CommandId& id, const std::string& ownerModule,
        std::optional<std::uint64_t> expectedGeneration = std::nullopt) override;
    /** @brief Unregisters owner. */
    [[nodiscard]] eve::editing::Result<std::size_t> unregisterOwner(
        const std::string& ownerModule) override;
    /** @brief Registers target. */
    [[nodiscard]] Result<void> registerTarget(IEditableTarget& target);
    /** @brief Register a borrowed target and its existing history, rejecting conflicting registrations.
     * @ownership Both arguments must outlive registration; unregister before either is destroyed.
     * @thread Owner thread only; no callbacks. Existing history is preserved.
     */
    [[nodiscard]] Result<void> registerSharedHistoryTarget(IEditableTarget& target, IEditorTransactionBackend& backend);
    /** @brief Remove only this exact borrowed target/backend registration; absent or replaced entries are NoOp.
     * @thread Owner thread only. Call before destroying either borrowed object.
     */
    [[nodiscard]] Result<void> unregisterSharedHistoryTarget(IEditableTarget&           target,
                                                             IEditorTransactionBackend& backend);
    /** @brief Weak owner-thread lifetime sentinel; expires before coordinator teardown. */
    [[nodiscard]] std::weak_ptr<void> lifetime() const override;
    /** @brief Unbind sessions and remove a borrowed target registration.
     * @return Rollback failure retains the registration, generation and failing session binding.
     * @remarks Sessions already unbound before a later failure stay unbound; this is not a cross-session transaction.
     * @lifetime The caller must retain the target and retry successfully before destroying it.
     * @thread Owner-thread only; pending command rollback may invoke native command code.
     */
    [[nodiscard]] Result<void> unregisterTarget(const TargetId& target);
    /** @brief Bind a registered target after releasing the session's previous binding.
     * @return Rollback failure leaves the previous session binding intact.
     */
    [[nodiscard]] Result<void> bind(EditorSession& session, const TargetId& target);
    /** @brief Inspect. */
    [[nodiscard]] Result<EditorValue> inspect(const TargetId& target) const;
    /** @brief Undo. */
    [[nodiscard]] Result<TransactionReceipt> undo(const TargetId& target);
    /** @brief Redo. */
    [[nodiscard]] Result<TransactionReceipt> redo(const TargetId& target);

    /** @brief Discovery metadata for one registered editable target. */
    struct TargetSummary {
        std::string   id;
        std::string   type;  // IEditableTarget::describe().type, when the target reports one
        std::uint64_t revision   = 0;
        std::uint64_t generation = 0;
    };

    /**
     * @brief Enumerate every registered target, ordered by id.
     *
     * Discovery exists because a project can register targets the automation
     * host never created (a script binds its own tile layer, height map or voxel
     * world), and `inspect`/`execute` require the id up front.
     * @return One summary per registered target; never null entries.
     * @thread Owner-thread only.
     */
    [[nodiscard]] std::vector<TargetSummary> targets() const;

private:
    friend class EditorSession;
    void detach(EditorSession& session) noexcept;

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace eve::editor
