#pragma once
#include "common/Export.h"
#include "common/LifetimeWitness.h"


#include "editing/EditableTarget.h"
#include "procgen/editing/HeightmapBrush.h"

#include <memory>
#include <string>

namespace eve::procgen { class Heightmap; }

namespace eve::procgen_editing {

/** @brief Owner-thread scalar-field adapter that observes a procedural heightmap without owning it. */
class EVENGINE_API_ORCHESTRATION HeightmapTarget final : public editing::IEditableTarget,
                                                         public editing::IScalarFieldTarget {
public:
    /** @brief Observe a heightmap for editing. A null source creates an unbound adapter. */
    HeightmapTarget(std::string id, procgen::Heightmap* heightmap);
    /** @brief Target id. */
    editing::TargetId targetId() const override { return editing::TargetId(id_); }
    /** @brief Revision. */
    std::uint64_t revision() const override { return heightmap() ? revision_ : 0; }
    /** @brief Dirty region. */
    editing::EditRegion dirtyRegion() const override { return dirty_; }
    /** @brief Clears dirty region. */
    void clearDirtyRegion() override { dirty_.clear(); }
    /** @brief Width. */
    int width() const override;
    /** @brief Height. */
    int height() const override;
    /** @brief True if cell. */
    bool containsCell(int x, int y) const override;
    /** @brief Reads scalar. */
    float readScalar(int x, int y) const override;
    /** @brief Writes scalar. */
    editing::FieldWriteStatus writeScalar(int x, int y, float value) override;
    /** @brief Sample scalar. */
    float sampleScalar(float x, float y) const override;
    /** @brief Resolve the borrowed heightmap for immediate use on the owner thread.
     * @return Borrowed pointer owned by the caller, or null if the source has been destroyed.
     * @lifetime The returned pointer must not outlive the source heightmap.
     */
    procgen::Heightmap* heightmap() const { return heightmapLifetime_.isAlive() ? heightmap_ : nullptr; }

private:
    std::string id_;
    LifetimeWitness     heightmapLifetime_;
    procgen::Heightmap* heightmap_ = nullptr;
    unsigned long long revision_ = 0;
    editing::EditRegion dirty_;
};

/**
 * @brief Create a heightmap adapter.
 * @param id Stable target identity.
 * @param heightmap Borrowed source observed on its owner thread. Reads return zero and writes
 *                  are rejected once the source is destroyed.
 * @return Independently owned adapter.
 */
[[nodiscard]] EVENGINE_API_ORCHESTRATION std::unique_ptr<HeightmapTarget> createHeightmapTarget(
    std::string id, procgen::Heightmap* heightmap);
}  // namespace eve::procgen_editing
