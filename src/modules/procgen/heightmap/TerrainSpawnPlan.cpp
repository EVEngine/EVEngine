#include "procgen/heightmap/TerrainSpawnPlan.h"

#include <algorithm>
#include <type_traits>

namespace eve::procgen {
namespace {
// Vector growth moves existing rule payloads without losing the previous plan on failure.
static_assert(std::is_nothrow_move_constructible_v<TerrainSpawnRule>);

const std::string& ruleId(const TerrainSpawnRule& rule) {
    return std::visit([](const auto& value) -> const std::string& { return value.ruleId; }, rule);
}
}  // namespace

bool TerrainSpawnPlan::contains(const std::string& id) const {
    return std::any_of(rules_.begin(), rules_.end(), [&](const auto& rule) { return ruleId(rule) == id; });
}

Result<int> TerrainSpawnPlan::addSplat(const std::string& id, const Heightmap& paint, int targetLayer,
                                       const TerrainStampSettings& operation) {
    if (id.empty() || contains(id))
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.spawnPlan: nonempty unique rule ID required"));
    if (targetLayer < 0)
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.spawnPlan: nonnegative splat layer required"));
    rules_.emplace_back(TerrainSplatSpawnRule{id, paint, operation, targetLayer});
    return Result<int>::success(static_cast<int>(rules_.size()));
}

Result<int> TerrainSpawnPlan::addDetail(const std::string& id, const Heightmap& fitness,
                                         const TerrainDetailSettings& settings,
                                         const TerrainStampSettings& operation, TerrainDetailMode mode,
                                         std::int32_t seed) {
    if (id.empty() || contains(id))
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.spawnPlan: nonempty unique rule ID required"));
    rules_.emplace_back(TerrainDetailSpawnRule{id, fitness, settings, operation, mode, seed});
    return Result<int>::success(static_cast<int>(rules_.size()));
}

Result<int> TerrainSpawnPlan::addTrees(const std::string& id, const Heightmap& fitness,
                                        const TerrainTreePlacementSettings& settings,
                                        const TerrainStampSettings& operation, TerrainTreeOperationMode mode) {
    if (id.empty() || contains(id))
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.spawnPlan: nonempty unique rule ID required"));
    rules_.emplace_back(TerrainTreeSpawnRule{id, fitness, settings, operation, mode});
    return Result<int>::success(static_cast<int>(rules_.size()));
}

Result<int> TerrainSpawnPlan::addObjects(const std::string& id, const Heightmap& fitness,
                                          const TerrainObjectPlacementSettings& settings,
                                          const TerrainStampSettings& operation, TerrainObjectOperationMode mode) {
    if (id.empty() || contains(id))
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.spawnPlan: nonempty unique rule ID required"));
    rules_.emplace_back(TerrainObjectSpawnRule{id, fitness, settings, operation, mode});
    return Result<int>::success(static_cast<int>(rules_.size()));
}

Result<int> TerrainSpawnPlan::addProbes(const std::string& id, const Heightmap& fitness,
                                         const TerrainProbePlacementSettings& settings,
                                         const TerrainStampSettings& operation, TerrainProbeOperationMode mode) {
    if (id.empty() || contains(id))
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.spawnPlan: nonempty unique rule ID required"));
    rules_.emplace_back(TerrainProbeSpawnRule{id, fitness, settings, operation, mode});
    return Result<int>::success(static_cast<int>(rules_.size()));
}

Result<int> TerrainSpawnPlan::addModifierStamp(const std::string& id, const Heightmap& stamp,
                                                const TerrainStampSettings& operation, const Heightmap& localMask,
                                                const Heightmap& globalMask) {
    if (id.empty() || contains(id))
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.spawnPlan: nonempty unique rule ID required"));
    rules_.emplace_back(TerrainModifierStampSpawnRule{id, stamp, localMask, globalMask, operation});
    return Result<int>::success(static_cast<int>(rules_.size()));
}

Result<void> TerrainSpawnPlan::setEnabled(const std::string& id, bool enabled) {
    auto found = std::find_if(rules_.begin(), rules_.end(), [&](const auto& rule) { return ruleId(rule) == id; });
    if (found == rules_.end())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.spawnPlan: rule ID not found"));
    std::visit([&](auto& value) { value.enabled = enabled; }, *found);
    return Result<void>::success();
}

int TerrainSpawnPlan::getRuleCount() const noexcept { return static_cast<int>(rules_.size()); }
const std::vector<TerrainSpawnRule>& TerrainSpawnPlan::rules() const noexcept { return rules_; }

}  // namespace eve::procgen
