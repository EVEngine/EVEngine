#include "animation/CookedSkeletalAnimation.h"

#include "animation/AnimClipBinary.h"
#include "animation/AnimationBinaryReaderInternal.h"
#include "asset/RuntimeDefinition.h"

#include <algorithm>
#include <functional>
#include <stdexcept>
#include <string_view>

namespace eve::animation {

namespace {

const asset::RuntimeAssetChunk& requireChunk(const asset::RuntimeAssetPayload& payload, asset::EvpackChunkKind kind) {
    const asset::RuntimeAssetChunk* found = nullptr;
    for (const auto& chunk : payload.chunks) {
        if (chunk.kind != kind) continue;
        if (found) throw std::runtime_error("ambiguous cooked animation chunk");
        found = &chunk;
    }
    if (!found) throw std::runtime_error("missing cooked animation chunk");
    return *found;
}

Result<Value> readDefinition(const asset::RuntimeAssetPayload& payload) {
    return asset::decodeRuntimeDefinition(requireChunk(payload, asset::EvpackChunkKind::Definition).bytes);
}

std::string definitionString(const Value& definition, const char* key) {
    const auto* object = definition.getIf<Value::Object>();
    if (!object) throw std::runtime_error("invalid cooked animation definition");
    const auto it = object->find(key);
    if (it == object->end() || !it->second.isString()) throw std::runtime_error("missing animation definition field");
    return it->second.asString();
}

AnimSkinStreamData readSkinStreams(std::span<const std::byte> bytes, const AnimSkeleton& skeleton,
                                   const asset::CanonicalMeshData& mesh) {
    constexpr std::string_view magic("EVSKIN\0\1", 8);
    if (bytes.size() < 24 || std::memcmp(bytes.data(), magic.data(), magic.size()) != 0)
        throw std::runtime_error("unsupported cooked skin schema");
    detail::AnimationBinaryReader reader(bytes);
    reader.skip(magic.size());
    const auto vertices = reader.integer(), joints = reader.integer(), influences = reader.integer();
    const auto meshNode = reader.integer();
    if (vertices == 0 || mesh.positions.size() != static_cast<std::size_t>(vertices) * 3 || joints == 0 ||
        joints > 65535U || influences == 0 || influences % 4 ||
        meshNode >= static_cast<std::uint32_t>(skeleton.getBoneCount()))
        throw std::runtime_error("invalid cooked skin dimensions");
    const std::uint64_t rowBytes = std::uint64_t(influences) * 8;
    if (rowBytes > bytes.size() || vertices > bytes.size() / rowBytes)
        throw std::runtime_error("truncated cooked vertex influences");
    reader.require(static_cast<std::size_t>(joints) * 68 + static_cast<std::size_t>(vertices * rowBytes));
    AnimSkinStreamData streams;
    streams.vertexCount         = static_cast<int>(vertices);
    streams.topologyFingerprint = skeleton.topologyFingerprint();
    streams.bindPositions       = mesh.positions;
    streams.bindNormals         = mesh.normals;
    for (std::uint32_t i = 0; i < joints; ++i) {
        const auto bone = reader.integer();
        if (bone >= static_cast<std::uint32_t>(skeleton.getBoneCount()))
            throw std::runtime_error("cooked joint does not belong to the skeleton");
        streams.skeletonBones.push_back(static_cast<int>(bone));
        streams.boneNames.push_back(skeleton.getBoneName(static_cast<int>(bone)));
        auto& inverseBind = streams.inverseBindMatrices.emplace_back();
        for (auto& value : inverseBind) value = reader.number();
    }
    streams.vertexSkinJoints.reserve(static_cast<std::size_t>(vertices) * AnimSkin::kMaxInfluences);
    streams.vertexWeights.reserve(static_cast<std::size_t>(vertices) * AnimSkin::kMaxInfluences);
    std::vector<std::pair<float, int>> ranked;
    ranked.reserve(influences);
    for (std::uint32_t v = 0; v < vertices; ++v) {
        ranked.clear();
        for (std::uint32_t i = 0; i < influences; ++i) {
            const auto  joint  = reader.integer();
            const float weight = reader.number();
            if (joint >= joints || weight < 0.f) throw std::runtime_error("invalid cooked skin influence");
            if (weight > 0.f) ranked.emplace_back(weight, static_cast<int>(joint));
        }
        std::sort(ranked.begin(), ranked.end(), std::greater<>());
        ranked.resize(AnimSkin::kMaxInfluences, {0.f, -1});
        double sum = 0.;
        for (const auto& [weight, joint] : ranked) sum += weight;
        if (sum <= 0.) throw std::runtime_error("cooked vertex has no positive weights");
        for (const auto& [weight, joint] : ranked) {
            streams.vertexSkinJoints.push_back(joint);
            streams.vertexWeights.push_back(static_cast<float>(weight / sum));
        }
    }
    if (!reader.finished()) throw std::runtime_error("unexpected cooked skin data");
    return streams;
}

}  // namespace

Result<CookedSkeletalAnimation> loadCookedSkeletalAnimation(const asset::EvpackResourceReader& reader,
                                                            const AssetRef& clip, const std::optional<AssetRef>& skin,
                                                            const asset::EvpackCapabilities& capabilities) {
    constexpr std::uint64_t maximumAnimationBytes = 128U * 1024U * 1024U;
    using Output                                  = Result<CookedSkeletalAnimation>;
    try {
        auto clipPayload = reader.read(clip, "eve.animation-clip/1", capabilities, maximumAnimationBytes);
        if (!clipPayload) return Output::failure(clipPayload.status());
        auto definition = readDefinition(clipPayload.value());
        if (!definition) return Output::failure(definition.status());
        auto skeletonRef = AssetRef::parse(definitionString(definition.value(), "skeleton"));
        if (!skeletonRef) return Output::failure(skeletonRef.status());
        auto skeletonPayload = reader.read(skeletonRef.value(), "eve.skeleton/1", capabilities, maximumAnimationBytes);
        if (!skeletonPayload) return Output::failure(skeletonPayload.status());
        auto skeleton = decodeCookedSkeleton(
            std::as_bytes(std::span(requireChunk(skeletonPayload.value(), asset::EvpackChunkKind::Bulk).bytes)));
        if (!skeleton) return Output::failure(skeleton.status());
        CookedSkeletalAnimation output;
        output.skeleton = std::move(skeleton).takeValue();
        output.clip     = std::make_unique<AnimClip>();
        auto loaded     = loadCookedAnimationClip(
            *output.clip,
            std::as_bytes(std::span(requireChunk(clipPayload.value(), asset::EvpackChunkKind::Bulk).bytes)),
            *output.skeleton, definitionString(definition.value(), "name"));
        if (!loaded) return Output::failure(loaded.status());
        if (skin) {
            auto skinPayload = reader.read(*skin, "eve.skin/1", capabilities, maximumAnimationBytes);
            if (!skinPayload) return Output::failure(skinPayload.status());
            auto skinDefinition = readDefinition(skinPayload.value());
            if (!skinDefinition) return Output::failure(skinDefinition.status());
            auto skinSkeleton = AssetRef::parse(definitionString(skinDefinition.value(), "skeleton"));
            if (!skinSkeleton) return Output::failure(skinSkeleton.status());
            if (skinSkeleton.value() != skeletonRef.value())
                throw std::runtime_error("cooked skin and clip declare different skeletons");
            auto meshRef = AssetRef::parse(definitionString(skinDefinition.value(), "mesh"));
            if (!meshRef) return Output::failure(meshRef.status());
            const asset::CanonicalMeshLimits meshLimits;
            auto meshPayload = reader.read(meshRef.value(), "eve.mesh/3", capabilities, meshLimits.maximumDecodedBytes);
            if (!meshPayload && meshPayload.error()->code() == DiagnosticCode::TypeMismatch)
                meshPayload = reader.read(meshRef.value(), "eve.mesh/2", capabilities, meshLimits.maximumDecodedBytes);
            if (!meshPayload) return Output::failure(meshPayload.status());
            auto mesh = asset::decodeCanonicalMesh(
                requireChunk(meshPayload.value(), asset::EvpackChunkKind::Bulk).bytes, meshLimits);
            if (!mesh) return Output::failure(mesh.status());
            output.mesh  = std::move(mesh).takeValue();
            auto binding = AnimSkin::fromStreams(readSkinStreams(
                std::as_bytes(std::span(requireChunk(skinPayload.value(), asset::EvpackChunkKind::Bulk).bytes)),
                *output.skeleton, *output.mesh));
            if (!binding) return Output::failure(binding.status());
            output.skin = std::move(binding).takeValue();
        }
        return Output::success(std::move(output));
    } catch (const std::exception& error) {
        return Output::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, error.what(), "animation.cooked"));
    }
}

}  // namespace eve::animation
