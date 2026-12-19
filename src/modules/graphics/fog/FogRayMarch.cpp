#include "graphics/fog/FogRayMarch.h"
#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <type_traits>
#include <utility>
#include "common/Diagnostic.h"
#include "common/Status.h"
#include "graphics/AtmosphereVolume.h"
#include "graphics/Volumetric.h"
#include "graphics/fog/FogSystem.h"

// FogRayMarch.cpp
namespace eve::graphics::fog {
namespace {

[[nodiscard]] std::optional<FogRayInterval> intersectSlab(float origin, float dir, float minV, float maxV) {
    if (std::fabs(dir) < 1e-8f) {
        if (origin < minV || origin > maxV) return std::nullopt;
        return FogRayInterval{0.f, 1e6f};
    }
    float t0 = (minV - origin) / dir;
    float t1 = (maxV - origin) / dir;
    if (t0 > t1) std::swap(t0, t1);
    return FogRayInterval{t0, t1};
}

[[nodiscard]] std::optional<FogRayInterval> intersectRayAabb(const glm::vec3& o, const glm::vec3& d,
                                                             const glm::vec3& mn, const glm::vec3& mx) {
    auto sx = intersectSlab(o.x, d.x, mn.x, mx.x);
    auto sy = intersectSlab(o.y, d.y, mn.y, mx.y);
    auto sz = intersectSlab(o.z, d.z, mn.z, mx.z);
    if (!sx || !sy || !sz) return std::nullopt;
    const float tEnter = std::max({sx->tEnter, sy->tEnter, sz->tEnter, 0.f});
    const float tExit  = std::min({sx->tExit, sy->tExit, sz->tExit});
    if (tExit <= tEnter) return std::nullopt;
    return FogRayInterval{tEnter, tExit};
}

}  // namespace

std::optional<FogRayInterval> FogRayMarch::intersectBound(const glm::vec3& origin, const glm::vec3& direction,
                                                          const FogVolumeBound& bound) {
    const float len = glm::length(direction);
    if (!(len > 1e-8f)) return std::nullopt;
    const glm::vec3 d = direction / len;

    switch (bound.kind) {
        case FogVolumeBound::Kind::SkyShell: {
            // Ray vs sphere centered at origin xz / y=0 shell approximation.
            const glm::vec3 center(origin.x, 0.f, origin.z);
            const glm::vec3 oc   = origin - center;
            const float     b    = glm::dot(oc, d);
            const float     c    = glm::dot(oc, oc) - bound.skyRadius * bound.skyRadius;
            const float     disc = b * b - c;
            if (disc < 0.f) return std::nullopt;
            const float s      = std::sqrt(disc);
            const float t0     = -b - s;
            const float t1     = -b + s;
            const float tEnter = std::max(t0, 0.f);
            if (t1 <= tEnter) return std::nullopt;
            return FogRayInterval{tEnter, t1};
        }
        case FogVolumeBound::Kind::HeightLayer: {
            auto slab = intersectSlab(origin.y, d.y, bound.heightMin, bound.heightMax);
            if (!slab) return std::nullopt;
            const float tEnter = std::max(slab->tEnter, 0.f);
            if (slab->tExit <= tEnter) return std::nullopt;
            // Cap far distance so infinite rays remain bounded.
            return FogRayInterval{tEnter, std::min(slab->tExit, tEnter + 200.f)};
        }
        case FogVolumeBound::Kind::Obb: {
            // Transform ray into OBB local space, then AABB test.
            const glm::vec3 o = origin - bound.obbCenter;
            const glm::vec3 localO(glm::dot(o, bound.obbAxisX), glm::dot(o, bound.obbAxisY),
                                   glm::dot(o, bound.obbAxisZ));
            const glm::vec3 localD(glm::dot(d, bound.obbAxisX), glm::dot(d, bound.obbAxisY),
                                   glm::dot(d, bound.obbAxisZ));
            return intersectRayAabb(localO, localD, -bound.obbHalfExtents, bound.obbHalfExtents);
        }
    }
    return std::nullopt;
}

Result<FogRayResult> FogRayMarch::integrate(const FogDensityField& field, const FogProfile& profile,
                                            const glm::vec3& origin, const glm::vec3& direction,
                                            const FogVolumeBound& bound, const glm::vec3& lightDir,
                                            const glm::vec3& lightColor, float lightIntensity,
                                            const glm::vec3& skyAmbient, const glm::vec3& groundAmbient,
                                            int sampleCount, float sceneDepth, const BeerLightCache* beerCache) const {
    if (sampleCount < 1 || sampleCount > 256) {
        return Result<FogRayResult>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "sampleCount must be in [1,256]", "sampleCount", {}, "graphics.fog"));
    }
    const float dirLen = glm::length(direction);
    if (!(dirLen > 1e-8f)) {
        return Result<FogRayResult>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "direction must be non-zero", "direction", {}, "graphics.fog"));
    }
    const glm::vec3 dir      = direction / dirLen;
    auto            interval = intersectBound(origin, dir, bound);
    if (!interval) {
        FogRayResult empty;
        return Result<FogRayResult>::success(empty);
    }
    if (sceneDepth > 0.f) interval->tExit = std::min(interval->tExit, sceneDepth);
    if (!interval->valid()) {
        FogRayResult empty;
        return Result<FogRayResult>::success(empty);
    }

    const glm::vec3 unitLight = glm::length(lightDir) > 1e-6f ? glm::normalize(lightDir) : glm::vec3(0.f, 1.f, 0.f);
    const float     cosTheta  = glm::dot(-dir, unitLight);
    const float     phase    = profile.phase(cosTheta);

    FogRayResult result;
    float        T           = 1.f;
    const float  segLen      = interval->length() / static_cast<float>(sampleCount);

    for (int i = 0; i < sampleCount && T > 1e-4f; ++i) {
        const float     t       = interval->tEnter + (static_cast<float>(i) + 0.5f) * segLen;
        const glm::vec3 p       = origin + dir * t;
        const float     density = field.sampleDensity(p);
        const float     sigmaT  = profile.extinctionAt(density);
        const glm::vec3 sigmaS  = profile.scatteringAt(density);

        const float stepOptical = sigmaT * segLen;
        const float stepT       = std::exp(-stepOptical);

        float visibility = 1.f;
        if (beerCache && beerCache->valid()) {
            visibility = beerCache->sampleTransmittance(p);
        }
        const glm::vec3 ambient = profile.ambientRadiance(skyAmbient, groundAmbient, density);
        const glm::vec3 assist  = field.sampleLightAssist(p);
        const glm::vec3 Li      = lightColor * lightIntensity * visibility * phase + ambient + assist;
        // Front-to-back: in-scatter attenuated by current transmittance.
        const glm::vec3 scatter = sigmaS * Li * ((1.f - stepT) / std::max(sigmaT, 1e-6f));
        result.inScatter += T * scatter;
        T *= stepT;
        result.opticalDepth += stepOptical;
        ++result.samplesUsed;
    }

    result.transmittance = T;
    return Result<FogRayResult>::success(result);
}

}  // namespace eve::graphics::fog

// FogSystem.cpp
namespace eve::graphics::fog {
namespace {

constexpr int cacheSamplesPerCell = 6;

Result<glm::vec3> normalizedLight(const glm::vec3& direction, const glm::vec3& color, float intensity) {
    const float     length   = glm::length(direction);
    const glm::vec3 radiance = color * intensity;
    if (!std::isfinite(length) || !(length > 1e-6f) || !std::isfinite(intensity) || intensity < 0.f ||
        !std::isfinite(radiance.x) || !std::isfinite(radiance.y) || !std::isfinite(radiance.z)) {
        return Result<glm::vec3>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              "fog light requires a finite nonzero direction and finite radiance", "light"));
    }
    return Result<glm::vec3>::success(direction / length);
}

}  // namespace

Result<void> FogSystem::setQuality(FogQuality quality) {
    if (quality == quality_) return Result<void>::success(Status::success(StatusCode::NoOp));
    quality_ = quality;
    beerCache_.invalidate();
    return Result<void>::success();
}

Result<void> FogSystem::configureDomain(int simWidth, int simHeight, int simDepth, const FogWorldBounds& bounds,
                                        float fixedDt) {
    FogDensityField density;
    MacFluidGrid    fluid;
    auto            resized = density.resize(simWidth, simHeight, simDepth, bounds);
    if (!resized.ok()) return resized;
    auto configured = fluid.configure(density, fixedDt);
    if (!configured.ok()) return configured;

    static_assert(std::is_nothrow_move_assignable_v<MacFluidGrid>);
    density_.replaceDomain(std::move(density));
    fluid_ = std::move(fluid);
    beerCache_.invalidate();
    return Result<void>::success();
}

Result<void> FogSystem::seedHeightFog(float baseDensity, float baseHeight, float falloff, float curlScale,
                                      std::uint32_t seed) {
    auto seeded = density_.seedHeightBand(baseDensity, baseHeight, falloff, curlScale, seed);
    if (!seeded.ok()) return seeded;
    auto pulled = fluid_.pullDensity(density_);
    if (!pulled.ok()) return pulled;
    beerCache_.invalidate();
    return Result<void>::success();
}

Result<FogCflReport> FogSystem::stepSimulation(float dt) {
    const auto priorSteps = fluid_.stepCount();
    auto stepped = fluid_.step(dt, wind_, &interactor_, simTime_);
    if (!stepped.ok()) return stepped;
    if (fluid_.stepCount() != priorSteps) {
        auto pushed = fluid_.pushDensity(density_);
        if (!pushed.ok()) return Result<FogCflReport>::failure(pushed.status());
        beerCache_.invalidate();
    }
    simTime_ += dt;
    ++frameIndex_;
    return stepped;
}

Result<void> FogSystem::ensureBeerCache(const glm::vec3& lightDir, const glm::vec3& lightColor, float intensity) {
    auto direction = normalizedLight(lightDir, lightColor, intensity);
    if (!direction) return Result<void>::failure(direction.status());
    return prepareBeerCache(direction.value());
}

Result<void> FogSystem::prepareBeerCache(const glm::vec3& unitLightDirection) {
    const auto budget = budgetFor(quality_);
    if (!budget.beerLightCache) {
        return Result<void>::success(Status::success(StatusCode::NoOp));
    }
    if (beerCache_.matches(density_.revision(), profile_.extinctionPerDensity(), unitLightDirection,
                           cacheSamplesPerCell)) {
        return Result<void>::success(Status::success(StatusCode::NoOp));
    }
    return beerCache_.rebuild(density_, profile_, unitLightDirection, cacheSamplesPerCell);
}

Result<FogRayResult> FogSystem::marchRay(const glm::vec3& origin, const glm::vec3& direction,
                                         const FogVolumeBound& bound, const glm::vec3& lightDir,
                                         const glm::vec3& lightColor, float lightIntensity, const glm::vec3& skyAmbient,
                                         const glm::vec3& groundAmbient, float sceneDepth) const {
    auto lightDirection = normalizedLight(lightDir, lightColor, lightIntensity);
    if (!lightDirection) return Result<FogRayResult>::failure(lightDirection.status());
    const auto budget = budgetFor(quality_);
    const bool matchingCache =
        budget.beerLightCache && beerCache_.matches(density_.revision(), profile_.extinctionPerDensity(),
                                                    lightDirection.value(), cacheSamplesPerCell);
    return rayMarch_.integrate(density_, profile_, origin, direction, bound, lightDirection.value(), lightColor,
                               lightIntensity, skyAmbient, groundAmbient, budget.raySamples, sceneDepth,
                               matchingCache ? &beerCache_ : nullptr);
}

Result<FogSystem::FroxelRender> FogSystem::prepareFroxels(const FogQualityBudget& budget, const glm::mat4& invViewProj,
                                                          const glm::vec3& lightDir, const glm::vec3& lightColor,
                                                          float intensity) {
    if (density_.width() <= 0) {
        return Result<FroxelRender>::failure(
            Diagnostic::error(DiagnosticCode::PreconditionViolation, "density field is empty", "renderToFroxel"));
    }
    auto direction = normalizedLight(lightDir, lightColor, intensity);
    if (!direction) return Result<FroxelRender>::failure(direction.status());
    auto projection = FogFroxelBridge::prepareProjection(budget.froxelWidth, budget.froxelHeight, invViewProj);
    if (!projection) return Result<FroxelRender>::failure(projection.status());
    auto cache = prepareBeerCache(direction.value());
    if (!cache) return Result<FroxelRender>::failure(cache.status());
    return Result<FroxelRender>::success(
        {std::move(projection).takeValue(), direction.value(), lightColor * intensity});
}

int FogSystem::publishFroxels(AtmosphereVolume& volume, const FogQualityBudget& budget, const FroxelRender& ready) {
    const auto* cache = budget.beerLightCache ? &beerCache_ : nullptr;
    const int   injected =
        FogFroxelBridge::populate(volume, density_, profile_, ready.projection, budget.occupancySkip, cache);
    volume.integrate(ready.radiance, profile_.phase(glm::dot(ready.lightDirection, glm::vec3(0.f, 0.f, -1.f))));
    return injected;
}

Result<int> FogSystem::renderToFroxel(AtmosphereVolume& volume, const glm::mat4& invViewProj, const glm::vec3& lightDir,
                                      const glm::vec3& lightColor, float intensity) {
    const auto budget = budgetFor(quality_);
    const bool resize = volume.getWidth() != budget.froxelWidth || volume.getHeight() != budget.froxelHeight ||
                        volume.getDepth() != budget.froxelDepth;
    const float nearDistance = resize ? 0.1f : volume.getNearDistance();
    const float farDistance  = resize ? std::max(density_.bounds().size().z, 40.f) : volume.getFarDistance();
    if (!FogFroxelBridge::validDepthRange(nearDistance, farDistance)) {
        return Result<int>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                      "froxel depth range is not representable", "depthRange"));
    }
    auto ready = prepareFroxels(budget, invViewProj, lightDir, lightColor, intensity);
    if (!ready) return Result<int>::failure(ready.status());
    if (resize) {
        volume.resize(budget.froxelWidth, budget.froxelHeight, budget.froxelDepth);
        volume.setDepthRange(nearDistance, farDistance);
    } else {
        volume.clear();
    }
    return Result<int>::success(publishFroxels(volume, budget, ready.value()));
}

Result<int> FogSystem::injectToFroxel(AtmosphereVolume& volume, const glm::mat4& invViewProj) {
    if (volume.getWidth() <= 0 || density_.width() <= 0) {
        return Result<int>::failure(Diagnostic::error(DiagnosticCode::Failed, "froxel/density volumes are empty",
                                                      "injectToFroxel", {}, "graphics.fog"));
    }
    const auto budget = budgetFor(quality_);
    return froxelBridge_.inject(volume, density_, profile_, invViewProj, budget.occupancySkip);
}

Result<int> FogSystem::injectToVolumetric(Volumetric* volumetric) {
    if (!volumetric) {
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "volumetric is null", "volumetric", {}, "graphics.fog"));
    }
    AtmosphereVolume* volume = volumetric->getAtmosphereVolume();
    if (!volume) {
        return Result<int>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "volumetric has no AtmosphereVolume; call configureFroxelGrid first",
            "atmosphereVolume", {}, "graphics.fog"));
    }
    return injectToFroxel(*volume, volumetric->getInvViewProj());
}

Result<int> FogSystem::syncToVolumetric(Volumetric* volumetric, const glm::vec3& lightDir, const glm::vec3& lightColor,
                                        float intensity) {
    if (!volumetric) {
        return Result<int>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "volumetric is null", "volumetric", {}, "graphics.fog"));
    }
    AtmosphereVolume* volume = volumetric->getAtmosphereVolume();
    if (!volume) {
        return Result<int>::failure(Diagnostic::error(
            DiagnosticCode::Failed, "volumetric has no AtmosphereVolume; call configureFroxelGrid first",
            "atmosphereVolume", {}, "graphics.fog"));
    }

    const auto budget       = budgetFor(quality_);
    float      nearDistance = volume->getNearDistance();
    float      farDistance  = volume->getFarDistance();
    const bool validRange   = FogFroxelBridge::validDepthRange(nearDistance, farDistance);
    if (!validRange) {
        nearDistance = 0.1f;
        farDistance  = std::max(density_.bounds().size().z, 40.f);
    }
    if (!FogFroxelBridge::validDepthRange(nearDistance, farDistance)) {
        return Result<int>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                      "froxel depth range is not representable", "depthRange"));
    }
    auto ready = prepareFroxels(budget, volumetric->getInvViewProj(), lightDir, lightColor, intensity);
    if (!ready) return Result<int>::failure(ready.status());
    if (!validRange || volume->getWidth() != budget.froxelWidth || volume->getHeight() != budget.froxelHeight ||
        volume->getDepth() != budget.froxelDepth) {
        volumetric->configureFroxelGrid(budget.froxelWidth, budget.froxelHeight, budget.froxelDepth, nearDistance,
                                        farDistance);
    } else {
        volumetric->clearFroxelGrid();
    }
    return Result<int>::success(publishFroxels(*volume, budget, ready.value()));
}

Result<FogRayResult> FogSystem::integrateBeam(const AnalyticBeam& beam, const glm::vec3& origin,
                                              const glm::vec3& direction, float sceneDepth, float mediumDensity) const {
    const auto budget = budgetFor(quality_);
    return volLight_.integrate(beam, profile_, origin, direction, sceneDepth, budget.volLightSegments, mediumDensity);
}

Result<std::vector<DustParticle>> FogSystem::generateDust(int count, float turbulenceMeters, std::uint32_t seed) const {
    return dust_.generate(density_.bounds(), count, simTime_, turbulenceMeters, seed);
}

ContinuousArtOutput FogSystem::stylize(const FogRayResult& physical, float viewZ,
                                       float neighborOpacity) const noexcept {
    return art_.stylize(physical, viewZ, neighborOpacity);
}

}  // namespace eve::graphics::fog
