#include "procgen/biome/editor/BiomeEditorModule.h"

#include "procgen/biome/editing/BiomeEditingCommands.h"
#include "procgen/biome/editing/BiomeTarget.h"
#include "procgen/biome/editor/BiomeRulesEditorScriptBindings.h"
#include "common/Capability.h"
#include "editing/EditingCommandRegistry.h"
#include "editor/EditorAutomationTargetFactory.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace eve::biome_editor {
namespace {

std::string stringField(const editor::EditorValue::Object& request, const char* key) {
    const auto found = request.find(key);
    if (found == request.end()) return {};
    const auto* value = found->second.getIf<std::string>();
    return value ? *value : std::string{};
}

}  // namespace

class BiomeEditorModule::TargetFactory final : public editor::IEditorAutomationTargetFactory {
public:
    std::vector<std::string_view> types() const override { return {"biome", "biome-rules"}; }

    editor::Result<editor::AutomationOwnedTarget> create(
        const editor::TargetId& target, std::string_view type,
        const editor::EditorValue::Object& request) override {
        (void)type;
        auto biome = std::make_unique<biome_editing::BiomeDocumentTarget>(target.value());
        const std::string layer = stringField(request, "layer");
        if (!layer.empty()) {
            biome_editing::BiomeLayerValue created;
            created.id           = editor::ObjectId(layer);
            created.name         = stringField(request, "name");
            if (created.name.empty()) created.name = layer;
            created.spatialAsset = stringField(request, "spatial");
            auto operation = biome->makeCreateLayer(created);
            if (!operation.ok())
                return editor::Result<editor::AutomationOwnedTarget>::failure(operation.status());
            auto applied = biome->applyDomainOperation(operation.value());
            if (!applied.ok())
                return editor::Result<editor::AutomationOwnedTarget>::failure(applied.status());
        }
        editor::AutomationOwnedTarget owned;
        owned.target = std::move(biome);
        return eve::editing::applied<editor::AutomationOwnedTarget>(std::move(owned));
    }
};

Module_IMPL(BiomeEditorModule, new BiomeEditorModule());

BiomeEditorModule::BiomeEditorModule() : factory_(std::make_unique<TargetFactory>()) {
    auto* registry = eve::cap::query<editing::IEditingCommandRegistry>();
    if (!registry) throw std::runtime_error("Biome editing requires a command registry");
    commands_       = std::make_unique<editing::PlannedCommandRegistration>(*registry, "biome_editing");
    auto registered = biome_editing::registerEditingCommands(*commands_);
    if (!registered) throw std::runtime_error(registered.status().describe());
    try {
        eve::cap::addListener<editor::IEditorAutomationTargetFactory>(factory_.get());
    } catch (...) {
        eve::cap::removeListener<editor::IEditorAutomationTargetFactory>(factory_.get());
        throw;
    }
}

BiomeEditorModule::~BiomeEditorModule() {
    eve::cap::removeListener<editor::IEditorAutomationTargetFactory>(factory_.get());
}

void BiomeEditorModule::expose(ssq::Table& table) {
    auto module = table.addClass(name, BiomeEditorModule::create, false);
    exposeBiomeRulesEditorScriptBindings(table, module);
}
void BiomeEditorModule::expose(ssq::Class&) {}

}  // namespace eve::biome_editor
