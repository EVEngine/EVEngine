#include "physics/destruction/graphics/GeometryCollectionRenderer.h"

#include "common/Assert.h"
#include "graphics/Color.h"
#include "graphics/Graphics.h"
#include "graphics/Mesh.h"
#include "graphics/RenderSystem3D.h"
#include "physics/destruction/CollapseAnimation.h"
#include "physics/destruction/GeometryCollectionInstance.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace eve::physics {
namespace {

void appendBox(std::vector<float>& positions, std::vector<float>& normals, std::vector<float>& uv,
               std::vector<std::uint32_t>& indices, const glm::mat4& model, float hx, float hy, float hz) {
    struct Face {
        glm::vec3 n;
        glm::vec3 a, b, c, d;
    };
    const Face faces[] = {
        {{0, 0, 1}, {-hx, -hy, hz}, {hx, -hy, hz}, {hx, hy, hz}, {-hx, hy, hz}},
        {{0, 0, -1}, {hx, -hy, -hz}, {-hx, -hy, -hz}, {-hx, hy, -hz}, {hx, hy, -hz}},
        {{0, 1, 0}, {-hx, hy, hz}, {hx, hy, hz}, {hx, hy, -hz}, {-hx, hy, -hz}},
        {{0, -1, 0}, {-hx, -hy, -hz}, {hx, -hy, -hz}, {hx, -hy, hz}, {-hx, -hy, hz}},
        {{1, 0, 0}, {hx, -hy, hz}, {hx, -hy, -hz}, {hx, hy, -hz}, {hx, hy, hz}},
        {{-1, 0, 0}, {-hx, -hy, -hz}, {-hx, -hy, hz}, {-hx, hy, hz}, {-hx, hy, -hz}},
    };
    const float tex[8] = {0.f, 0.f, 1.f, 0.f, 1.f, 1.f, 0.f, 1.f};
    for (const auto& face : faces) {
        const std::uint32_t base = static_cast<std::uint32_t>(positions.size() / 3);
        const glm::vec3 corners[4] = {face.a, face.b, face.c, face.d};
        const glm::vec3 worldN = glm::normalize(glm::mat3(model) * face.n);
        for (int i = 0; i < 4; ++i) {
            const glm::vec4 world = model * glm::vec4(corners[i], 1.f);
            positions.insert(positions.end(), {world.x, world.y, world.z});
            normals.insert(normals.end(), {worldN.x, worldN.y, worldN.z});
            uv.insert(uv.end(), {tex[i * 2], tex[i * 2 + 1]});
        }
        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
}

glm::mat4 boneModel(const BonePresentation& bone) {
    const glm::dquat rotation(bone.rotW, bone.rotX, bone.rotY, bone.rotZ);
    glm::mat4 model = glm::translate(glm::mat4(1.f), glm::vec3(bone.worldX, bone.worldY, bone.worldZ));
    model *= glm::mat4_cast(glm::quat(glm::normalize(rotation)));
    return model;
}

Result<void> validateBox(const BonePresentation& bone) {
    const glm::dquat rotation(bone.rotW, bone.rotX, bone.rotY, bone.rotZ);
    const double     lengthSquared = glm::dot(rotation, rotation);
    const double     maximum       = (std::numeric_limits<float>::max)();
    const double     radius = std::hypot(double(bone.halfExtentX), double(bone.halfExtentY), double(bone.halfExtentZ));
    const double     center =
        std::max({std::abs(double(bone.worldX)), std::abs(double(bone.worldY)), std::abs(double(bone.worldZ))});
    if (!std::isfinite(bone.worldX) || !std::isfinite(bone.worldY) || !std::isfinite(bone.worldZ) ||
        !std::isfinite(lengthSquared) || lengthSquared <= 0.0 || !std::isfinite(radius) || radius > maximum - center)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "box pose exceeds finite world bounds", "geometry"));
    return Result<void>::success();
}

void clampColor(float& r, float& g, float& b, float& a) {
    r = std::clamp(r, 0.f, 1.f);
    g = std::clamp(g, 0.f, 1.f);
    b = std::clamp(b, 0.f, 1.f);
    a = std::clamp(a, 0.f, 1.f);
}

}  // namespace

GeometryCollectionRenderer::GeometryCollectionRenderer(GeometryCollectionInstance* instance) noexcept
    : instance_(instance), instanceLifetime_(instance ? instance->lifetimeWitness() : LifetimeWitness{}) {}

GeometryCollectionRenderer::~GeometryCollectionRenderer() {
    depthRegistration_.reset();
    graphics::RenderSystem3D::removeForwardExtraDrawer(forwardToken_);
    graphics::RenderSystem3D::removeShadowExtraDrawer(shadowToken_);
    releaseOwnedMeshes(meshOwner_);
}

void GeometryCollectionRenderer::setInstance(GeometryCollectionInstance* instance) {
    instance_ = instance;
    instanceLifetime_ = instance ? instance->lifetimeWitness() : LifetimeWitness{};
    invalidateSleepBatch(meshOwner_);
}

void GeometryCollectionRenderer::setExteriorColor(float r, float g, float b, float a) {
    exteriorR_ = r;
    exteriorG_ = g;
    exteriorB_ = b;
    exteriorA_ = a;
    clampColor(exteriorR_, exteriorG_, exteriorB_, exteriorA_);
}

void GeometryCollectionRenderer::setInteriorColor(float r, float g, float b, float a) {
    interiorR_ = r;
    interiorG_ = g;
    interiorB_ = b;
    interiorA_ = a;
    clampColor(interiorR_, interiorG_, interiorB_, interiorA_);
}

void GeometryCollectionRenderer::setSleepColor(float r, float g, float b, float a) {
    sleepR_ = r;
    sleepG_ = g;
    sleepB_ = b;
    sleepA_ = a;
    clampColor(sleepR_, sleepG_, sleepB_, sleepA_);
}

void GeometryCollectionRenderer::releaseOwnedMeshes(graphics::Graphics* graphics) {
    meshOwnerRetirement_.dispose();
    submitted_ = false;
    releaseFragmentMeshes(graphics);
    if (graphics) {
        if (sleepBatch_) {
            const bool released = graphics->releaseMesh(sleepBatch_);
            EV_ASSERT(released, "sleep mesh ownership changed");
            if (released) delete sleepBatch_;
        }
        if (unitBox_) {
            const bool released = graphics->releaseMesh(unitBox_);
            EV_ASSERT(released, "box mesh ownership changed");
            if (released) delete unitBox_;
        }
    }
    sleepBatch_ = nullptr;
    unitBox_ = nullptr;
    meshOwner_ = nullptr;
    sleepBatchRevision_.reset();
    sleepBatchBoneCount_ = 0;
}

void GeometryCollectionRenderer::invalidateSleepBatch(graphics::Graphics* graphics) {
    if (graphics && sleepBatch_) {
        const bool released = graphics->releaseMesh(sleepBatch_);
        EV_ASSERT(released, "sleep mesh ownership changed");
        if (released) delete sleepBatch_;
    }
    sleepBatch_ = nullptr;
    sleepBatchRevision_.reset();
    sleepBatchBoneCount_ = 0;
}

eve::Result<Subscription> GeometryCollectionRenderer::observeMeshOwner(graphics::Graphics& graphics) {
    try {
        return graphics.onResourcesRetiring([this, owner = &graphics] {
            if (meshOwner_ == owner) releaseOwnedMeshes(nullptr);
        });
    } catch (const std::exception& error) {
        return eve::Result<Subscription>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Failed, error.what(), "graphics"));
    }
}

eve::Result<void> GeometryCollectionRenderer::ensureUnitBox(graphics::Graphics& graphics) {
    const bool switchOwner = meshOwner_ != &graphics;
    if (!switchOwner && unitBox_) return eve::Result<void>::success();
    if (switchOwner && submitted_)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "render the queued frame before replacing fragment meshes", "geometry"));
    Subscription nextObservation;
    if (switchOwner) {
        auto observed = observeMeshOwner(graphics);
        if (!observed) return eve::Result<void>::failure(observed.status());
        nextObservation = std::move(observed).takeValue();
    }
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> uv;
    std::vector<std::uint32_t> indices;
    appendBox(positions, normals, uv, indices, glm::mat4(1.f), 1.f, 1.f, 1.f);
    auto* mesh =
        graphics.newMeshFromArrays(positions.data(), normals.data(), uv.data(), static_cast<int>(positions.size() / 3),
                                   indices.data(), static_cast<int>(indices.size()));
    if (!mesh)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Failed, "geometry-collection box mesh allocation failed", "mesh"));
    if (switchOwner) {
        releaseOwnedMeshes(meshOwner_);
        meshOwner_ = &graphics;
        meshOwnerRetirement_ = std::move(nextObservation);
    }
    unitBox_ = mesh;
    return eve::Result<void>::success();
}

eve::Result<void> GeometryCollectionRenderer::rebuildSleepBatch(graphics::Graphics& graphics) {
    const auto* instance = getInstance();
    if (!instance)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::StaleHandle, "geometry-collection renderer has no live instance", "instance"));
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> uv;
    std::vector<std::uint32_t> indices;
    int sleepCount = 0;
    for (int i = 0; i < instance->boneCount(); ++i) {
        auto presentation = instance->bonePresentation(i);
        if (!presentation) return eve::Result<void>::failure(presentation.status());
        if (presentation.value().state != BoneRuntimeState::Sleeping) continue;
        auto valid = validateBox(presentation.value());
        if (!valid) return valid;
        appendBox(positions, normals, uv, indices, boneModel(presentation.value()),
                  presentation.value().halfExtentX, presentation.value().halfExtentY,
                  presentation.value().halfExtentZ);
        ++sleepCount;
    }
    graphics::Mesh* nextBatch = nullptr;
    if (sleepCount > 0) {
        nextBatch = graphics.newMeshFromArrays(positions.data(), normals.data(), uv.data(),
                                               static_cast<int>(positions.size() / 3), indices.data(),
                                               static_cast<int>(indices.size()));
        if (!nextBatch)
            return eve::Result<void>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::Failed, "geometry-collection sleep batch mesh allocation failed", "mesh"));
        auto bounds = nextBatch->localBounds();
        if (!bounds) {
            const bool released = graphics.releaseMesh(nextBatch);
            EV_ASSERT(released, "candidate sleep mesh ownership changed");
            if (released) delete nextBatch;
            return eve::Result<void>::failure(bounds.status());
        }
    }
    invalidateSleepBatch(&graphics);
    sleepBatch_          = nextBatch;
    sleepBatchBoneCount_ = sleepCount;
    sleepBatchRevision_  = instance->sleepBatchRevision();
    return eve::Result<void>::success();
}

eve::Result<void> GeometryCollectionRenderer::draw(graphics::Graphics* graphics) {
    if (!graphics)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "geometry-collection draw requires Graphics", "graphics"));
    const auto* instance = getInstance();
    if (!instance)
        return eve::Result<void>::failure(
            eve::Diagnostic::error(instance_ ? eve::DiagnosticCode::StaleHandle : eve::DiagnosticCode::InvalidArgument,
                                   "geometry-collection renderer has no live instance", "instance"));
    if (!instance->hasLiveWorld())
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::StaleHandle, "geometry-collection world is gone", "world"));

    if (auto geometry = instance->fragmentGeometry()) {
        if (submitted_)
            return eve::Result<void>::failure(
                eve::Diagnostic::error(eve::DiagnosticCode::Conflict,
                                       "queued fragment poses are reserved for the next scene draw", "geometry"));
        if (preparedGeometry_ != geometry || meshOwner_ != graphics)
            return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::PreconditionViolation,
                                                                     "prepareInstance is required before mesh draws",
                                                                     "geometry"));
        poseScratch_.clear();
        for (int i = 0; i < instance->boneCount(); ++i) {
            auto pose = instance->bonePresentation(i);
            if (!pose) return eve::Result<void>::failure(pose.status());
            poseScratch_.push_back(pose.value());
        }
        auto updated = updateGeometry(*graphics);
        if (!updated) return updated;
        auto drawn = drawGeometry(*graphics);
        if (!drawn) return drawn;
        lastActiveDrawCount_ = instance->boneCount();
        lastSleepBatchCount_ = 0;
        return drawn;
    }
    auto preparedBox = ensureUnitBox(*graphics);
    if (!preparedBox) return preparedBox;

    if (sleepBatchRevision_ != instance->sleepBatchRevision()) {
        auto rebuilt = rebuildSleepBatch(*graphics);
        if (!rebuilt) return rebuilt;
    }

    poseScratch_.clear();
    for (int i = 0; i < instance->boneCount(); ++i) {
        auto presentation = instance->bonePresentation(i);
        if (!presentation) return eve::Result<void>::failure(presentation.status());
        const auto& bone = presentation.value();
        if (bone.state == BoneRuntimeState::Sleeping) continue;
        auto valid = validateBox(bone);
        if (!valid) return valid;
        poseScratch_.push_back(bone);
    }
    for (const auto& bone : poseScratch_) {
        glm::mat4 model = boneModel(bone);
        model = glm::scale(model, glm::vec3(bone.halfExtentX, bone.halfExtentY, bone.halfExtentZ));
        const bool detached = bone.state == BoneRuntimeState::Detached;
        const graphics::Color tint(detached ? interiorR_ : exteriorR_, detached ? interiorG_ : exteriorG_,
                                   detached ? interiorB_ : exteriorB_, detached ? interiorA_ : exteriorA_);
        graphics->drawMesh(unitBox_, model, nullptr, tint);
    }

    if (sleepBatch_) {
        graphics->drawMesh(sleepBatch_, glm::mat4(1.f), nullptr, graphics::Color(sleepR_, sleepG_, sleepB_, sleepA_));
    }
    lastActiveDrawCount_ = static_cast<int>(poseScratch_.size());
    lastSleepBatchCount_ = sleepBatchBoneCount_;
    return eve::Result<void>::success();
}

eve::Result<void> GeometryCollectionRenderer::drawAnimation(const CollapseAnimation& animation,
                                                            graphics::Graphics* graphics, float seconds, float offsetX,
                                                            float offsetY, float offsetZ) {
    if (!graphics || animation.boneCount() == 0 || !std::isfinite(seconds) || !std::isfinite(offsetX) ||
        !std::isfinite(offsetY) || !std::isfinite(offsetZ))
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument,
                                                                 "invalid animation draw arguments", "animation"));
    const auto geometry = animation.fragmentGeometry();
    if (geometry && submitted_)
        return eve::Result<void>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "queued fragment poses are reserved for the next scene draw", "geometry"));
    if (geometry && (preparedGeometry_ != geometry || meshOwner_ != graphics))
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::PreconditionViolation,
                                                                 "prepareAnimation is required before mesh playback",
                                                                 "geometry"));
    if (!geometry) {
        auto preparedBox = ensureUnitBox(*graphics);
        if (!preparedBox) return preparedBox;
    }
    poseScratch_.clear();
    for (int i = 0; i < animation.boneCount(); ++i) {
        auto sampled = animation.sample(seconds, i);
        if (!sampled) return eve::Result<void>::failure(sampled.status());
        auto bone = sampled.value();
        bone.worldX += offsetX;
        bone.worldY += offsetY;
        bone.worldZ += offsetZ;
        if (!geometry) {
            auto valid = validateBox(bone);
            if (!valid) return valid;
        }
        poseScratch_.push_back(bone);
    }
    if (geometry) {
        auto updated = updateGeometry(*graphics);
        if (!updated) return updated;
        return drawGeometry(*graphics);
    }
    for (const auto& bone : poseScratch_) {
        auto model = glm::scale(boneModel(bone), glm::vec3(bone.halfExtentX, bone.halfExtentY, bone.halfExtentZ));
        graphics->drawMesh(unitBox_, model, nullptr, graphics::Color(exteriorR_, exteriorG_, exteriorB_, exteriorA_));
    }
    return eve::Result<void>::success();
}
}  // namespace eve::physics
