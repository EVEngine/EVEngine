#pragma once

#include "editing/EditableTarget.h"
#include "editing/EditingProperty.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace eve::editing {

/** @brief Domain-owned metadata for one planned editing command. */
struct EditingCommandDescriptor {
    CommandId   id;
    std::string ownerModule;
    std::string displayName;
    std::string category;
    bool        automationAllowed = true;
    /** @brief Target type names this command may bind (e.g. action-timeline). */
    std::vector<std::string> targetKinds;
    /**
     * @brief Payload shape shared by Inspector forms and MCP inputSchema.
     * @note Empty properties with typeId "emptyObject" means an explicit no-field payload.
     */
    PropertySchema payloadSchema;
    /** @brief Workspace panel capability this command is bound to (panel-before-automation). */
    std::string panelCapability;
    /** @brief Workspace panel context slot (list/preview/inspector/timeline/…). */
    std::string panelContext;
};

/** @brief Side-effect-free planner invoked with the resolved target. */
using EditingCommandPlanner =
    std::function<Result<CommandPlan>(IEditableTarget&, const CommandRequest&)>;

/**
 * @brief Lower-layer registration boundary implemented by an editor or runtime editing host.
 *
 * Domain satellites depend on this interface rather than on EditorSession or
 * EditorCommandService. The host owns execution, transaction history and policy.
 */
class IEditingCommandRegistry {
public:
    static constexpr const char* capabilityName = "IEditingCommandRegistry";

    /** @brief Releases IEditingCommandRegistry resources. */
    virtual ~IEditingCommandRegistry() = default;
    /**
     * @brief Observe the registry's original lifetime on its owner thread.
     * @return Non-owning sentinel, expired before the original registry tears down registrations.
     */
    [[nodiscard]] virtual std::weak_ptr<void> lifetime() const = 0;
    /**
     * @brief Register a new planned command; a duplicate leaves existing ownership unchanged.
     * @param issuedGeneration Optional output for the backend's exact registration generation; written only on success.
     * @ownership The output is caller-owned and borrowed for this call.
     * @lifetime A non-null output must stay valid until this call returns.
     * @thread Owner thread only.
     */
    [[nodiscard]] virtual Result<void> registerPlannedCommand(EditingCommandDescriptor descriptor,
                                                              EditingCommandPlanner    planner,
                                                              std::uint64_t*           issuedGeneration = nullptr) = 0;
    /**
     * @brief Remove a command still registered through this registry.
     * @param expectedGeneration When set, remove only the original registration bearing this generation.
     * @thread Owner thread only.
     * @return Applied if removed, otherwise NoOp.
     */
    [[nodiscard]] virtual Result<void> unregisterPlannedCommand(
        const CommandId& id, const std::string& ownerModule,
        std::optional<std::uint64_t> expectedGeneration = std::nullopt) = 0;
    /**
     * @brief Remove every command registered by one domain module.
     * @param ownerModule Stable owner name used in command descriptors.
     * @return Applied with the number removed, or a structured failure.
     */
    [[nodiscard]] virtual Result<std::size_t> unregisterOwner(const std::string& ownerModule) = 0;
};

/**
 * @brief Own the commands published by one composition adapter through the existing registry.
 * @ownership The registration borrows its original registry and owns cleanup of its successfully added commands.
 * @lifetime Either side may be destroyed first; registry teardown expires the observation before cleanup.
 * @thread Owner thread only.
 */
class PlannedCommandRegistration {
public:
    /** @brief Record the original registry and stable owner without registering a command. */
    PlannedCommandRegistration(IEditingCommandRegistry& registry, std::string ownerModule)
        : registry_(registry), lifetime_(registry.lifetime()), ownerModule_(std::move(ownerModule)) {}

    PlannedCommandRegistration(const PlannedCommandRegistration&)            = delete;
    PlannedCommandRegistration& operator=(const PlannedCommandRegistration&) = delete;

    /** @brief Remove this adapter's committed registrations in reverse order while the registry is live. */
    ~PlannedCommandRegistration() {
        for (auto command = commands_.rbegin(); command != commands_.rend() && !lifetime_.expired(); ++command)
            registry_.unregisterPlannedCommand(command->id, ownerModule_, command->generation)
                .ignore("editing adapter command retirement");
    }

    /**
     * @brief Add one command and keep its exact rollback identity on success.
     * @cost One registry registration and one command ID retained until adapter teardown.
     */
    [[nodiscard]] Result<void> add(EditingCommandDescriptor descriptor, EditingCommandPlanner planner) {
        if (lifetime_.expired())
            return failed<void>(Status::Conflict, RuleId("editor.commands.registry-expired"),
                                "The command registry has expired");
        descriptor.ownerModule = ownerModule_;
        commands_.push_back({descriptor.id, 0});
        try {
            auto registered = registry_.registerPlannedCommand(std::move(descriptor), std::move(planner),
                                                               &commands_.back().generation);
            if (!registered.ok()) commands_.pop_back();
            return registered;
        } catch (...) {
            commands_.pop_back();
            throw;
        }
    }

private:
    IEditingCommandRegistry& registry_;
    std::weak_ptr<void>      lifetime_;
    std::string              ownerModule_;
    struct Registration {
        CommandId     id;
        std::uint64_t generation;
    };
    std::vector<Registration> commands_;
};

}  // namespace eve::editing
