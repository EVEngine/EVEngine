#include "avatar/editor/AvatarEditorModule.h"
#include "avatar/editor/EditorAvatarTarget.h"

#include "avatar/editing/AvatarEditingCommands.h"
#include "avatar/editing/AvatarTarget.h"
#include "avatar/editor/AvatarDocumentEditorScriptBindings.h"
#include "common/Capability.h"
#include "editing/EditingCommandRegistry.h"
#include "editor/EditorAutomationTargetFactory.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <array>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace eve::avatar_editor {
namespace {

editor::Result<void> apply(avatar_editing::AvatarDocumentTarget& target,
                                 editor::Result<editor::DomainOperation> operation) {
    if (!operation.ok())
        return editor::Result<void>::failure(operation.status());
    return target.applyDomainOperation(operation.value());
}

}  // namespace

class AvatarEditorModule::TargetFactory final : public editor::IEditorAutomationTargetFactory {
public:
    std::vector<std::string_view> types() const override { return {"avatar"}; }

    editor::Result<editor::AutomationOwnedTarget> create(
        const editor::TargetId& target, std::string_view type, const editor::EditorValue::Object& request) override {
        (void)type;
        std::string      kind, source, layer, texture, parameter;
        const std::array fields = {
            std::pair{"kind", &kind},       std::pair{"source", &source},       std::pair{"layer", &layer},
            std::pair{"texture", &texture}, std::pair{"parameter", &parameter},
        };
        for (const auto& [name, destination] : fields) {
            const auto field = request.find(name);
            if (field == request.end()) continue;
            const auto* text = field->second.getIf<std::string>();
            if (!text)
                return eve::editing::failed<editor::AutomationOwnedTarget>(
                    editor::EditorStatus::Rejected, editor::RuleId("editor.avatar.target-field"),
                    std::string("Avatar target field must be a string: ") + name);
            *destination = *text;
        }

        auto document = std::make_unique<avatar_editing::AvatarDocumentTarget>(target.value());
        if (!kind.empty() || !source.empty()) {
            auto applied = apply(*document, document->makeSetSource(kind.empty() ? document->kind() : kind, source));
            if (!applied.ok())
                return editor::Result<editor::AutomationOwnedTarget>::failure(applied.status());
        }
        if (!layer.empty()) {
            avatar_editing::AvatarLayerValue value;
            value.id           = editor::ObjectId(layer);
            value.name         = layer;
            value.textureAsset = texture.empty() ? layer + ".png" : texture;
            auto applied = apply(*document, document->makeCreateLayer(value));
            if (!applied.ok())
                return editor::Result<editor::AutomationOwnedTarget>::failure(applied.status());
        }
        if (!parameter.empty()) {
            avatar_editing::AvatarParameterValue value;
            value.id   = editor::ObjectId(parameter);
            value.name = parameter;
            auto applied = apply(*document, document->makeCreateParameter(value));
            if (!applied.ok())
                return editor::Result<editor::AutomationOwnedTarget>::failure(applied.status());
        }
        editor::AutomationOwnedTarget owned;
        owned.target = std::move(document);
        return eve::editing::applied<editor::AutomationOwnedTarget>(std::move(owned));
    }
};

Module_IMPL(AvatarEditorModule, new AvatarEditorModule());

AvatarEditorModule::AvatarEditorModule() : factory_(std::make_unique<TargetFactory>()) {
    auto* registry = eve::cap::query<editing::IEditingCommandRegistry>();
    if (!registry) throw std::runtime_error("Avatar editing command registry is unavailable");
    commands_       = std::make_unique<editing::PlannedCommandRegistration>(*registry, "avatar_editing");
    auto registered = avatar_editing::registerEditingCommands(*commands_);
    if (!registered.ok()) throw std::runtime_error("Failed to register avatar editing commands");
    try {
        eve::cap::addListener<editor::IEditorAutomationTargetFactory>(factory_.get());
    } catch (...) {
        eve::cap::removeListener<editor::IEditorAutomationTargetFactory>(factory_.get());
        throw;
    }
}

AvatarEditorModule::~AvatarEditorModule() {
    eve::cap::removeListener<editor::IEditorAutomationTargetFactory>(factory_.get());
}

void AvatarEditorModule::expose(ssq::Table& table) {
    auto module = table.addClass(name, AvatarEditorModule::create, false);
    exposeAvatarDocumentEditorScriptBindings(table, module);
}
void AvatarEditorModule::expose(ssq::Class&) {}

}  // namespace eve::avatar_editor
