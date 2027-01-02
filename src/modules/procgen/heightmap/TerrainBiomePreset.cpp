#include "procgen/heightmap/TerrainBiomePreset.h"

#include <algorithm>
#include <type_traits>

namespace eve::procgen {
namespace {
static_assert(std::is_nothrow_move_constructible_v<TerrainBiomeSpawnerEntry>);

std::string namespacedRuleId(const std::string& entryId, const std::string& ruleId) {
    return std::to_string(entryId.size()) + ":" + entryId + ruleId;
}
}  // namespace

Result<int> TerrainBiomePreset::addSpawner(const std::string& entryId, const TerrainSpawnPlan& plan,
                                            bool activeInBiome, bool activeInStamper,
                                            bool autoAssignResources) {
    if (entryId.empty() || plan.rules().empty())
        return Result<int>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "terrain.biomePreset: nonempty entry ID and spawn plan required"));
    if (std::any_of(entries_.begin(), entries_.end(), [&](const auto& entry) { return entry.entryId == entryId; }))
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.biomePreset: unique entry ID required"));
    entries_.push_back({entryId, plan, activeInBiome, activeInStamper, autoAssignResources});
    return Result<int>::success(static_cast<int>(entries_.size()));
}

Result<void> TerrainBiomePreset::setActiveInBiome(const std::string& entryId, bool active) {
    auto found =
        std::find_if(entries_.begin(), entries_.end(), [&](const auto& entry) { return entry.entryId == entryId; });
    if (found == entries_.end())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.biomePreset: entry ID not found"));
    found->activeInBiome = active;
    return Result<void>::success();
}

Result<void> TerrainBiomePreset::setActiveInStamper(const std::string& entryId, bool active) {
    auto found =
        std::find_if(entries_.begin(), entries_.end(), [&](const auto& entry) { return entry.entryId == entryId; });
    if (found == entries_.end())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.biomePreset: entry ID not found"));
    found->activeInStamper = active;
    return Result<void>::success();
}

Result<TerrainSpawnPlan> TerrainBiomePreset::compile(bool biomeScope) const {
    TerrainSpawnPlan result;
    for (const auto& entry : entries_) {
        if (!(biomeScope ? entry.activeInBiome : entry.activeInStamper)) continue;
        // Both IDs are unique in their owners. The length-prefixed entry ID keeps
        // the composed rule IDs unique even when the local IDs are identical.
        for (const auto& source : entry.plan.rules()) {
            auto& rule = result.rules_.emplace_back(source);
            std::visit([&](auto& value) { value.ruleId = namespacedRuleId(entry.entryId, value.ruleId); }, rule);
        }
    }
    if (result.rules().empty())
        return Result<TerrainSpawnPlan>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.biomePreset: no active spawners"));
    return Result<TerrainSpawnPlan>::success(std::move(result));
}

Result<TerrainSpawnPlan> TerrainBiomePreset::compileForBiome() const { return compile(true); }
Result<TerrainSpawnPlan> TerrainBiomePreset::compileForStamper() const { return compile(false); }
int TerrainBiomePreset::getSpawnerCount() const noexcept { return static_cast<int>(entries_.size()); }

Result<bool> TerrainBiomePreset::getAutoAssignResources(const std::string& entryId) const {
    auto found = std::find_if(entries_.begin(), entries_.end(), [&](const auto& entry) {
        return entry.entryId == entryId;
    });
    if (found == entries_.end())
        return Result<bool>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "terrain.biomePreset: entry ID not found"));
    return Result<bool>::success(found->autoAssignResources);
}

}  // namespace eve::procgen
