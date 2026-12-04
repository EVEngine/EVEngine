#include "procgen/animation/PcgSkinnedMesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <type_traits>
#include <unordered_map>

namespace eve::procgen_animation {
Result<void> PcgSkinnedMeshPlan::appendSource(const procgen::MeshBuild& mesh,
                                               const animation::AnimSkin& skin,
                                               const procgen::PcgMeshTransform& transform,
                                               const std::string& defaultMaterialId) {
    if (mesh.getVertexCount() != skin.getVertexCount() || skin.getBoneCount() <= 0)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "Pcg source mesh and skin must have matching vertices and bones",
                                                       "procgen.animation.pcgSkinnedMesh"));
    SkinSource data;
    const auto influences = static_cast<std::size_t>(skin.getVertexCount()) * animation::AnimSkin::kMaxInfluences;
    data.vertexSkinJoints.reserve(influences);
    data.vertexWeights.reserve(influences);
    for (int vertex = 0; vertex < skin.getVertexCount(); ++vertex) {
        for (int influence = 0; influence < animation::AnimSkin::kMaxInfluences; ++influence) {
            data.vertexSkinJoints.push_back(skin.getVertexSkinJoint(vertex, influence));
            data.vertexWeights.push_back(skin.getVertexWeight(vertex, influence));
        }
    }
    data.skeletonBones.reserve(static_cast<std::size_t>(skin.getBoneCount()));
    data.boneNames.reserve(static_cast<std::size_t>(skin.getBoneCount()));
    data.inverseBindMatrices.reserve(static_cast<std::size_t>(skin.getBoneCount()));
    for (int joint = 0; joint < skin.getBoneCount(); ++joint) {
        data.skeletonBones.push_back(skin.getSkeletonBone(joint));
        data.boneNames.push_back(skin.getSkinBoneName(joint));
        std::array<float, 16> bind{};
        for (int element = 0; element < 16; ++element)
            bind[static_cast<std::size_t>(element)] = skin.getInverseBindElement(joint, element);
        data.inverseBindMatrices.push_back(bind);
    }
    // Prepare skin storage first so an admitted geometry has exactly one skin record.
    if (skinSources_.size() == skinSources_.capacity())
        skinSources_.reserve(std::max<std::size_t>(1, skinSources_.size() * 2));
    auto appended = meshPlan_.appendSource(mesh, transform, defaultMaterialId);
    if (!appended.ok()) return appended;
    static_assert(std::is_nothrow_move_constructible_v<SkinSource>);
    skinSources_.push_back(std::move(data));
    return Result<void>::success();
}

Result<void> combinePcgSkinnedMeshesInto(PcgSkinnedMeshResult& output,
                                          const PcgSkinnedMeshPlan& plan) {
    if (plan.skinSources_.empty())
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "Pcg skinned combine plan is empty", "procgen.animation.pcgSkinnedMesh"));
    procgen::MeshBuild combinedMesh;
    auto               combined = procgen::combinePcgStaticMeshesInto(combinedMesh, plan.meshPlan_);
    if (!combined.ok()) return Result<void>::failure(combined.status());

    animation::AnimSkinStreamData streams;
    streams.vertexCount = combinedMesh.getVertexCount();
    streams.bindPositions = combinedMesh.positions();
    streams.bindNormals = combinedMesh.normals();
    streams.vertexSkinJoints.reserve(static_cast<std::size_t>(streams.vertexCount) * 4U);
    streams.vertexWeights.reserve(static_cast<std::size_t>(streams.vertexCount) * 4U);

    std::unordered_map<int, std::vector<int>> jointsByBone;
    bool seeded = false;
    for (const auto& skin : plan.skinSources_) {
        std::vector<int> remap(skin.skeletonBones.size(), -1);
        if (!seeded) {
            streams.skeletonBones = skin.skeletonBones;
            streams.boneNames = skin.boneNames;
            streams.inverseBindMatrices = skin.inverseBindMatrices;
            for (std::size_t joint = 0; joint < skin.skeletonBones.size(); ++joint) {
                remap[joint] = static_cast<int>(joint);
                jointsByBone[skin.skeletonBones[joint]].push_back(remap[joint]);
            }
            seeded = true;
        } else {
            for (std::size_t joint = 0; joint < skin.skeletonBones.size(); ++joint) {
                auto&      candidates = jointsByBone[skin.skeletonBones[joint]];
                const auto match      = std::find_if(candidates.begin(), candidates.end(), [&](int used) {
                    return streams.inverseBindMatrices[static_cast<std::size_t>(used)] ==
                           skin.inverseBindMatrices[joint];
                });
                if (match != candidates.end()) {
                    remap[joint] = *match;
                    continue;
                }
                remap[joint] = static_cast<int>(streams.skeletonBones.size());
                candidates.push_back(remap[joint]);
                streams.skeletonBones.push_back(skin.skeletonBones[joint]);
                streams.boneNames.push_back(skin.boneNames[joint]);
                streams.inverseBindMatrices.push_back(skin.inverseBindMatrices[joint]);
            }
        }
        for (std::size_t influence = 0; influence < skin.vertexWeights.size(); ++influence) {
            const float weight = skin.vertexWeights[influence];
            const int sourceJoint = skin.vertexSkinJoints[influence];
            if (weight > 0.F && (sourceJoint < 0 || static_cast<std::size_t>(sourceJoint) >= remap.size()))
                return Result<void>::failure(Diagnostic::error(
                    DiagnosticCode::InvalidArgument, "Pcg skinned source influence references an invalid joint",
                    "procgen.animation.pcgSkinnedMesh"));
            streams.vertexSkinJoints.push_back(weight > 0.F ? remap[static_cast<std::size_t>(sourceJoint)] : -1);
            streams.vertexWeights.push_back(weight);
        }
    }
    auto skin = animation::AnimSkin::fromStreams(std::move(streams));
    if (!skin.ok()) return Result<void>::failure(skin.status());
    PcgSkinnedMeshResult candidate;
    candidate.mesh_ = std::move(combinedMesh);
    candidate.skin_ = std::move(skin).takeValue();
    output = std::move(candidate);
    return Result<void>::success();
}

}  // namespace eve::procgen_animation
