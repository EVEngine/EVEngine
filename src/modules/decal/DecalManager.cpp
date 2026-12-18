#include "decal/DecalManager.h"

#include "graphics/Graphics.h"
#include "graphics/Mesh.h"
#include "graphics/RenderTransformProjection.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace eve::decal {

namespace {

/** @brief View-frustum planes (Gribb–Hartmann) for decal sphere culling. */
struct Frustum {
    glm::vec4 p[6]{};

    bool sphereVisible(const glm::vec3 &center, float radius) const {
        for (const auto &pl : p) {
            const float d = pl.x * center.x + pl.y * center.y + pl.z * center.z + pl.w;
            if (d < -radius) return false;
        }
        return true;
    }
};

Frustum extractFrustum(const glm::mat4 &m) {
    Frustum f;
    const glm::vec4 r0(m[0][0], m[1][0], m[2][0], m[3][0]);
    const glm::vec4 r1(m[0][1], m[1][1], m[2][1], m[3][1]);
    const glm::vec4 r2(m[0][2], m[1][2], m[2][2], m[3][2]);
    const glm::vec4 r3(m[0][3], m[1][3], m[2][3], m[3][3]);
    auto norm = [](glm::vec4 &v) {
        const float l = glm::length(glm::vec3(v));
        if (l > 1e-8f) v /= l;
    };
    f.p[0] = r3 + r0;  // left
    f.p[1] = r3 - r0;  // right
    f.p[2] = r3 + r1;  // bottom
    f.p[3] = r3 - r1;  // top
    f.p[4] = r2;       // near (Vulkan zero-to-one depth)
    f.p[5] = r3 - r2;  // far
    for (auto &pl : f.p) norm(pl);
    return f;
}

glm::mat4 decalModel(const DecalInstance &d) {
    glm::vec3 normal(d.nx, d.ny, d.nz);
    const float len = glm::length(normal);
    if (len < 1e-6f) normal = glm::vec3(0.f, 1.f, 0.f);
    else normal /= len;

    // Lift slightly along the normal to avoid z-fighting with the surface.
    glm::mat4 m = glm::translate(glm::mat4(1.f),
                                 glm::vec3(d.x, d.y, d.z) + normal * 0.008f);
    const glm::quat orient = glm::rotation(glm::vec3(0.f, 0.f, 1.f), normal);
    m *= glm::mat4_cast(orient);
    m = glm::rotate(m, d.yaw, glm::vec3(0.f, 0.f, 1.f));
    m = glm::scale(m, glm::vec3(d.size, d.size, d.depth));
    return m;
}

graphics::Renderable3D* resolveModel(ecs::EntityHandle handle) {
    if (handle.table != ecs::current()) return nullptr;
    return dynamic_cast<graphics::Renderable3D*>(ecs::try_get(handle));
}

bool invertibleAffine(const glm::mat4& matrix) {
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            if (!std::isfinite(matrix[column][row])) return false;
    const float determinant = glm::determinant(glm::mat3(matrix));
    return matrix[0].w == 0.f && matrix[1].w == 0.f && matrix[2].w == 0.f && matrix[3].w == 1.f &&
           std::isfinite(determinant) && determinant != 0.f;
}

}  // namespace

DecalManager &DecalManager::inst() {
    static DecalManager manager;
    return manager;
}

int DecalManager::limitFor(const std::string &kind) const {
    for (const auto &l : limits_) {
        if (l.kind == kind) return l.limit;
    }
    return 0;
}

int DecalManager::project(float x, float y, float z, float nx, float ny, float nz,
                          graphics::Texture *albedo, const std::string &kind, float size,
                          float depth, bool randomYaw, int seed, float fadeIn, float lifetime,
                          float fadeOut, float normalStrength, float roughnessStrength,
                          float metalStrength, float emissiveStrength) {
    const int limit = limitFor(kind);
    if (limit > 0) {
        int ofKind = 0;
        for (const auto &d : decals_) {
            if (d.kind == kind) ++ofKind;
        }
        while (ofKind >= limit) {
            // Evict the oldest instance of this kind.
            auto it = decals_.end();
            for (auto i = decals_.begin(); i != decals_.end(); ++i) {
                if (i->kind != kind) continue;
                if (it == decals_.end() || i->age > it->age) it = i;
            }
            if (it == decals_.end()) break;
            decals_.erase(it);
            --ofKind;
        }
    }

    DecalInstance d;
    d.id = nextId_++;
    d.creationId = d.id;
    d.x = x;
    d.y = y;
    d.z = z;
    d.nx = nx;
    d.ny = ny;
    d.nz = nz;
    d.yaw = randomYaw ? (seed != 0 ? float((seed * 2654435761u) % 6283u) / 1000.f
                                   : float(std::rand()) / float(RAND_MAX) * 6.28318f)
                      : 0.f;
    d.size = size > 0.f ? size : 0.5f;
    d.depth = depth > 0.f ? depth : 0.15f;
    d.lifetime = lifetime > 0.f ? lifetime : 0.f;
    d.fadeIn = fadeIn > 0.f ? fadeIn : 0.f;
    d.fadeOut = fadeOut > 0.f ? fadeOut : 0.f;
    d.albedo = albedo;
    d.normalStrength = normalStrength;
    d.roughnessStrength = roughnessStrength;
    d.metalStrength = metalStrength;
    d.emissiveStrength = emissiveStrength;
    d.kind = kind;
    decals_.push_back(d);
    return d.id;
}

bool DecalManager::remove(int id) {
    for (auto it = decals_.begin(); it != decals_.end(); ++it) {
        if (it->id == id) {
            decals_.erase(it);
            return true;
        }
    }
    return false;
}

bool DecalManager::contains(int id) const {
    for (const auto& d : decals_) {
        if (d.id == id) return true;
    }
    return false;
}

void DecalManager::clearAll() { decals_.clear(); }

int DecalManager::count() const { return int(decals_.size()); }

bool DecalManager::setStrength(int id, float normalStrength, float roughnessStrength,
                               float metalStrength, float emissiveStrength) {
    for (auto &d : decals_) {
        if (d.id != id) continue;
        d.normalStrength = normalStrength;
        d.roughnessStrength = roughnessStrength;
        d.metalStrength = metalStrength;
        d.emissiveStrength = emissiveStrength;
        return true;
    }
    return false;
}

bool DecalManager::setUvRect(int id, float x, float y, float w, float h) {
    for (auto &d : decals_) {
        if (d.id != id) continue;
        d.uvRect[0] = x;
        d.uvRect[1] = y;
        d.uvRect[2] = w;
        d.uvRect[3] = h;
        return true;
    }
    return false;
}

bool DecalManager::setTextures(int id, graphics::Texture *normal, graphics::Texture *params) {
    for (auto &d : decals_) {
        if (d.id != id) continue;
        d.normal = normal;
        d.params = params;
        return true;
    }
    return false;
}

bool DecalManager::setBlend(int id, const std::string &mode) {
    int blend = 0;
    if (mode == "add") blend = 1;
    else if (mode != "over" && !mode.empty()) return false;
    for (auto &d : decals_) {
        if (d.id != id) continue;
        d.blendMode = blend;
        return true;
    }
    return false;
}

DecalProjectionStatus DecalManager::setProjection(int id, const std::string &mode,
                                                  float blendSharpness) {
    int projection = 0;
    if (mode == "triplanar")
        projection = 1;
    else if (mode == "spherical")
        projection = 2;
    else if (mode == "world")
        projection = 3;
    else if (mode != "planar" && !mode.empty())
        return DecalProjectionStatus::InvalidMode;
    if (!std::isfinite(blendSharpness) || blendSharpness <= 0.f)
        return DecalProjectionStatus::InvalidSharpness;
    for (auto &d : decals_) {
        if (d.id != id) continue;
        d.projectionMode = projection;
        d.blendSharpness = blendSharpness;
        return DecalProjectionStatus::Applied;
    }
    return DecalProjectionStatus::UnknownId;
}

DecalParallaxStatus DecalManager::setParallax(int id, float scale, float minLayers,
                                              float maxLayers) {
    if (!std::isfinite(scale) || scale < 0.f || scale > 1.f)
        return DecalParallaxStatus::InvalidScale;
    if (!std::isfinite(minLayers) || !std::isfinite(maxLayers) || minLayers < 1.f ||
        maxLayers < minLayers || maxLayers > 64.f)
        return DecalParallaxStatus::InvalidLayers;
    for (auto &d : decals_) {
        if (d.id != id) continue;
        d.parallaxScale = scale;
        d.parallaxMinLayers = minLayers;
        d.parallaxMaxLayers = maxLayers;
        return DecalParallaxStatus::Applied;
    }
    return DecalParallaxStatus::UnknownId;
}

DecalEdgeFadeStatus DecalManager::setEdgeFade(int id, float width) {
    if (!std::isfinite(width) || width < 0.f || width > 0.49f)
        return DecalEdgeFadeStatus::InvalidWidth;
    for (auto &d : decals_) {
        if (d.id != id) continue;
        d.edgeFadeWidth = width;
        return DecalEdgeFadeStatus::Applied;
    }
    return DecalEdgeFadeStatus::UnknownId;
}

Result<void> DecalManager::attachToModel(int id, ecs::EntityHandle target) {
    const auto decal = std::find_if(decals_.begin(), decals_.end(),
                                  [id](const DecalInstance& instance) { return instance.id == id; });
    if (decal == decals_.end())
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::NotFound, "Decal id is not live", "id"));

    return configureModelAnchor(*decal, target);
}

bool DecalInstance::hasMeshLods() const {
    return std::any_of(meshLods.begin(), meshLods.end(), [](const auto* patch) { return patch != nullptr; });
}

Result<void> DecalManager::configureModelAnchor(DecalInstance& instance, ecs::EntityHandle target) {
    auto* model = resolveModel(target);
    if (!model)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::StaleHandle, "Expected a live Renderable3D in the active world", "target"));

    if (instance.meshPatch && instance.meshPatch->hasGpuSkinning() &&
        (!model->getMesh() || !model->getMesh()->hasGpuSkinning()))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::PreconditionViolation, "Skinned decal requires a skinned target mesh"));

    for (int lod = 0; lod < DecalInstance::kMeshLodCount; ++lod) {
        const auto* patch = instance.meshLods[lod];
        const auto& renderer = *model->meshRenderer();
        if (lod >= std::max(1, renderer.lodCount)) continue;
        auto* source = renderer.lodCount > 0 ? renderer.lodMeshes[lod] : model->getMesh();
        if (patch && patch->hasGpuSkinning() && (!source || !source->hasGpuSkinning()))
            return Result<void>::failure(Diagnostic::error(
                DiagnosticCode::PreconditionViolation, "Skinned decal requires a matching skinned target LOD"));
    }

    glm::mat4 worldProjection;
    if (instance.anchor) {
        auto* previous = resolveModel(instance.anchor->target);
        if (!previous)
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::StaleHandle, "Previous decal anchor is stale", "target"));
        worldProjection = graphics::detail::modelFromTransform(*previous->transform()) * instance.anchor->localProjection;
    } else {
        worldProjection = decalModel(instance);
    }
    const glm::mat4 modelWorld = graphics::detail::modelFromTransform(*model->transform());
    if (!invertibleAffine(modelWorld) || !invertibleAffine(worldProjection))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "Decal and model require finite invertible transforms"));

    const glm::mat3 inverseLinear = glm::inverse(glm::mat3(modelWorld));
    glm::mat4 localProjection(inverseLinear * glm::mat3(worldProjection));
    localProjection[3] = glm::vec4(inverseLinear *
                                   glm::vec3(worldProjection[3] - modelWorld[3]), 1.f);
    if (!invertibleAffine(localProjection))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "Model-local decal transform is out of range"));

    instance.anchor = DecalModelAnchor{target, localProjection};
    return Result<void>::success();
}

Result<void> DecalManager::setReceiverMask(int id, int mask) {
    if (mask < 0 || mask > graphics::kAllDecalReceiverLayers)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "Receiver mask must be between 0 and 255", "mask"));
    for (auto& decal : decals_) {
        if (decal.id != id) continue;
        decal.receiverMask = uint8_t(mask);
        return Result<void>::success();
    }
    return Result<void>::failure(Diagnostic::error(DiagnosticCode::NotFound, "Decal id is not live", "id"));
}

Result<void> DecalManager::setSortOrder(int id, int order) {
    for (auto& decal : decals_) {
        if (decal.id != id) continue;
        decal.sortOrder = order;
        return Result<void>::success();
    }
    return Result<void>::failure(Diagnostic::error(DiagnosticCode::NotFound, "Decal id is not live", "id"));
}

Result<void> DecalManager::setMeshDecal(int id, graphics::Mesh* patch) {
    const auto decal = std::find_if(decals_.begin(), decals_.end(),
                                   [id](const DecalInstance& instance) { return instance.id == id; });
    if (decal == decals_.end())
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::NotFound, "Decal id is not live", "id"));
    if (patch) {
        auto* target = decal->anchor ? resolveModel(decal->anchor->target) : nullptr;
        if (!target || !patch->gpuHandle)
            return Result<void>::failure(Diagnostic::error(
                DiagnosticCode::PreconditionViolation, "Mesh decal requires a live target and uploaded mesh"));
        if (patch->hasGpuSkinning() && (!target->getMesh() || !target->getMesh()->hasGpuSkinning()))
            return Result<void>::failure(Diagnostic::error(
                DiagnosticCode::PreconditionViolation, "Skinned decal requires a skinned target mesh"));
    }
    decal->meshPatch = patch;
    decal->meshLods.fill(nullptr);
    return Result<void>::success();
}

Result<void> DecalManager::setMeshDecalLod(int id, int lod, graphics::Mesh* patch) {
    const auto decal = std::find_if(decals_.begin(), decals_.end(),
                                   [id](const DecalInstance& instance) { return instance.id == id; });
    if (decal == decals_.end())
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::NotFound, "Decal id is not live", "id"));
    return configureMeshLod(*decal, lod, patch);
}

Result<void> DecalManager::configureMeshLod(DecalInstance& instance, int lod, graphics::Mesh* patch) {
    static_assert(DecalInstance::kMeshLodCount == graphics::Renderable3D::MeshRenderer::kMaxLodLevels);
    if (lod < 0 || lod >= DecalInstance::kMeshLodCount)
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "Decal LOD is out of range", "lod"));
    if (patch) {
        auto* target = instance.anchor ? resolveModel(instance.anchor->target) : nullptr;
        if (!target || !patch->gpuHandle)
            return Result<void>::failure(Diagnostic::error(
                DiagnosticCode::PreconditionViolation, "Mesh decal requires a live target and uploaded mesh"));
        const auto& renderer = *target->meshRenderer();
        if (patch->hasGpuSkinning() && lod < std::max(1, renderer.lodCount)) {
            auto* source = renderer.lodCount > 0 ? renderer.lodMeshes[lod] : target->getMesh();
            if (!source || !source->hasGpuSkinning())
                return Result<void>::failure(Diagnostic::error(
                    DiagnosticCode::PreconditionViolation, "Skinned decal requires a matching skinned target LOD"));
        }
        instance.meshPatch = nullptr;
    }
    instance.meshLods[lod] = patch;
    return Result<void>::success();
}

int DecalManager::replace(int previousId, DecalInstance candidate) {
    if ((candidate.meshPatch || candidate.hasMeshLods()) && !candidate.anchor) return 0;
    const float normalLength2 = candidate.nx * candidate.nx + candidate.ny * candidate.ny +
                                candidate.nz * candidate.nz;
    if (!std::isfinite(normalLength2) || normalLength2 <= 1e-12f ||
        !std::isfinite(candidate.size) || candidate.size <= 0.f ||
        !std::isfinite(candidate.depth) || candidate.depth <= 0.f ||
        candidate.blendMode < 0 || candidate.blendMode > 1 || candidate.projectionMode < 0 ||
        candidate.projectionMode > 3 || !std::isfinite(candidate.blendSharpness) ||
        candidate.blendSharpness <= 0.f || !std::isfinite(candidate.parallaxScale) ||
        candidate.parallaxScale < 0.f || candidate.parallaxScale > 1.f ||
        !std::isfinite(candidate.parallaxMinLayers) || !std::isfinite(candidate.parallaxMaxLayers) ||
        candidate.parallaxMinLayers < 1.f || candidate.parallaxMaxLayers < candidate.parallaxMinLayers ||
        candidate.parallaxMaxLayers > 64.f || !std::isfinite(candidate.edgeFadeWidth) ||
        candidate.edgeFadeWidth < 0.f || candidate.edgeFadeWidth > 0.49f)
        return 0;
    std::vector<DecalInstance> next = decals_;
    int creationId = nextId_;
    if (previousId != 0) {
        auto previous = std::find_if(next.begin(), next.end(),
            [previousId](const DecalInstance& decal) { return decal.id == previousId; });
        if (previous == next.end()) return 0;
        creationId = previous->creationId;
        next.erase(previous);
    }
    const int limit = limitFor(candidate.kind);
    if (limit > 0) {
        while (std::count_if(next.begin(), next.end(), [&](const DecalInstance& decal) {
                   return decal.kind == candidate.kind;
               }) >= limit) {
            auto oldest = next.end();
            for (auto it = next.begin(); it != next.end(); ++it)
                if (it->kind == candidate.kind &&
                    (oldest == next.end() || it->age > oldest->age)) oldest = it;
            if (oldest == next.end()) break;
            next.erase(oldest);
        }
    }
    candidate.id = nextId_++;
    candidate.creationId = creationId;
    candidate.age = 0.f;
    next.push_back(std::move(candidate));
    decals_.swap(next);
    return decals_.back().id;
}

void DecalManager::setLimit(const std::string &kind, int limit) {
    for (auto &l : limits_) {
        if (l.kind == kind) {
            l.limit = limit > 0 ? limit : 0;
            return;
        }
    }
    limits_.push_back({kind, limit > 0 ? limit : 0});
}

void DecalManager::update(float dt) {
    for (auto it = decals_.begin(); it != decals_.end();) {
        if (dt > 0.f) it->age += dt;
        const bool stale = it->anchor && !resolveModel(it->anchor->target);
        const bool expired =
            it->lifetime > 0.f && it->age >= it->lifetime + std::max(it->fadeOut, 0.f);
        if (stale || expired)
            it = decals_.erase(it);
        else
            ++it;
    }
}

void DecalManager::drawAll(graphics::Graphics &gfx, float eyeX, float eyeY, float eyeZ,
                           const glm::mat4 &viewProj, float aspect,
                           const std::function<graphics::DecalReceiverView(graphics::Renderable3D&)>& receiverFor) {
    (void)aspect;
    const Frustum frustum = extractFrustum(viewProj);
    const glm::vec3 eye(eyeX, eyeY, eyeZ);
    constexpr float kMaxDist = 80.f;
    constexpr float kMaxDistSq = kMaxDist * kMaxDist;
    const auto draw = [&](const DecalInstance& d) {
        if (!d.albedo || d.receiverMask == 0) return;
        glm::vec3 c(d.x, d.y, d.z);
        float radius = d.size * 1.25f;
        glm::mat4 projection;
        graphics::DecalReceiverView receivers;
        graphics::Mesh* legacyPose = nullptr;
        const bool indexed = d.hasMeshLods();
        const bool geometry = indexed || d.meshPatch;
        if (d.anchor) {
            auto* target = resolveModel(d.anchor->target);
            if (!target || !target->getVisible() || !receiverFor) return;
            receivers = receiverFor(*target);
            if (!receivers.primary.index) return;
            const auto model = graphics::detail::modelFromTransform(*target->transform());
            projection = geometry ? model : model * d.anchor->localProjection;
            if (!invertibleAffine(projection)) return;
            if (d.meshPatch) legacyPose = target->getMesh();
            if (!geometry) {
                c = glm::vec3(projection[3]);
                // Bound the transformed box even when the parent adds non-uniform scale or shear.
                radius = 0.5f * (glm::length(glm::vec3(projection[0])) + glm::length(glm::vec3(projection[1])) +
                                 glm::length(glm::vec3(projection[2])));
            }
        }
        if (!geometry) {
            const glm::vec3 toEye = c - eye;
            if (glm::dot(toEye, toEye) > kMaxDistSq || !frustum.sphereVisible(c, radius)) return;
        }
        float fade = 1.f;
        if (d.fadeIn > 0.f && d.age < d.fadeIn) fade = std::min(1.f, d.age / d.fadeIn);
        if (d.lifetime > 0.f) {
            const float outT = d.age - d.lifetime;
            if (outT >= 0.f) {
                const float span = std::max(d.fadeOut, 0.001f);
                fade *= std::max(0.f, 1.f - outT / span);
            }
        }
        if (fade <= 0.001f) return;
        const auto submit = [&](const graphics::DecalReceiverSample& sample) {
            auto* patch = d.meshPatch;
            if (indexed) {
                const int lod = std::max(0, sample.lod);
                if (lod >= DecalInstance::kMeshLodCount || !d.meshLods[lod]) return;
                patch = d.meshLods[lod];
            }
            auto* pose = indexed ? sample.poseMesh : legacyPose;
            gfx.drawDecal(d.anchor ? projection : decalModel(d), d.albedo, d.normal, d.params, d.uvRect, fade,
                          d.normalStrength, d.roughnessStrength, d.metalStrength, d.emissiveStrength,
                          d.blendMode, d.projectionMode, d.blendSharpness, d.parallaxScale,
                          d.parallaxMinLayers, d.parallaxMaxLayers, d.edgeFadeWidth, sample.index,
                          d.receiverMask, patch, pose);
        };
        submit(receivers.primary);
        if (receivers.secondary.index) submit(receivers.secondary);
    };

    const auto less = [](const DecalInstance& a, const DecalInstance& b) {
        return a.sortOrder == b.sortOrder ? a.creationId < b.creationId : a.sortOrder < b.sortOrder;
    };
    if (std::is_sorted(decals_.begin(), decals_.end(), less)) {
        for (const auto& decal : decals_) draw(decal);
        return;
    }

    // Keep instance storage in creation order for lifetime and quota logic.
    std::vector<const DecalInstance*> ordered;
    ordered.reserve(decals_.size());
    for (const auto& decal : decals_) ordered.push_back(&decal);
    std::sort(ordered.begin(), ordered.end(), [&](const auto* a, const auto* b) { return less(*a, *b); });
    for (const auto* decal : ordered) draw(*decal);
}

}  // namespace eve::decal
