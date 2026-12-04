#pragma once

#include <array>
#include <cstddef>
#include <span>

namespace eve::graphics {

/** @brief Logical resources in the final scene chain, never GPU handles or layout state.
 * Scene/motion/depth are imported for one execution; history remains effect-owned.
 * Intermediate outputs are frame-local; Exposure is exported to composition.
 */
enum class FinalSceneResource { Scene, Motion, Depth, Resolved, Focused, Bloomed, Exposure, Count };
/** @brief Executable operations in the final scene chain. */
enum class FinalSceneOperation { TemporalAA, SpatialAA, DepthOfField, Bloom, Exposure };
/** @brief Persistent effect state read and updated by a pass. */
enum class FinalSceneHistory { None, TemporalAA, Exposure };

/** @brief Frame-local feature selection after resolving optional input availability. */
struct FinalSceneOptions {
    bool temporal     = false;
    bool spatial      = true;
    bool depthOfField = false;
    bool bloom        = false;
    bool autoExposure = false;
};

/** @brief Immutable pass dependencies; auxiliary is motion, depth or the pre-bloom meter input. */
struct FinalScenePass {
    FinalSceneOperation operation;
    FinalSceneResource  input;
    FinalSceneResource  auxiliary;
    FinalSceneResource  output;
    FinalSceneHistory   history = FinalSceneHistory::None;
};

/** @brief Value-only final scene graph, built on the render thread and consumed synchronously.
 * @ownership Owns declarations only. No ECS pointers, callbacks, GPU states or allocations.
 * @lifetime One execution; imported textures and effect-owned history must outlive execution.
 * The backend remains the sole owner of image layouts and submission retirement.
 */
class FinalScenePlan {
public:
    /** @brief Build the complete ordered chain from resolved feature/provider availability.
     * @return Value graph with at most four passes; exposure always exports the final image.
     */
    static FinalScenePlan build(const FinalSceneOptions& options) {
        FinalScenePlan plan;
        auto           source = FinalSceneResource::Scene;
        const auto append = [&](FinalSceneOperation operation, FinalSceneResource auxiliary, FinalSceneResource output,
                                FinalSceneHistory history = FinalSceneHistory::None) {
            plan.passes_[plan.count_++] = {operation, source, auxiliary, output, history};
            source                      = output;
        };
        if (options.temporal)
            append(FinalSceneOperation::TemporalAA, FinalSceneResource::Motion, FinalSceneResource::Resolved,
                   FinalSceneHistory::TemporalAA);
        else if (options.spatial)
            append(FinalSceneOperation::SpatialAA, source, FinalSceneResource::Resolved);
        if (options.depthOfField)
            append(FinalSceneOperation::DepthOfField, FinalSceneResource::Depth, FinalSceneResource::Focused);
        const auto meter = source;
        if (options.bloom) append(FinalSceneOperation::Bloom, source, FinalSceneResource::Bloomed);
        append(FinalSceneOperation::Exposure, meter, FinalSceneResource::Exposure,
               options.autoExposure ? FinalSceneHistory::Exposure : FinalSceneHistory::None);
        return plan;
    }

    /** @brief Borrow the ordered declarations until this value is destroyed or assigned. */
    std::span<const FinalScenePass> passes() const { return {passes_.data(), count_}; }

private:
    std::array<FinalScenePass, 4> passes_{};
    size_t                        count_ = 0;
};

}  // namespace eve::graphics
