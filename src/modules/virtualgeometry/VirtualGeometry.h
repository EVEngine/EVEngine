#pragma once

#include "common/Module.h"
#include "common/Result.h"

#include <cstdint>
#include <string>

namespace ssq {
class Class;
class Table;
}  // namespace ssq

namespace eve::graphics {
class Graphics;
class Mesh;
}  // namespace eve::graphics

namespace eve::virtualgeometry {

class VirtualGeometryRenderer;

/**
 * @brief Virtual-geometry module — Nanite-style virtualized geometry rendering on top
 * of the active Graphics backend (Vulkan). See docs/dev/VIRTUAL_GEOMETRY.md.
 *
 * Script:
 *   vg <- eve.VirtualGeometry()
 *   r <- vg.newRenderer()
 *   r.buildIcosphere(4)
 */
class EVENGINE_API_DOMAINS VirtualGeometry : public Module {
public:
    Module_REG(VirtualGeometry);
    /** @brief Virtual geometry. */
    VirtualGeometry() = default;
    /** @brief Virtual geometry. */
    ~VirtualGeometry() override = default;

    /** @brief True when the active Graphics backend can run virtual geometry. */
    bool isAvailable() const;

    /** @brief Create a virtual-geometry renderer (holds GPU buffers). */
    VirtualGeometryRenderer *newRenderer();

    /**
     * @brief Build a cluster asset from mesh arrays and attach it to `mesh`.
     * @return Success when the mesh is attached. Failure leaves the mesh on the
     * ordinary path.
     */
    [[nodiscard]] eve::Result<void> attachMesh(eve::graphics::Graphics *gfx, eve::graphics::Mesh *mesh,
                                               const float *positions, const float *normals, const float *uvs,
                                               int vertexCount, const std::uint32_t *indices, int indexCount);
};

}  // namespace eve::virtualgeometry
