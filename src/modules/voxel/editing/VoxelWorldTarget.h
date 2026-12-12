#pragma once
#include "common/Export.h"
#include "common/LifetimeWitness.h"


#include "editing/EditingVolume.h"

#include <memory>
#include <string>

namespace eve::voxel {
class VoxelWorld;
}
namespace eve::voxel_editing {

/** @brief Owner-thread authoring adapter that observes a voxel world without owning it. */
class EVENGINE_API_ORCHESTRATION VoxelWorldTarget final : public virtual editing::IEditableTarget,
                                                          public editing::IIntVolumeTarget {
public:
    /** @brief Observe a world for authoring. A null world creates an unbound adapter. */
    VoxelWorldTarget(std::string id, voxel::VoxelWorld* world);
    /** @brief Target id. */
    editing::TargetId         targetId() const override { return editing::TargetId(id_); }
    /** @brief Revision. */
    std::uint64_t             revision() const override;
    /** @brief Dirty region. */
    editing::EditRegion       dirtyRegion() const override { return dirty_.xzRegion(); }
    /** @brief Clears dirty region. */
    void                      clearDirtyRegion() override { dirty_.clear(); }
    /** @brief Describe. */
    editing::TargetDescriptor describe() const override;
    /** @brief Query a borrowed capability implemented by this target.
     * @return Borrowed pointer owned by this adapter, or null when unsupported.
     * @lifetime Valid until this adapter is destroyed.
     */
    void*                                   queryCapability(const editing::CapabilityId& capability) override;
    /** @brief Reads int 3. */
    int                                     readInt3(int x, int y, int z) const override;
    /** @brief Writes int 3. */
    [[nodiscard]] editing::FieldWriteStatus writeInt3(int x, int y, int z, int value) override;
    /** @brief Dirty volume. */
    editing::EditVolume                     dirtyVolume() const override { return dirty_; }
    /** @brief Clears dirty volume. */
    void                                    clearDirtyVolume() override { dirty_.clear(); }

private:
    std::string         id_;
    LifetimeWitness     worldLifetime_;
    voxel::VoxelWorld*  world_ = nullptr;
    editing::EditVolume dirty_;
};

/**
 * @brief Create a voxel-world adapter.
 * @param id Stable target identity.
 * @param world Borrowed source observed on its owner thread. Reads return zero and writes
 *              are rejected once the source is destroyed.
 * @return Independently owned adapter.
 */
[[nodiscard]] EVENGINE_API_ORCHESTRATION std::unique_ptr<VoxelWorldTarget> createVoxelWorldTarget(
    std::string id, voxel::VoxelWorld* world);

}  // namespace eve::voxel_editing
