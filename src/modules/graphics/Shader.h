#pragma once
#include "common/Export.h"


#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "common/Result.h"
#include "graphics/BlendMode.h"
#include "graphics/MeshShaderRasterState.h"

// Incomplete glm::mat4 is enough for const-reference parameters.
#include <glm/fwd.hpp>

namespace eve::graphics {
class Texture;
namespace webgpu {
class Graphics;
}
namespace vulkan {
class Graphics;
}

/**
 * @brief Custom GPU program.
 *
 * **2D sprites** (`newShader` / `newShaderFromSpv`):
 *   Vertex = TexturedVertex; MainTex @ set0 binding0; optional push-constant data[32].
 *
 * **3D meshes** (`newMeshShader` / `newMeshShaderFromSpv`):
 *   Vertex = MeshVertex; Frame UBO @ binding0 + albedo @ binding1 (same as mesh3d);
 *   optional push-constant data[32] for style knobs.
 *
 * **Hair/fur cards** (`newHairShader` / `newHairShaderFromSpv`):
 *   Same layout as mesh shaders; pipeline uses alpha blend, no back-face cull, no depth write.
 *
 * **Stylized grass** (`newGrassShader`): Mesh3D layout + CSM shadow bindings.
 *   Alpha-tested billboards (depth write on). See graphics/Grass.h.
 */
class EVENGINE_API_BACKENDS Shader {
public:
    static constexpr int kMaxFloats = 32;
    static constexpr std::size_t kMaxMeshTextures = 4;
    static constexpr uint32_t kPushConstantBytes = uint32_t(kMaxFloats * sizeof(float));

    /** @brief Kind public API. */
    enum class Kind { eSprite2D, eMesh3D };

    enum ShaderType {
        eCompute,
        eVertex,
        eFragment,
        eGeometry,
        eTessCtrl,
        eTessEval
    };

    Shader();
    ~Shader();

    /** @brief Declare the maximum local-space displacement after skinning, on the render thread.
     * @param radius Finite nonnegative bound valid for every vertex and all active uniforms.
     * @return InvalidArgument for invalid input, preserving the previous declaration.
     */
    [[nodiscard]] Result<void> setVertexDisplacementBound(float radius);
    /** @brief Restore unknown displacement on the render thread before changing the shader's bounds contract. */
    void clearVertexDisplacementBound() noexcept { displacementBound_ = -1.f; }
    /** @brief Read the shader-owned displacement bound by value on the render thread. */
    [[nodiscard]] std::optional<float> vertexDisplacementBound() const noexcept {
        if (displacementBound_ < 0.f) return std::nullopt;
        return displacementBound_;
    }

    Shader(const Shader &) = delete;
    Shader &operator=(const Shader &) = delete;

    Kind getKind() const { return kind_; }
    void setKind(Kind k) { kind_ = k; }

    /**
     * @brief X-ray mesh shader. When true, drawMeshShader renders this mesh a second
     * pass over the already-lit scene with depth test/write disabled and alpha
     * blending, letting occluded (behind-building) silhouettes show through.
     * The shader itself samples G-buffer scene depth to discard visible pixels.
     */
    void setXray(bool x) { isXray_ = x; }
    bool isXray() const { return isXray_; }

    /** @brief Backend-owned surface state retained across pipeline recreation. */
    BlendMode meshBlend = BlendMode::Opaque;
    /** @brief Backend-owned depth-write state for custom mesh programs. */
    bool meshDepthWrite = true;
    /** @brief Backend-owned culling state for custom mesh programs. */
    bool meshDoubleSided = true;
    /** @brief Read the committed raster snapshot; render-thread affinity matches the owning Graphics. */
    const MeshShaderRasterState &meshRasterState() const noexcept { return meshRaster_; }

    /** @brief Reserve sequential float slots in the push-constant block. Returns start index. */
    int declareFloat(const std::string &name);
    int declareVec2(const std::string &name);
    int declareVec3(const std::string &name);
    int declareVec4(const std::string &name);
    int declareMatrix(const std::string &name);

    void sendFloat(const std::string &name, float x);
    void sendVec2(const std::string &name, float x, float y);
    void sendVec3(const std::string &name, float x, float y, float z);
    void sendVec4(const std::string &name, float x, float y, float z, float w);
    void sendMatrix(const std::string &name, const glm::mat4 &m);

    /** @brief Low-level blob write into a declared uniform (size must match declaration). */
    int sendToVar(const std::string &name, const void *data, size_t size);
    int getFromVar(const std::string &name, void *data, size_t size) const;

    bool hasUniform(const std::string &name) const;
    int getUniformIndex(const std::string &name) const;
    int getUniformFloatCount(const std::string &name) const;

    const float *pushConstantData() const { return floats_.data(); }
    /** @brief Replace the entire fixed push-constant ABI without name lookup or allocation.
     * @param values
     * Borrowed values copied immediately; no storage is retained.
     * @thread Graphics thread only, before draw
     * submission. Existing named slots retain their offsets;
     * the complete block is reserved and no further named
     * slots can be declared. */
    void     setPushConstantBlock(const std::array<float, kMaxFloats> &values) noexcept;
    uint32_t pushConstantSize() const { return uint32_t(usedFloats_ * sizeof(float)); }
    /** @brief Replace all declared float slots atomically without name lookup.
     * @param values Finite values matching usedFloats(); borrowed only until return.
     * @return Success or InvalidArgument, preserving old values on failure.
     * @thread Graphics-owner thread only, non-reentrant, no callbacks or retained input.
     */
    [[nodiscard]] Result<void> sendFloatBlock(std::span<const float> values);
    int usedFloats() const { return usedFloats_; }

    /**
     * @brief Assign a borrowed custom-mesh texture to a portable slot in `[0,4)`.
     * @param slot Portable custom-mesh texture slot.
     * @param texture Borrowed texture; null clears the slot.
     * @return Success or InvalidArgument for an out-of-range slot.
     * @lifetime The caller owns the texture and must keep it alive while assigned and used by a draw.
     * @thread Graphics thread only; do not call while the shader is being submitted on another thread.
     */
    [[nodiscard]] Result<void> setMeshTexture(std::size_t slot, Texture *texture);
    /**
     * @brief Return the borrowed texture assigned to a custom-mesh slot, or null.
     * @param slot Portable custom-mesh texture slot.
     * @return Non-owning pointer valid while the caller-owned texture remains alive and assigned.
     * @thread Graphics thread only.
     */
    Texture *meshTexture(std::size_t slot) const {
        return slot < meshTextures_.size() ? meshTextures_[slot] : nullptr;
    }

    const std::vector<uint32_t> &vertexSpirv() const { return vertSpv_; }
    const std::vector<uint32_t> &fragmentSpirv() const { return fragSpv_; }

    void setSpirv(std::vector<uint32_t> vert, std::vector<uint32_t> frag) {
        vertSpv_ = std::move(vert);
        fragSpv_ = std::move(frag);
    }

    /** @brief Declare on the render thread whether this fragment consumes per-object transforms only through
     * vertex varyings. Enables indirect instancing with the engine vertex stage. */
    void setFragmentInstanceCompatible(bool compatible) noexcept { fragmentInstanceCompatible_ = compatible; }
    /** @brief Whether this program permits sharing one forward uniform block across instances. */
    bool isForwardInstanceCompatible() const noexcept { return standardMeshVertex_ && fragmentInstanceCompatible_; }

    /** Backend-private GPU object (vulkan::GpuShader*). */
    void *gpuHandle = nullptr;

private:
    friend class vulkan::Graphics;
    friend class webgpu::Graphics;
    bool                  standardMeshVertex_         = false;
    bool                  fragmentInstanceCompatible_ = false;
    MeshShaderRasterState meshRaster_;
    struct Uniform {
        int index = 0;
        int floatCount = 0;
    };

    int declareUniform(const std::string &name, int floatCount);
    Uniform *findUniform(const std::string &name);
    const Uniform *findUniform(const std::string &name) const;

    Kind kind_ = Kind::eSprite2D;
    bool isXray_ = false;
    std::vector<uint32_t> vertSpv_;
    std::vector<uint32_t> fragSpv_;
    std::map<std::string, Uniform> uniforms_;
    std::array<float, kMaxFloats> floats_{};
    std::array<Texture *, kMaxMeshTextures> meshTextures_{};
    int usedFloats_ = 0;
    float                                   displacementBound_ = -1.f;
};

}  // namespace eve::graphics
