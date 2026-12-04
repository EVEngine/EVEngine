#pragma once
#include "common/ECS.h"
#include "common/Export.h"


#include "editing/EditableTarget.h"

#include <memory>
#include <string>

namespace eve::map {
class TileLayer;
}

namespace eve::map_editing {

/** @brief Non-owning editable adapter for a live map tile layer on its owner thread. */
class EVENGINE_API_WORLD TileLayerTarget final : public editing::IEditableTarget, public editing::IIntFieldTarget {
public:
    /** @brief Observe a layer by ECS identity. A null layer creates an unbound adapter. */
    TileLayerTarget(std::string id, map::TileLayer* layer);
    /** @brief Target id. */
    editing::TargetId   targetId() const override { return editing::TargetId(id_); }
    /** @brief Revision. */
    std::uint64_t       revision() const override;
    /** @brief Dirty region. */
    editing::EditRegion dirtyRegion() const override { return dirty_; }
    /** @brief Clears dirty region. */
    void                clearDirtyRegion() override { dirty_.clear(); }

    /** @brief Width. */
    int  width() const override;
    /** @brief Height. */
    int  height() const override;
    /** @brief True if cell. */
    bool containsCell(int x, int y) const override;

    /** @brief Reads int. */
    int                       readInt(int x, int y) const override;
    /** @brief Writes int. */
    editing::FieldWriteStatus writeInt(int x, int y, int value) override;

    /** @brief Resolve the layer for immediate use on its owner thread.
     * @return Borrowed pointer owned by the active ECS table, or null if stale or outside that table.
     * @lifetime The pointer must not outlive the next layer destruction or ECS table change.
     */
    map::TileLayer* layer() const;

private:
    std::string         id_;
    ecs::EntityHandle   layer_;
    editing::EditRegion dirty_;
};

/**
 * @brief Create a map-layer adapter.
 * @param id Stable target identity.
 * @param layer Borrowed source whose current ECS identity is captured during this call.
 * @return Independently owned adapter.
 */
[[nodiscard]] EVENGINE_API_WORLD std::unique_ptr<TileLayerTarget> createTileLayerTarget(std::string     id,
                                                                                        map::TileLayer* layer);

}  // namespace eve::map_editing
