#include "editor/EditorPropertyPresenter.h"
#include <algorithm>
#include <atomic>
#include <deque>
#include <exception>
#include <limits>
#include <stdexcept>
#include <unordered_set>
#include "editor/EditorDiskDocumentStore.h"
#include "editor/EditorPresentation.h"
#include "editor/EditorResultProjection.h"
#include "editor/EditorRuntimeManifest.h"
#include "editor/EditorSelection.h"
#include "editor/EditorSession.h"
#include "editor/EditorTargetCoordinator.h"

// EditorPropertyPresenter.cpp
namespace eve::editor {
namespace {

EditorValue selectionValue(const SelectionSnapshot& selection) {
    EditorValue::Array items;
    items.reserve(selection.items.size());
    for (const SelectionItem& item : selection.items) items.emplace_back(item.item.value());
    return EditorValue(std::move(items));
}

Result<PropertyEditIntent> makeIntent(const PropertySchema& schema, const SelectionSnapshot& selection,
                                      const PropertyPath& path, const EditorValue& value, PropertySetMode mode,
                                      bool runtime) {
    auto descriptor = schema.find(path);
    if (!descriptor)
        return eve::editing::failed<PropertyEditIntent>(EditorStatus::NotFound, RuleId("editor.property.not-found"),
                                                        "Property is not present in the schema: " + path.value());
    if (runtime && (!hasPropertyFlag(descriptor->flags, PropertyFlag::Runtime) ||
                    hasPropertyFlag(descriptor->flags, PropertyFlag::EditorOnly)))
        return eve::editing::failed<PropertyEditIntent>(EditorStatus::Rejected,
                                                        RuleId("editor.property.runtime-hidden"),
                                                        "Property is unavailable in runtime editing");
    Result<void> validation = validatePropertyValue(*descriptor, value);
    if (!validation.ok()) return Result<PropertyEditIntent>::failure(validation.status());

    EditorValue::Object payload;
    payload["path"]      = path.value();
    payload["value"]     = value;
    payload["selection"] = selectionValue(selection);
    switch (mode) {
        case PropertySetMode::Absolute: payload["mode"] = "absolute"; break;
        case PropertySetMode::Relative: payload["mode"] = "relative"; break;
        case PropertySetMode::Reset: payload["mode"] = "reset"; break;
    }
    return eve::editing::applied<PropertyEditIntent>(
        PropertyEditIntent{CommandId("editor.property.set"), EditorValue(std::move(payload))});
}

}  // namespace

PropertyPresentation DeveloperPropertyPresenter::present(const PropertySchema&    schema,
                                                         const SelectionSnapshot& selection,
                                                         const IPropertyProvider& provider) const {
    PropertyPresentation presentation;
    presentation.typeId        = schema.typeId;
    presentation.schemaVersion = schema.version;
    presentation.rows.reserve(schema.properties.size());
    for (const PropertyDescriptor& descriptor : schema.properties)
        presentation.rows.push_back({descriptor, provider.read(selection, descriptor.path)});
    return presentation;
}

Result<PropertyEditIntent> DeveloperPropertyPresenter::editIntent(const PropertySchema&    schema,
                                                                  const SelectionSnapshot& selection,
                                                                  const PropertyPath& path, const EditorValue& value,
                                                                  PropertySetMode mode) const {
    return makeIntent(schema, selection, path, value, mode, false);
}

PropertyPresentation RuntimePropertyPresenter::present(const PropertySchema& schema, const SelectionSnapshot& selection,
                                                       const IPropertyProvider& provider,
                                                       const HostProfile&       profile) const {
    PropertyPresentation presentation;
    presentation.typeId        = schema.typeId;
    presentation.schemaVersion = schema.version;
    if (!profile.hasFeatures(HostFeature::RuntimeWorld)) return presentation;
    for (const PropertyDescriptor& descriptor : schema.properties) {
        if (!hasPropertyFlag(descriptor.flags, PropertyFlag::Runtime) ||
            hasPropertyFlag(descriptor.flags, PropertyFlag::EditorOnly))
            continue;
        presentation.rows.push_back({descriptor, provider.read(selection, descriptor.path)});
    }
    return presentation;
}

Result<PropertyEditIntent> RuntimePropertyPresenter::editIntent(const PropertySchema&    schema,
                                                                const SelectionSnapshot& selection,
                                                                const PropertyPath& path, const EditorValue& value,
                                                                const HostProfile& profile,
                                                                PropertySetMode    mode) const {
    if (!profile.hasFeatures(HostFeature::RuntimeWorld))
        return eve::editing::failed<PropertyEditIntent>(EditorStatus::Rejected,
                                                        RuleId("editor.property.runtime-feature-denied"),
                                                        "Host profile does not expose runtime world editing");
    return makeIntent(schema, selection, path, value, mode, true);
}

}  // namespace eve::editor

// EditorRuntimeManifest.cpp
namespace eve::editor {
namespace {

template <class Id>
bool selected(const std::vector<Id>& values, const Id& id) {
    return std::find(values.begin(), values.end(), id) != values.end();
}

Result<RuntimeEditorPackage> manifestError(const char* rule, std::string message) {
    return eve::editing::failed<RuntimeEditorPackage>(EditorStatus::Rejected, RuleId(rule), std::move(message));
}

}  // namespace

Result<RuntimeEditorPackage> RuntimeEditorPublisher::publish(const RuntimeEditorManifest&   manifest,
                                                             const EditorCommandService&    commands,
                                                             const EditorExtensionRegistry& extensions,
                                                             const MemoryAssetDatabase&     assets) const {
    constexpr HostFeature forbidden = HostFeature::SourceAssets | HostFeature::ArbitraryScript |
                                      HostFeature::BuildCook | HostFeature::SourceControl | HostFeature::DebugOverride;
    if ((manifest.features & forbidden) != HostFeature::None)
        return manifestError("editor.runtime.forbidden-feature",
                             "Runtime editor manifest requests a developer-only feature");

    RuntimeEditorPackage package;
    package.profile = HostProfile::runtimeBuilder();
    package.profile.setFeatures(manifest.features);
    package.profile.setMaxPayloadBytes(manifest.maxPayloadBytes);
    for (const CommandId& id : manifest.commands) {
        const CommandDescriptor* descriptor = commands.find(id);
        if (!descriptor)
            return manifestError("editor.runtime.command-not-found",
                                 "Manifest command is not registered: " + id.value());
        if (!descriptor->automationAllowed)
            return manifestError("editor.runtime.command-not-publishable",
                                 "Manifest command is not publishable: " + id.value());
        if (!package.profile.hasFeatures(descriptor->requiredFeatures))
            return manifestError("editor.runtime.command-feature-missing",
                                 "Manifest omits a feature required by command: " + id.value());
        package.profile.allowCommand(id);
        package.commands.push_back(*descriptor);
    }

    HostProfile audienceProfile = HostProfile::runtimeBuilder();
    audienceProfile.setAllowAllCommands(true);
    for (const auto& descriptor : extensions.tools(audienceProfile))
        if (selected(manifest.tools, descriptor.id)) package.tools.push_back(descriptor);
    for (const ToolId& id : manifest.tools)
        if (std::none_of(package.tools.begin(), package.tools.end(), [&](const auto& value) { return value.id == id; }))
            return manifestError("editor.runtime.tool-not-found", "Manifest tool is unavailable: " + id.value());
    for (const auto& descriptor : extensions.palettes(audienceProfile))
        if (selected(manifest.palettes, descriptor.id)) package.palettes.push_back(descriptor);
    for (const StableId& id : manifest.palettes)
        if (std::none_of(package.palettes.begin(), package.palettes.end(),
                         [&](const auto& value) { return value.id == id; }))
            return manifestError("editor.runtime.palette-not-found", "Manifest palette is unavailable: " + id.value());
    for (const auto& descriptor : extensions.rules(audienceProfile))
        if (selected(manifest.rules, descriptor.id)) package.rules.push_back(descriptor);
    for (const RuleId& id : manifest.rules)
        if (std::none_of(package.rules.begin(), package.rules.end(), [&](const auto& value) { return value.id == id; }))
            return manifestError("editor.runtime.rule-not-found", "Manifest rule is unavailable: " + id.value());

    std::deque<AssetGuid> pending(manifest.rootAssets.begin(), manifest.rootAssets.end());
    std::unordered_set<AssetGuid, StrongEditorIdHash<AssetGuid>> visited;
    while (!pending.empty()) {
        AssetGuid current = pending.front();
        pending.pop_front();
        if (!visited.emplace(current).second) continue;
        if (!assets.find(current).ok())
            return manifestError("editor.runtime.asset-not-found", "Manifest asset is unavailable: " + current.value());
        package.assetClosure.push_back(current);
        for (const AssetDependency& dependency : assets.dependencies(current))
            if (dependency.kind != DependencyKind::EditorOnly && dependency.kind != DependencyKind::Source)
                pending.push_back(dependency.to);
    }
    std::sort(package.assetClosure.begin(), package.assetClosure.end());
    return eve::editing::applied<RuntimeEditorPackage>(std::move(package));
}

}  // namespace eve::editor

// EditorSelection.cpp
namespace eve::editor {

Result<SelectionSnapshot> EditorSelectionService::set(std::string channel, std::vector<SelectionItem> items,
                                                      std::optional<SelectionItem> primary) {
    if (channel.empty())
        return eve::editing::failed<SelectionSnapshot>(
            EditorStatus::Rejected, RuleId("editor.selection.channel-required"), "Selection channel is required");
    if (primary && std::find(items.begin(), items.end(), *primary) == items.end())
        return eve::editing::failed<SelectionSnapshot>(EditorStatus::Rejected,
                                                       RuleId("editor.selection.primary-missing"),
                                                       "Primary selection must be included in items");
    SelectionSnapshot value;
    value.channel  = std::move(channel);
    value.items    = std::move(items);
    value.primary  = std::move(primary);
    value.sequence = ++sequence_;
    selections_.insert_or_assign(value.channel, value);
    for (const auto& [owner, listener] : listeners_) {
        (void)owner;
        listener(value);
    }
    return eve::editing::applied<SelectionSnapshot>(std::move(value));
}

Result<SelectionSnapshot> EditorSelectionService::clear(const std::string& channel) { return set(channel, {}); }

SelectionSnapshot EditorSelectionService::snapshot(const std::string& channel) const {
    const auto found = selections_.find(channel);
    if (found != selections_.end()) return found->second;
    SelectionSnapshot empty;
    empty.channel = channel;
    return empty;
}

Result<void> EditorSelectionService::subscribe(std::string owner, Listener listener) {
    if (owner.empty() || !listener)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.selection.invalid-listener"),
                                          "Selection listener owner and callback are required");
    listeners_.insert_or_assign(std::move(owner), std::move(listener));
    return eve::editing::applied<void>();
}

bool EditorSelectionService::unsubscribe(const std::string& owner) { return listeners_.erase(owner) != 0; }

Result<EditorFocusSnapshot> EditorFocusService::focus(std::string channel, StableId surface, StableId item) {
    if (channel.empty() || surface.empty())
        return eve::editing::failed<EditorFocusSnapshot>(EditorStatus::Rejected, RuleId("editor.focus.invalid"),
                                                         "Focus channel and surface are required");
    EditorFocusSnapshot value;
    value.channel  = std::move(channel);
    value.surface  = std::move(surface);
    value.item     = std::move(item);
    value.sequence = ++sequence_;
    focus_.insert_or_assign(value.channel, value);
    return eve::editing::applied<EditorFocusSnapshot>(std::move(value));
}

EditorFocusSnapshot EditorFocusService::snapshot(const std::string& channel) const {
    const auto found = focus_.find(channel);
    if (found != focus_.end()) return found->second;
    EditorFocusSnapshot empty;
    empty.channel = channel;
    return empty;
}

}  // namespace eve::editor

// EditorSession.cpp
namespace eve::editor {

EditorSession::EditorSession() : context_(this) {}

IEditableTarget* EditorContext::target() const {
    return session_ && !detachedTransactions_ ? session_->target() : nullptr;
}

EditorTransactions& EditorContext::transactions() const {
    return detachedTransactions_ ? *detachedTransactions_ : session_->transactions();
}

bool EditorContext::execute(std::unique_ptr<IEditCommand> command) const {
    return session_ && !detachedTransactions_ && session_->execute(std::move(command));
}

Result<void> EditorContext::executeChecked(std::unique_ptr<IEditCommand> command) const {
    if (!session_)
        return eve::editing::failed<void>(EditorStatus::Failed, RuleId("editor.context.missing-session"),
                                          "Editor context has no dispatching session");
    if (detachedTransactions_)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.context.detached-gesture"),
                                          "The cancelled gesture no longer has an editing target");
    return session_->executeChecked(std::move(command));
}

bool EditorSession::execute(std::unique_ptr<IEditCommand> command) { return executeChecked(std::move(command)).ok(); }

Result<void> EditorSession::executeChecked(std::unique_ptr<IEditCommand> command) {
    if (!command)
        return eve::editing::failed<void>(EditorStatus::Rejected, RuleId("editor.command.null"),
                                          "Editor command must not be null");
    Result<void> constrained = constraints_.evaluateChecked(context_, *command);
    if (!constrained.ok()) return constrained;
    auto appended = transactions_.append(std::move(command));
    if (!appended.ok()) return appended;
    return Result<void>::success(eve::Status(EditorStatus::Applied, constrained.diagnostics()));
}

namespace {
// Shared numbering prevents one tool registered in multiple sessions from treating their bindings as identical.
std::uint64_t reserveTargetBindingEpoch() noexcept {
    static std::atomic<std::uint64_t> lastEpoch{0};
    auto                              previous = lastEpoch.load(std::memory_order_relaxed);
    while (previous != std::numeric_limits<std::uint64_t>::max()) {
        if (lastEpoch.compare_exchange_weak(previous, previous + 1, std::memory_order_relaxed)) return previous + 1;
    }
    return 0;
}

Result<TargetId> prepareBindingIdentity(const IEditableTarget& target) {
    try {
        return eve::editing::applied<TargetId>(target.targetId());
    } catch (const std::exception& error) {
        return eve::editing::failed<TargetId>(EditorStatus::Failed, RuleId("editor.target.identity-failed"),
                                              error.what());
    } catch (...) {
        return eve::editing::failed<TargetId>(EditorStatus::Failed, RuleId("editor.target.identity-failed"),
                                              "Target identity lookup failed");
    }
}
}  // namespace

void EditorSession::bindTarget(IEditableTarget& target) {
    auto identity = prepareBindingIdentity(target);
    if (!identity.ok()) throw std::runtime_error("Cannot bind editor target: identity lookup failed");
    auto preparedId = std::move(identity).takeValue();
    auto released   = releaseTargetBinding();
    if (!released.ok()) throw std::runtime_error("Cannot rebind editor target: preview rollback failed");
    target_                = &target;
    boundTargetId_         = std::move(preparedId);
    targetGeneration_      = nextDirectTargetGeneration_++;
    targetLifetime_        = {};
    targetLifetimeTracked_ = false;
}

void EditorSession::bindTarget(IEditableTarget* target) {
    if (target)
        bindTarget(*target);
    else
        clearTarget();
}

Result<void> EditorSession::bindOwnedTarget(std::shared_ptr<IEditableTarget> target) {
    auto identity = target ? prepareBindingIdentity(*target) : eve::editing::applied<TargetId>(TargetId{});
    if (!identity.ok()) return Result<void>::failure(identity.status());
    auto preparedId = std::move(identity).takeValue();
    auto released   = releaseTargetBinding();
    if (!released.ok()) return released;
    if (!target) return eve::editing::applied<void>();
    boundTargetId_    = std::move(preparedId);
    targetGeneration_ = nextDirectTargetGeneration_++;
    targetOwner_      = std::move(target);
    target_           = targetOwner_.get();
    return eve::editing::applied<void>();
}

Result<void> EditorSession::bindTrackedTarget(IEditableTarget& target, std::weak_ptr<void> lifetime,
                                              EditorTargetCoordinator& coordinator, std::uint64_t generation) {
    auto identity = prepareBindingIdentity(target);
    if (!identity.ok()) return Result<void>::failure(identity.status());
    auto preparedId = std::move(identity).takeValue();
    auto released   = releaseTargetBinding();
    if (!released.ok()) return released;
    target_                = &target;
    boundTargetId_         = std::move(preparedId);
    targetLifetime_        = std::move(lifetime);
    targetLifetimeTracked_ = true;
    targetGeneration_      = generation;
    targetCoordinator_     = &coordinator;
    return eve::editing::applied<void>();
}

void EditorSession::releaseTargetGesture() noexcept {
    ++targetBindingSequence_;
    if (capturedPointerId_ >= 0) pendingToolCancel_ = true;
    capturedPointerId_ = -1;
}

Result<void> EditorSession::releaseTargetBinding() {
    const auto epoch = reserveTargetBindingEpoch();
    if (!epoch)
        return eve::editing::failed<void>(EditorStatus::Conflict, RuleId("editor.target.binding-epoch-exhausted"),
                                          "The editor session has exhausted its target binding epochs");
    if (transactions_.isActive()) {
        auto discarded = transactions_.rollbackTransaction();
        if (!discarded.ok()) return discarded;
    }
    releaseTargetGesture();
    transactions_.clear();
    clearRetainedPlans();
    if (targetCoordinator_) targetCoordinator_->detach(*this);
    target_                = nullptr;
    boundTargetId_         = {};
    targetLifetime_        = {};
    targetLifetimeTracked_ = false;
    targetGeneration_      = 0;
    targetCoordinator_     = nullptr;
    targetBindingEpoch_    = epoch;
    targetOwner_.reset();
    return eve::editing::applied<void>();
}

void EditorSession::clearTarget() {
    auto released = releaseTargetBinding();
    if (!released.ok()) throw std::runtime_error("Cannot clear editor target: preview rollback failed");
}

Result<void> EditorSession::invalidateTrackedTarget(EditorTargetCoordinator& coordinator, const TargetId& target,
                                                    std::uint64_t generation) {
    if (targetCoordinator_ != &coordinator || boundTargetId_ != target || targetGeneration_ != generation)
        return eve::editing::noOp();
    return releaseTargetBinding();
}

void EditorSession::coordinatorDestroyed(EditorTargetCoordinator& coordinator) noexcept {
    if (targetCoordinator_ != &coordinator) return;
    releaseTargetGesture();
    try {
        transactions_.clear();
    } catch (...) {
    }
    clearRetainedPlans();
    target_                = nullptr;
    boundTargetId_         = {};
    targetLifetime_        = {};
    targetLifetimeTracked_ = false;
    targetGeneration_      = 0;
    targetCoordinator_     = nullptr;
    targetBindingEpoch_    = reserveTargetBindingEpoch();
}

IEditableTarget* EditorSession::target() const {
    if (!target_) return nullptr;
    if (targetLifetimeTracked_ && targetLifetime_.expired()) return nullptr;
    return target_;
}

Result<EditorValue> EditorSession::executeCommand(const CommandId& id, const EditorValue& payload,
                                                  CommandSource source) {
    if (!commandService_)
        return eve::editing::failed<EditorValue>(EditorStatus::Failed, RuleId("editor.command.missing-service"),
                                                 "Editor session has no command service");

    const CommandDescriptor* descriptor = commandService_->find(id);
    const bool ownsTransaction          = descriptor && descriptor->createsTransaction && !transactions_.isActive();
    if (ownsTransaction) {
        auto begun =
            transactions_.beginTransaction(descriptor->displayName.empty() ? id.value() : descriptor->displayName);
        if (!begun.ok()) return Result<EditorValue>::failure(begun.status());
    }

    CommandContext commandContext;
    commandContext.session = this;
    commandContext.profile = &hostProfile_;
    commandContext.source  = source;
    if (IEditableTarget* currentTarget = target()) {
        commandContext.target         = TargetId(currentTarget->targetId());
        commandContext.targetRevision = currentTarget->revision();
    }

    Result<EditorValue> result = commandService_->execute(id, commandContext, payload);
    if (ownsTransaction) {
        if (result.ok()) {
            auto committed = transactions_.commitTransaction();
            if (!committed.ok()) {
                auto discarded = transactions_.rollbackTransaction();
                if (!discarded.ok()) {
                    std::vector<EditorDiagnostic> diagnostics = committed.diagnostics();
                    appendProjectedDiagnostics(diagnostics, discarded.status());
                    return Result<EditorValue>::failure(eve::Status(EditorStatus::Failed, std::move(diagnostics)));
                }
                return Result<EditorValue>::failure(committed.status());
            }
        } else {
            auto discarded = transactions_.rollbackTransaction();
            if (!discarded.ok()) {
                std::vector<EditorDiagnostic> diagnostics = result.diagnostics();
                appendProjectedDiagnostics(diagnostics, discarded.status());
                return Result<EditorValue>::failure(eve::Status(EditorStatus::Failed, std::move(diagnostics)));
            }
        }
    }
    return result;
}

EditorContextSnapshot EditorSession::contextSnapshot() const {
    EditorContextSnapshot snapshot;
    snapshot.session = sessionId_;
    snapshot.host    = hostProfile_.kind();
    if (IEditableTarget* currentTarget = target()) {
        snapshot.target           = TargetId(currentTarget->targetId());
        snapshot.targetRevision   = currentTarget->revision();
        snapshot.targetGeneration = targetGeneration_;
    }
    return snapshot;
}

Result<CommandPlan> EditorSession::planCommand(const CommandId& id, const EditorValue& payload, CommandSource source,
                                               std::optional<Revision> expectedRevision) const {
    if (!commandService_)
        return eve::editing::failed<CommandPlan>(EditorStatus::Failed, RuleId("editor.command.missing-service"),
                                                 "Editor session has no command service");
    CommandRequest request;
    request.id               = id;
    request.payload          = payload;
    request.source           = source;
    request.context          = contextSnapshot();
    request.expectedRevision = expectedRevision;
    request.dryRun           = true;
    return commandService_->plan(request, hostProfile_);
}

Result<TransactionReceipt> EditorSession::executePlan(const CommandPlan& plan, const EditorValue& payload,
                                                      CommandSource source) {
    if (!commandService_)
        return eve::editing::failed<TransactionReceipt>(EditorStatus::Failed, RuleId("editor.command.missing-service"),
                                                        "Editor session has no command service");
    CommandRequest request;
    request.id      = plan.command;
    request.payload = payload;
    request.source  = source;
    request.context = contextSnapshot();
    if (request.context.target != plan.target || request.context.targetRevision != plan.baseRevision ||
        request.context.targetGeneration != plan.targetGeneration)
        return eve::editing::failed<TransactionReceipt>(EditorStatus::Conflict, RuleId("editor.command.stale-plan"),
                                                        "The live target binding no longer matches this plan");
    request.expectedRevision = plan.baseRevision;
    return commandService_->executePlan(request, plan, hostProfile_);
}

Result<TransactionReceipt> EditorSession::executeCommandReceipt(const CommandId& id, const EditorValue& payload,
                                                                CommandSource source) {
    TransactionReceipt receipt;
    receipt.id = TransactionId((sessionId_.empty() ? std::string("editor.session") : sessionId_.value()) +
                               ".transaction." + std::to_string(++receiptSequence_));
    IEditableTarget* currentTarget = target();
    receipt.beforeRevision         = currentTarget ? currentTarget->revision() : 0;
    Result<EditorValue> command    = executeCommand(id, payload, source);
    currentTarget                  = target();
    receipt.afterRevision          = currentTarget ? currentTarget->revision() : receipt.beforeRevision;
    receipt.diagnostics            = command.diagnostics();
    receipt.state                  = command.ok() ? TransactionState::Committed
                                                  : (command.code() == EditorStatus::Conflict ? TransactionState::Conflicted
                                                                                              : TransactionState::Rejected);
    if (!command.ok()) return Result<TransactionReceipt>::failure(command.status());
    return Result<TransactionReceipt>::success(std::move(receipt), eve::Status(command.code(), command.diagnostics()));
}

std::vector<CommandDescriptor> EditorSession::availableCommands() const {
    return commandService_ ? commandService_->commands(hostProfile_) : std::vector<CommandDescriptor>{};
}

Result<PlanId> EditorSession::retainPlan(const CommandId& id, const EditorValue& payload, CommandSource source,
                                         std::optional<Revision> expectedRevision) {
    Result<CommandPlan> planned = planCommand(id, payload, source, expectedRevision);
    if (!planned.ok()) return Result<PlanId>::failure(planned.status());
    const PlanId planId = planned.value().id;
    retainedPlans_.erase(std::remove_if(retainedPlans_.begin(), retainedPlans_.end(),
                                        [&](const RetainedPlan& retained) { return retained.plan.id == planId; }),
                         retainedPlans_.end());
    retainedPlans_.push_back({std::move(planned.value()), payload});
    return eve::editing::applied<PlanId>(planId);
}

Result<TransactionReceipt> EditorSession::executeRetainedPlan(const PlanId& id, CommandSource source) {
    const auto found = std::find_if(retainedPlans_.begin(), retainedPlans_.end(),
                                    [&](const RetainedPlan& retained) { return retained.plan.id == id; });
    if (found == retainedPlans_.end())
        return eve::editing::failed<TransactionReceipt>(EditorStatus::NotFound, RuleId("editor.command.plan-not-found"),
                                                        "Retained command plan was not found");
    Result<TransactionReceipt> result = executePlan(found->plan, found->payload, source);
    if (result.ok()) retainedPlans_.erase(found);
    return result;
}

Result<void> EditorSession::cancelRetainedPlan(const PlanId& id) {
    const auto found = std::find_if(retainedPlans_.begin(), retainedPlans_.end(),
                                    [&](const RetainedPlan& retained) { return retained.plan.id == id; });
    if (found == retainedPlans_.end())
        return eve::editing::failed<void>(EditorStatus::NotFound, RuleId("editor.command.plan-not-found"),
                                          "Retained command plan was not found");
    retainedPlans_.erase(found);
    return eve::editing::applied<void>();
}

void EditorSession::clearRetainedPlans() { retainedPlans_.clear(); }

void EditorSession::setDocumentServices(DocumentService* documents, AutosaveService* autosave) {
    if (documents)
        bindDocumentServices(*documents, autosave);
    else
        clearDocumentServices();
}

void EditorSession::bindDocumentServices(DocumentService& documents, AutosaveService* autosave) {
    documentService_ = &documents;
    autosaveService_ = autosave;
    unbindDocument();
}

void EditorSession::clearDocumentServices() {
    unbindDocument();
    documentService_ = nullptr;
    autosaveService_ = nullptr;
}

Result<DocumentSnapshot> EditorSession::bindDocument(const DocumentId& document) {
    if (!documentService_)
        return eve::editing::failed<DocumentSnapshot>(EditorStatus::Failed,
                                                      RuleId("editor.session.missing-document-service"),
                                                      "Editor session has no document service");
    Result<DocumentSnapshot> snapshot = documentService_->snapshot(document);
    if (!snapshot.ok() || !snapshot.ok()) return snapshot;
    activeDocument_        = document;
    autosaveElapsed_       = 0.f;
    externalPollElapsed_   = 0.f;
    lastAutosavedRevision_ = snapshot.value().revision.saved;
    return snapshot;
}

void EditorSession::unbindDocument() {
    activeDocument_        = DocumentId();
    autosaveElapsed_       = 0.f;
    externalPollElapsed_   = 0.f;
    lastAutosavedRevision_ = 0;
}

Result<DocumentSnapshot> EditorSession::editDocument(EditorValue content, std::optional<Revision> expectedRevision) {
    if (!documentService_ || activeDocument_.empty())
        return eve::editing::failed<DocumentSnapshot>(EditorStatus::Failed, RuleId("editor.session.no-active-document"),
                                                      "Editor session has no active document");
    return documentService_->edit(activeDocument_, std::move(content), expectedRevision);
}

Result<DocumentSnapshot> EditorSession::saveDocument() {
    if (!documentService_ || activeDocument_.empty())
        return eve::editing::failed<DocumentSnapshot>(EditorStatus::Failed, RuleId("editor.session.no-active-document"),
                                                      "Editor session has no active document");
    Result<SaveTicket> ticket = documentService_->requestSave(activeDocument_);
    if (!ticket.ok()) return Result<DocumentSnapshot>::failure(ticket.status());
    Result<DocumentSnapshot> result = documentService_->executeSave(ticket.value());
    if (result.ok()) {
        autosaveElapsed_ = 0.f;
        if (!result.value().dirty()) lastAutosavedRevision_ = result.value().revision.edit;
    }
    return result;
}

Result<StoredDocument> EditorSession::autosaveDocument() {
    if (!documentService_ || !autosaveService_ || activeDocument_.empty())
        return eve::editing::failed<StoredDocument>(EditorStatus::Failed,
                                                    RuleId("editor.session.missing-autosave-service"),
                                                    "Editor session has no active autosave service");
    Result<DocumentSnapshot> snapshot = documentService_->snapshot(activeDocument_);
    Result<EditorValue>      content  = documentService_->content(activeDocument_);
    if (!snapshot.ok() || !snapshot.ok() || !content.ok() || !content.ok())
        return eve::editing::failed<StoredDocument>(EditorStatus::Failed,
                                                    RuleId("editor.session.autosave-snapshot-failed"),
                                                    "Active document could not be captured for autosave");
    Result<StoredDocument> result = autosaveService_->writeDraft(snapshot.value(), content.value());
    if (result.ok()) {
        lastAutosavedRevision_ = snapshot.value().revision.edit;
        autosaveElapsed_       = 0.f;
    }
    return result;
}

Result<DocumentSnapshot> EditorSession::pollDocumentChanges() {
    if (!documentService_ || activeDocument_.empty())
        return eve::editing::failed<DocumentSnapshot>(EditorStatus::Failed, RuleId("editor.session.no-active-document"),
                                                      "Editor session has no active document");
    externalPollElapsed_ = 0.f;
    return documentService_->reconcileExternal(activeDocument_);
}

void EditorSession::setAutosaveInterval(float seconds) { autosaveInterval_ = std::max(0.f, seconds); }

void EditorSession::setExternalPollInterval(float seconds) { externalPollInterval_ = std::max(0.f, seconds); }

EditorSession::~EditorSession() noexcept {
    try {
        deactivateCurrent();
    } catch (...) {
    }
    // Always detach, even when rollback fails: the coordinator must not retain a dead session.
    if (targetCoordinator_) {
        targetCoordinator_->detach(*this);
        targetCoordinator_ = nullptr;
    }
    try {
        auto released = releaseTargetBinding();
        if (!released.ok())
            released.ignore("Session destruction retains owned target until pending commands are destroyed");
    } catch (...) {
    }
}

bool EditorSession::addTool(IEditorTool* tool) {
    if (!tool || tool->descriptor().id.empty()) return false;
    for (auto* registered : tools_) {
        if (registered == tool || registered->descriptor().id == tool->descriptor().id) return false;
    }
    tools_.push_back(tool);
    return true;
}

bool EditorSession::removeTool(const std::string& id) {
    auto it = std::find_if(tools_.begin(), tools_.end(),
                           [&](const IEditorTool* tool) { return tool && tool->descriptor().id == id; });
    if (it == tools_.end()) return false;
    const bool wasActive = *it == activeTool_;
    tools_.erase(it);
    if (wasActive) deactivateCurrent();
    return true;
}

void EditorSession::clearTools() {
    tools_.clear();
    deactivateCurrent();
}

int EditorSession::getToolCount() const { return static_cast<int>(tools_.size()); }

IEditorTool* EditorSession::getTool(int index) const {
    if (index < 0 || index >= static_cast<int>(tools_.size())) return nullptr;
    return tools_[static_cast<size_t>(index)];
}

IEditorTool* EditorSession::findTool(const std::string& id) const {
    for (auto* tool : tools_) {
        if (tool && tool->descriptor().id == id) return tool;
    }
    return nullptr;
}

bool EditorSession::activateTool(const std::string& id) {
    if (id.empty()) {
        deactivateCurrent();
        return true;
    }
    IEditorTool* next = findTool(id);
    if (!next) return false;
    if (next == activeTool_) return true;
    deactivateCurrent();
    next = findTool(id);
    if (!next) return false;
    activeTool_ = next;
    ++toolGeneration_;
    try {
        activeTool_->activate(context_);
    } catch (...) {
        if (activeTool_ == next) {
            activeTool_        = nullptr;
            capturedPointerId_ = -1;
            ++toolGeneration_;
        }
        throw;
    }
    return true;
}

std::string EditorSession::activeToolId() const { return activeTool_ ? activeTool_->descriptor().id : std::string{}; }

ToolResponse EditorSession::dispatchPointer(const EditorPointerEvent& event) {
    cancelPendingToolGesture();
    if (!activeTool_) return ToolResponse::ignored();
    if (capturedPointerId_ >= 0 && event.pointerId != capturedPointerId_) {
        return ToolResponse::ignored();
    }
    IEditorTool* const  dispatchedTool = activeTool_;
    const std::uint64_t generation     = toolGeneration_;
    const std::uint64_t binding        = targetBindingSequence_;
    const bool          wasCaptured    = capturedPointerId_ == event.pointerId && capturedPointerId_ >= 0;
    ToolResponse        response       = dispatchedTool->pointerEvent(context_, event);
    if (activeTool_ != dispatchedTool || toolGeneration_ != generation) return {response.handled, false, false};
    if (targetBindingSequence_ != binding) {
        if (response.capturePointer && capturedPointerId_ < 0) pendingToolCancel_ = true;
        return {response.handled, false, wasCaptured && capturedPointerId_ < 0};
    }
    if (response.capturePointer && capturedPointerId_ < 0) capturedPointerId_ = event.pointerId;
    if (response.releasePointer && capturedPointerId_ == event.pointerId) capturedPointerId_ = -1;
    if (event.phase == EditorPointerEvent::Phase::Cancel && capturedPointerId_ == event.pointerId) {
        capturedPointerId_ = -1;
    }
    return response;
}

ToolResponse EditorSession::dispatchKey(const EditorKeyEvent& event) {
    cancelPendingToolGesture();
    return activeTool_ ? activeTool_->keyEvent(context_, event) : ToolResponse::ignored();
}

void EditorSession::update(float dt) {
    cancelPendingToolGesture();
    if (activeTool_) activeTool_->update(context_, dt);
    if (!documentService_ || activeDocument_.empty() || dt <= 0.f) return;

    if (externalPollInterval_ > 0.f) {
        externalPollElapsed_ += dt;
        if (externalPollElapsed_ >= externalPollInterval_) (void)pollDocumentChanges();
    }

    Result<DocumentSnapshot> snapshot = documentService_->snapshot(activeDocument_);
    if (!snapshot.ok() || !snapshot.value().dirty()) {
        autosaveElapsed_ = 0.f;
        return;
    }
    if (!autosaveService_ || autosaveInterval_ <= 0.f || snapshot.value().revision.edit == lastAutosavedRevision_)
        return;
    autosaveElapsed_ += dt;
    if (autosaveElapsed_ >= autosaveInterval_) (void)autosaveDocument();
}

void EditorSession::drawOverlay(IEditorOverlay& overlay) {
    cancelPendingToolGesture();
    if (activeTool_) activeTool_->drawOverlay(context_, overlay);
}

void EditorSession::inspect(IEditorInspector& inspector) {
    cancelPendingToolGesture();
    if (activeTool_) activeTool_->inspect(context_, inspector);
}

void EditorSession::cancelActiveTool() {
    capturedPointerId_ = -1;
    ++toolGeneration_;
    if (activeTool_) cancelToolGesture(*activeTool_);
}

void EditorSession::cancelPendingToolGesture() {
    if (pendingToolCancel_) cancelActiveTool();
}

void EditorSession::cancelToolGesture(IEditorTool& tool) {
    if (!std::exchange(pendingToolCancel_, false)) {
        tool.cancel(context_);
        return;
    }
    EditorTransactions detachedTransactions;
    EditorContext      detachedContext(this);
    detachedContext.detachedTransactions_ = &detachedTransactions;
    tool.cancel(detachedContext);
}

void EditorSession::deactivateCurrent() {
    IEditorTool* current = activeTool_;
    activeTool_          = nullptr;
    capturedPointerId_   = -1;
    if (!current) return;
    ++toolGeneration_;

    std::exception_ptr failure;
    try {
        cancelToolGesture(*current);
    } catch (...) {
        failure = std::current_exception();
    }
    try {
        current->deactivate(context_);
    } catch (...) {
        if (!failure) failure = std::current_exception();
    }
    if (failure) std::rethrow_exception(failure);
}

}  // namespace eve::editor
