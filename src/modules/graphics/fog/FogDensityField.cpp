#include "graphics/fog/FogDensityField.h"
#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <limits>
#include <type_traits>
#include <utility>
#include "common/Diagnostic.h"
#include "graphics/AtmosphereVolume.h"
#include "graphics/fog/FogFroxelBridge.h"
#include "graphics/fog/FogInteractor.h"
#include "graphics/fog/FogProfile.h"
#include "graphics/fog/MacFluidGrid.h"

// FogDensityField.cpp
namespace eve::graphics::fog {
namespace {

[[nodiscard]] bool finitePosition(const glm::vec3& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

[[nodiscard]] float hash31(int x, int y, int z, std::uint32_t seed) noexcept {
    std::uint32_t n = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(y) * 668265263u +
                      static_cast<std::uint32_t>(z) * 2147483647u + seed * 1013904223u;
    n = (n ^ (n >> 13)) * 1274126177u;
    n ^= n >> 16;
    return static_cast<float>(n & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

}  // namespace

Result<void> FogDensityField::resize(int width, int height, int depth, const FogWorldBounds& bounds) {
    if (width < 2 || height < 2 || depth < 2 || width > 256 || height > 256 || depth > 256) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "density field dimensions must be in [2,256]", "size", {},
                                                       "graphics.fog"));
    }
    const glm::vec3 size = bounds.maximum - bounds.minimum;
    if (!(size.x > 0.f && size.y > 0.f && size.z > 0.f) || !std::isfinite(size.x) || !std::isfinite(size.y) ||
        !std::isfinite(size.z)) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "world bounds must be finite with positive extent", "bounds", {},
                                                       "graphics.fog"));
    }

    const glm::vec3 cellSize = size / glm::vec3(width, height, depth);
    if (!(cellSize.x > 0.f && cellSize.y > 0.f && cellSize.z > 0.f)) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "density cell size is not representable", "bounds"));
    }
    width_    = width;
    height_   = height;
    depth_    = depth;
    bounds_   = bounds;
    cellSize_ = cellSize;
    const std::size_t count =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * static_cast<std::size_t>(depth);
    density_.assign(count, 0.f);
    curl_.assign(count, glm::vec3(0.f));
    lightAssist_.assign(count, glm::vec3(0.f));
    ++revision_;
    return Result<void>::success();
}

void FogDensityField::replaceDomain(FogDensityField&& ready) noexcept {
    static_assert(std::is_nothrow_move_assignable_v<FogDensityField>);
    ready.revision_ = revision_ + 1;
    *this           = std::move(ready);
}

void FogDensityField::replaceDensity(std::span<const float> density) noexcept {
    std::copy(density.begin(), density.end(), density_.begin());
    ++revision_;
}

void FogDensityField::clear() {
    std::fill(density_.begin(), density_.end(), 0.f);
    std::fill(curl_.begin(), curl_.end(), glm::vec3(0.f));
    std::fill(lightAssist_.begin(), lightAssist_.end(), glm::vec3(0.f));
    ++revision_;
}

std::size_t FogDensityField::index(int x, int y, int z) const noexcept {
    x = std::clamp(x, 0, std::max(width_ - 1, 0));
    y = std::clamp(y, 0, std::max(height_ - 1, 0));
    z = std::clamp(z, 0, std::max(depth_ - 1, 0));
    return (static_cast<std::size_t>(z) * static_cast<std::size_t>(height_) + static_cast<std::size_t>(y)) *
               static_cast<std::size_t>(width_) +
           static_cast<std::size_t>(x);
}

glm::vec3 FogDensityField::cellCenter(int x, int y, int z) const noexcept {
    return bounds_.minimum + glm::vec3((static_cast<float>(x) + 0.5f) * cellSize_.x,
                                       (static_cast<float>(y) + 0.5f) * cellSize_.y,
                                       (static_cast<float>(z) + 0.5f) * cellSize_.z);
}

void FogDensityField::setDensity(int x, int y, int z, float density) {
    if (density_.empty()) return;
    density_[index(x, y, z)] = std::max(density, 0.f);
    ++revision_;
}

float FogDensityField::densityAt(int x, int y, int z) const noexcept {
    if (density_.empty()) return 0.f;
    return density_[index(x, y, z)];
}

void FogDensityField::setCurlVelocity(int x, int y, int z, const glm::vec3& velocity) {
    if (curl_.empty()) return;
    curl_[index(x, y, z)] = velocity;
    ++revision_;
}

glm::vec3 FogDensityField::curlVelocityAt(int x, int y, int z) const noexcept {
    if (curl_.empty()) return {};
    return curl_[index(x, y, z)];
}

void FogDensityField::setLightAssist(int x, int y, int z, const glm::vec3& assist) {
    if (lightAssist_.empty()) return;
    lightAssist_[index(x, y, z)] = assist;
    ++revision_;
}

glm::vec3 FogDensityField::lightAssistAt(int x, int y, int z) const noexcept {
    if (lightAssist_.empty()) return {};
    return lightAssist_[index(x, y, z)];
}

template <class T>
T FogDensityField::sampleBand(const std::vector<T>& band, const glm::vec3& world) const noexcept {
    const glm::vec3 local = (world - bounds_.minimum) / cellSize_ - glm::vec3(0.5f);
    const glm::ivec3 lastCell(width_ - 1, height_ - 1, depth_ - 1);
    const glm::vec3  position = glm::clamp(local, glm::vec3(0.f), glm::vec3(lastCell));
    const glm::ivec3 low(position);
    const glm::ivec3 high      = glm::min(low + glm::ivec3(1), lastCell);
    const glm::vec3  fraction  = position - glm::vec3(low);
    const auto       lerp      = [](const T& a, const T& b, float t) { return a + (b - a) * t; };
    const auto       sampleRow = [&](int y, int z) {
        return lerp(band[index(low.x, y, z)], band[index(high.x, y, z)], fraction.x);
    };
    const auto samplePlane = [&](int z) { return lerp(sampleRow(low.y, z), sampleRow(high.y, z), fraction.y); };
    return lerp(samplePlane(low.z), samplePlane(high.z), fraction.z);
}

float FogDensityField::sampleDensity(const glm::vec3& world) const noexcept {
    if (density_.empty() || !finitePosition(world)) return 0.f;
    if (!bounds_.contains(world)) {
        // Preserve clamped samples within one cell of the domain.
        const glm::vec3 nearest = glm::clamp(world, bounds_.minimum, bounds_.maximum);
        if (glm::length(world - nearest) > cellSize_.x) return 0.f;
    }
    return sampleBand(density_, world);
}

glm::vec3 FogDensityField::sampleCurlVelocity(const glm::vec3& world) const noexcept {
    if (curl_.empty() || !finitePosition(world)) return {};
    return sampleBand(curl_, world);
}

glm::vec3 FogDensityField::sampleLightAssist(const glm::vec3& world) const noexcept {
    if (lightAssist_.empty() || !finitePosition(world)) return {};
    return sampleBand(lightAssist_, world);
}

Result<void> FogDensityField::seedHeightBand(float baseDensity, float baseHeight, float falloff, float curlScale,
                                             std::uint32_t seed) {
    if (density_.empty()) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Failed, "density field is not allocated", "resize", {}, "graphics.fog"));
    }
    if (!std::isfinite(baseDensity) || baseDensity < 0.f || !std::isfinite(baseHeight) || !std::isfinite(falloff) ||
        falloff < 0.f || !std::isfinite(curlScale)) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              "height-band parameters must be finite, with nonnegative density and falloff",
                              "seedHeightBand", {}, "graphics.fog"));
    }

    for (int z = 0; z < depth_; ++z) {
        for (int y = 0; y < height_; ++y) {
            for (int x = 0; x < width_; ++x) {
                const glm::vec3 p = cellCenter(x, y, z);
                const double    h = std::max(static_cast<double>(p.y) - baseHeight, 0.0);
                float           d = baseDensity * static_cast<float>(std::exp(-falloff * h));
                const float     n = 0.65f + 0.35f * hash31(x, y, z, seed);
                d *= n;
                const auto cell = index(x, y, z);
                density_[cell]  = d;

                // Analytic curl-noise style assist: divergence-free on average.
                const float     a = hash31(x + 17, y, z, seed) * 6.2831853f;
                const float     b = hash31(x, y + 31, z, seed) * 6.2831853f;
                const glm::vec3 curl(curlScale * std::sin(a) * std::cos(b), curlScale * 0.35f * std::sin(a + b),
                                     curlScale * std::cos(a) * std::sin(b));
                curl_[cell] = curl;
            }
        }
    }
    ++revision_;
    return Result<void>::success();
}

bool FogDensityField::isOccupied(int x, int y, int z, float threshold) const noexcept {
    return densityAt(x, y, z) > threshold;
}

std::span<const float> FogDensityField::densitySpan() const noexcept { return density_; }

}  // namespace eve::graphics::fog

// FogFroxelBridge.cpp
namespace eve::graphics::fog {
bool FogFroxelBridge::validDepthRange(float nearDistance, float farDistance) noexcept {
    return nearDistance > 0.f && farDistance > nearDistance && std::isfinite(farDistance / nearDistance);
}

Result<FogFroxelBridge::Projection> FogFroxelBridge::prepareProjection(int width, int height,
                                                                       const glm::mat4& invViewProj) {
    if (width <= 0 || height <= 0) {
        return Result<Projection>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "froxel projection has no columns", "projection"));
    }
    Projection columns;
    columns.reserve(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    for (int y = 0; y < height; ++y) {
        const float ndcY = ((static_cast<float>(y) + 0.5f) / static_cast<float>(height)) * 2.f - 1.f;
        for (int x = 0; x < width; ++x) {
            const float     ndcX  = ((static_cast<float>(x) + 0.5f) / static_cast<float>(width)) * 2.f - 1.f;
            const glm::vec4 nearH = invViewProj * glm::vec4(ndcX, ndcY, 0.f, 1.f);
            const glm::vec4 farH  = invViewProj * glm::vec4(ndcX, ndcY, 1.f, 1.f);
            if (std::isfinite(nearH.w) && std::isfinite(farH.w) && nearH.w != 0.f && farH.w != 0.f &&
                std::signbit(nearH.w) == std::signbit(farH.w)) {
                const glm::vec3 nearPoint = glm::vec3(nearH) / nearH.w;
                const glm::vec3 farPoint  = glm::vec3(farH) / farH.w;
                if (finitePosition(nearPoint) && finitePosition(farPoint)) {
                    columns.push_back({nearPoint, farPoint});
                    continue;
                }
            }
            return Result<Projection>::failure(Diagnostic::error(
                DiagnosticCode::InvalidArgument, "froxel projection has a nonfinite or singular ray", "invViewProj"));
        }
    }
    return Result<Projection>::success(std::move(columns));
}

Result<int> FogFroxelBridge::inject(AtmosphereVolume& volume, const FogDensityField& field, const FogProfile& profile,
                                    const glm::mat4& invViewProj, bool occupancySkip) {
    if (volume.getDepth() <= 0 || field.width() <= 0) {
        return Result<int>::failure(Diagnostic::error(DiagnosticCode::Failed, "froxel/density volumes are empty",
                                                      "inject", {}, "graphics.fog"));
    }
    if (!validDepthRange(volume.getNearDistance(), volume.getFarDistance())) {
        return Result<int>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                      "froxel depth range is not representable", "depthRange"));
    }
    auto projection = prepareProjection(volume.getWidth(), volume.getHeight(), invViewProj);
    if (!projection) return Result<int>::failure(projection.status());
    return Result<int>::success(populate(volume, field, profile, projection.value(), occupancySkip, nullptr));
}

int FogFroxelBridge::populate(AtmosphereVolume& volume, const FogDensityField& field, const FogProfile& profile,
                              const Projection& projection, bool occupancySkip, const BeerLightCache* beerCache) {
    const float nearDistance = volume.getNearDistance();
    const float span         = std::max(volume.getFarDistance() - nearDistance, 1e-6f);
    int written = 0;
    for (int z = 0; z < volume.getDepth(); ++z) {
        const float depth01     = (volume.sliceDistance(z) - nearDistance) / span;
        std::size_t columnIndex = 0;
        for (int y = 0; y < volume.getHeight(); ++y) {
            for (int x = 0; x < volume.getWidth(); ++x) {
                const auto&     column = projection[columnIndex++];
                const glm::vec3 world  = glm::mix(column.nearPoint, column.farPoint, depth01);
                if (beerCache) volume.setLightVisibility(x, y, z, beerCache->sampleTransmittance(world));
                const float density = field.sampleDensity(world);
                if (occupancySkip && density < 1e-4f) continue;
                auto& froxel = volume.at(x, y, z);
                froxel.extinction += profile.extinctionAt(density);
                froxel.scattering += profile.scatteringAt(density);
                froxel.anisotropy = profile.anisotropy();
                froxel.emissive += field.sampleLightAssist(world);
                ++written;
            }
        }
    }
    return written;
}

}  // namespace eve::graphics::fog

// FogInteractor.cpp
namespace eve::graphics::fog {
namespace {

[[nodiscard]] bool finiteVec(const glm::vec3& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

}  // namespace

Result<void> FogInteractor::setProxies(std::vector<FogSolidProxy> proxies) {
    for (std::size_t i = 0; i < proxies.size(); ++i) {
        const auto& p = proxies[i];
        if (!finiteVec(p.position) || !finiteVec(p.velocity) || !finiteVec(p.extents) || !finiteVec(p.axis) ||
            !finiteVec(p.axisX) || !finiteVec(p.axisY) || !finiteVec(p.axisZ)) {
            return Result<void>::failure(Diagnostic::error(
                DiagnosticCode::InvalidArgument, "proxy vectors must be finite", "proxies", {}, "graphics.fog"));
        }
        if (p.extents.x <= 0.f || p.extents.y <= 0.f || p.extents.z <= 0.f) {
            return Result<void>::failure(Diagnostic::error(
                DiagnosticCode::InvalidArgument, "proxy extents must be positive", "extents", {}, "graphics.fog"));
        }
        if (!std::isfinite(p.drag) || p.drag < 0.f || p.drag > 1.f || !std::isfinite(p.wakeStrength) ||
            p.wakeStrength < 0.f) {
            return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                           "drag must be in [0,1] and wakeStrength >= 0", "drag", {},
                                                           "graphics.fog"));
        }
    }
    proxies_ = std::move(proxies);
    return Result<void>::success();
}

const FogSolidProxy& FogInteractor::proxyAt(std::size_t index) const { return proxies_.at(index); }

float FogInteractor::signedDistance(const FogSolidProxy& proxy, const glm::vec3& world) const noexcept {
    switch (proxy.shape) {
        case FogProxyShape::Sphere: {
            return glm::length(world - proxy.position) - proxy.extents.x;
        }
        case FogProxyShape::Capsule: {
            const glm::vec3 a  = proxy.position - proxy.axis;
            const glm::vec3 b  = proxy.position + proxy.axis;
            const glm::vec3 pa = world - a;
            const glm::vec3 ba = b - a;
            const float     h  = std::clamp(glm::dot(pa, ba) / std::max(glm::dot(ba, ba), 1e-8f), 0.f, 1.f);
            return glm::length(pa - ba * h) - proxy.extents.x;
        }
        case FogProxyShape::Obb: {
            const glm::vec3 d = world - proxy.position;
            const glm::vec3 local(glm::dot(d, proxy.axisX), glm::dot(d, proxy.axisY), glm::dot(d, proxy.axisZ));
            const glm::vec3 q = glm::abs(local) - proxy.extents;
            return glm::length(glm::max(q, glm::vec3(0.f))) + std::min(std::max(q.x, std::max(q.y, q.z)), 0.f);
        }
    }
    return 1.f;
}

bool FogInteractor::isSolidWorld(const glm::vec3& world) const noexcept {
    for (const auto& p : proxies_) {
        if (!p.enabled) continue;
        if (signedDistance(p, world) <= 0.f) return true;
    }
    return false;
}

Result<void> FogInteractor::applyToGrid(MacFluidGrid& grid, float dt) const {
    if (!std::isfinite(dt) || dt < 0.f) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "dt must be finite and >= 0", "dt", {}, "graphics.fog"));
    }
    if (grid.width() <= 0) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::Failed, "MAC grid is empty", "grid", {}, "graphics.fog"));
    }

    const FogWorldBounds& bounds = grid.bounds_;
    const glm::vec3       cell   = grid.cellSize_;

    std::fill(grid.solid_.begin(), grid.solid_.end(), 0);

    for (int z = 0; z < grid.depth_; ++z) {
        for (int y = 0; y < grid.height_; ++y) {
            for (int x = 0; x < grid.width_; ++x) {
                const glm::vec3 world =
                    bounds.minimum + glm::vec3((x + 0.5f) * cell.x, (y + 0.5f) * cell.y, (z + 0.5f) * cell.z);
                if (!isSolidWorld(world)) continue;
                grid.solid_[grid.cellIndex(x, y, z)] = 1;
                grid.setDensity(x, y, z, 0.f);
            }
        }
    }

    // Zero velocity into solid faces.
    for (int z = 0; z < grid.depth_; ++z) {
        for (int y = 0; y < grid.height_; ++y) {
            for (int i = 0; i <= grid.width_; ++i) {
                const bool leftSolid  = i > 0 && grid.solid_[grid.cellIndex(i - 1, y, z)];
                const bool rightSolid = i < grid.width_ && grid.solid_[grid.cellIndex(i, y, z)];
                if (leftSolid || rightSolid) grid.u_[grid.uIndex(i, y, z)] = 0.f;
            }
        }
    }
    for (int z = 0; z < grid.depth_; ++z) {
        for (int j = 0; j <= grid.height_; ++j) {
            for (int x = 0; x < grid.width_; ++x) {
                const bool downSolid = j > 0 && grid.solid_[grid.cellIndex(x, j - 1, z)];
                const bool upSolid   = j < grid.height_ && grid.solid_[grid.cellIndex(x, j, z)];
                if (downSolid || upSolid) grid.v_[grid.vIndex(x, j, z)] = 0.f;
            }
        }
    }
    for (int k = 0; k <= grid.depth_; ++k) {
        for (int y = 0; y < grid.height_; ++y) {
            for (int x = 0; x < grid.width_; ++x) {
                const bool backSolid  = k > 0 && grid.solid_[grid.cellIndex(x, y, k - 1)];
                const bool frontSolid = k < grid.depth_ && grid.solid_[grid.cellIndex(x, y, k)];
                if (backSolid || frontSolid) grid.w_[grid.wIndex(x, y, k)] = 0.f;
            }
        }
    }
    return Result<void>::success();
}

glm::vec3 FogInteractor::clipAdvection(const glm::vec3& startLocal, const glm::vec3& deltaLocal,
                                       const FogWorldBounds& bounds, const glm::vec3& cellSize) const noexcept {
    const glm::vec3 destination = startLocal + deltaLocal;
    if (!finitePosition(destination)) return startLocal;
    if (proxies_.empty()) return destination;

    const float len = glm::length(deltaLocal);
    if (len < 1e-8f) return startLocal;

    const double sampleCount = std::ceil(static_cast<double>(len) * 2.0);
    if (!std::isfinite(sampleCount) || sampleCount > std::numeric_limits<int>::max()) return startLocal;
    const int       steps = std::max(1, static_cast<int>(sampleCount));
    const glm::vec3 step  = deltaLocal / static_cast<float>(steps);
    glm::vec3       p     = startLocal;
    for (int i = 0; i < steps; ++i) {
        const glm::vec3 next  = p + step;
        const glm::vec3 world = bounds.minimum + glm::vec3((next.x + 0.5f) * cellSize.x, (next.y + 0.5f) * cellSize.y,
                                                           (next.z + 0.5f) * cellSize.z);
        if (isSolidWorld(world)) return p;
        p = next;
    }
    return p;
}

}  // namespace eve::graphics::fog

// FogProfile.cpp
namespace eve::graphics::fog {
namespace {

[[nodiscard]] bool finiteVec3(const glm::vec3& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

[[nodiscard]] float henyeyGreenstein(float g, float cosTheta) noexcept {
    const float g2      = g * g;
    const float denom   = 1.f + g2 - 2.f * g * cosTheta;
    const float denom32 = denom * std::sqrt(std::max(denom, 1e-8f));
    return (1.f - g2) / (4.f * 3.14159265f * std::max(denom32, 1e-8f));
}

}  // namespace

Result<void> FogProfile::configure(float extinctionPerDensity, const glm::vec3& albedo, float ambientOcclusion,
                                   float ambientUp, float ambientDown, float anisotropy) {
    if (!std::isfinite(extinctionPerDensity) || extinctionPerDensity < 0.f) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "extinctionPerDensity must be finite and >= 0",
                                                       "extinctionPerDensity", {}, "graphics.fog"));
    }
    if (!finiteVec3(albedo) || albedo.x < 0.f || albedo.y < 0.f || albedo.z < 0.f || albedo.x > 1.f || albedo.y > 1.f ||
        albedo.z > 1.f) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "albedo components must be finite and in [0,1]", "albedo", {},
                                                       "graphics.fog"));
    }
    auto in01 = [](float v) { return std::isfinite(v) && v >= 0.f && v <= 1.f; };
    if (!in01(ambientOcclusion) || !in01(ambientUp) || !in01(ambientDown)) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "ambient terms must be finite and in [0,1]", "ambient", {},
                                                       "graphics.fog"));
    }
    if (!std::isfinite(anisotropy) || anisotropy < -0.99f || anisotropy > 0.99f) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "anisotropy must be finite and in [-0.99,0.99]", "anisotropy",
                                                       {}, "graphics.fog"));
    }

    extinctionPerDensity_ = extinctionPerDensity;
    albedo_               = albedo;
    ambientOcclusion_     = ambientOcclusion;
    ambientUp_            = ambientUp;
    ambientDown_          = ambientDown;
    anisotropy_           = anisotropy;
    return Result<void>::success();
}

float FogProfile::extinctionAt(float density) const noexcept { return extinctionPerDensity_ * std::max(density, 0.f); }

glm::vec3 FogProfile::scatteringAt(float density) const noexcept { return albedo_ * extinctionAt(density); }

float FogProfile::phase(float cosTheta) const noexcept {
    const float c = std::clamp(cosTheta, -1.f, 1.f);
    const float g = anisotropy_;
    // Dual-lobe: forward HG + mild isotropic back lobe for ambient fill.
    return 0.85f * henyeyGreenstein(g, c) + 0.15f * henyeyGreenstein(-0.25f * g, c);
}

glm::vec3 FogProfile::ambientRadiance(const glm::vec3& skyUp, const glm::vec3& groundDown,
                                      float density) const noexcept {
    const float ao = 1.f - ambientOcclusion_ * std::clamp(density, 0.f, 1.f);
    return ao * (ambientUp_ * skyUp + ambientDown_ * groundDown);
}

}  // namespace eve::graphics::fog
