#pragma once
#include "common/Export.h"

#include <memory>
#include "common/Module.h"
#include "common/Result.h"

namespace eve::physics {

class GeometryCollectionInstance;
class GeometryCollectionRenderer;

/**
 * @brief Optional presentation satellite for geometry-collection destruction.
 *
 * Owns no instances; factories transfer renderer ownership to the caller/script VM.
 */
class EVENGINE_API_DOMAINS DestructionFx final : public Module {
public:
    Module_REG(DestructionFx);

    /**
     * @brief Create a presentation renderer that borrows an instance.
     * @param instance Borrowed geometry-collection instance; must be non-null.
     * @return An owning renderer or a diagnostic before construction.
     * @ownership Caller owns the returned renderer. The renderer observes instance retirement.
     * @thread Render thread; no callbacks.
     */
    [[nodiscard("check geometry-collection renderer creation")]]
    eve::Result<std::unique_ptr<GeometryCollectionRenderer>> createRenderer(GeometryCollectionInstance* instance);

    /** @brief Create an owning renderer for physics-independent animation playback.
     * @return Owning renderer with no instance/world binding; prepare meshes before drawing.
     * @ownership Caller owns it; Graphics retirement invalidates its prepared meshes.
     * @thread Render thread; no callbacks. No physical world or cook dependency is required.
     */
    [[nodiscard]] eve::Result<std::unique_ptr<GeometryCollectionRenderer>> createAnimationRenderer();
};

}  // namespace eve::physics
