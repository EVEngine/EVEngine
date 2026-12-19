#include "weather/SnowField.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace eve::weather {

namespace {

/** @brief Hermite 0→1 over [edge0, edge1] (clamped). */
float smoothstep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

/** @brief Deterministic per-cell hash in [0,1] for subtle albedo noise. */
float cellNoise(int x, int y) {
    const float v = std::sin(float(x) * 12.9898f + float(y) * 78.233f) * 43758.5453f;
    return v - std::floor(v);
}

int stampCell(double point, int dimension) {
    return static_cast<int>(std::clamp(std::floor(point), 0.0, static_cast<double>(dimension - 1)));
}

}  // namespace

SnowField::SnowField(int width, int height) {
    resize(width, height);
}

void SnowField::resize(int width, int height) {
    width  = std::max(width, 0);
    height = std::max(height, 0);
    if (width != 0 && static_cast<size_t>(height) > data_.max_size() / static_cast<size_t>(width))
        throw std::length_error("snow field exceeds representable grid size");
    data_.assign(static_cast<size_t>(width) * static_cast<size_t>(height), 0.f);
    width_  = width;
    height_ = height;
    dirty_ = true;
}

bool SnowField::inBounds(int x, int y) const {
    return x >= 0 && y >= 0 && x < width_ && y < height_;
}

void SnowField::fill(float v) {
    if (!std::isfinite(v)) return;
    const float c = clamp01(v);
    std::fill(data_.begin(), data_.end(), c);
    dirty_ = true;
}

void SnowField::setHeight(int x, int y, float h) {
    if (!inBounds(x, y) || !std::isfinite(h)) return;
    data_[size_t(y) * width_ + x] = clamp01(h);
    dirty_ = true;
}

float SnowField::height(int x, int y) const {
    if (!inBounds(x, y)) return 0.f;
    return data_[size_t(y) * width_ + x];
}

void SnowField::stampFootprint(float cx, float cz, float dirX, float dirZ, float radius,
                               float depth) {
    if (width_ <= 0 || height_ <= 0 || !std::isfinite(cx) || !std::isfinite(cz) || !std::isfinite(dirX) ||
        !std::isfinite(dirZ) || !std::isfinite(radius) || !std::isfinite(depth))
        return;

    const double len = std::sqrt(static_cast<double>(dirX) * dirX + static_cast<double>(dirZ) * dirZ);
    if (len < 1e-5f) {
        dirX = 1.f;
        dirZ = 0.f;
    } else {
        dirX = static_cast<float>(dirX / len);
        dirZ = static_cast<float>(dirZ / len);
    }

    const float r = std::max(radius, 0.25f);
    const float d = std::clamp(depth, 0.f, 1.f);
    const float across = r * 0.55f;  // footprints are longer than they are wide
    const double margin = static_cast<double>(r) * 1.25;
    const int    x0     = stampCell(cx - margin, width_);
    const int    x1     = stampCell(cx + margin, width_);
    const int    z0     = stampCell(cz - margin, height_);
    const int    z1     = stampCell(cz + margin, height_);

    for (int z = z0; z <= z1; ++z) {
        for (int x = x0; x <= x1; ++x) {
            const double dx    = static_cast<double>(x) - cx;
            const double dz    = static_cast<double>(z) - cz;
            const double along = (dx * dirX + dz * dirZ) / r;
            const double perp  = (-dx * dirZ + dz * dirX) / across;
            const double n     = std::sqrt(along * along + perp * perp);
            if (n > 1.2f) continue;

            // Flat-bottomed step profile: full depth out to ~72% of the
            // footprint, then steep walls rising to the surface. Reads much
            // clearer than a soft bowl once the mesh is smooth-shaded.
            const float normalized = static_cast<float>(n);
            const float depression = d * (1.f - smoothstep(0.72f, 1.f, normalized));
            // Kicked-snow mounds ringing the footprint: a per-cell hash makes
            // the raised rim lumpy (snow thrown to the side while walking),
            // instead of a perfect smooth ring.
            const float ring = smoothstep(0.72f, 1.f, normalized) * (1.f - smoothstep(1.f, 1.18f, normalized));
            const float rnd = 0.35f + 0.65f * cellNoise(x, z);
            const float rim = d * 0.5f * ring * rnd;
            float &cell = data_[size_t(z) * width_ + x];
            cell = clamp01(cell - depression + rim);
        }
    }
    dirty_ = true;
}

void SnowField::stampImpact(float cx, float cz, float radius, float depth) {
    if (width_ <= 0 || height_ <= 0 || !std::isfinite(cx) || !std::isfinite(cz) || !std::isfinite(radius) ||
        !std::isfinite(depth))
        return;

    const float r = std::max(radius, 0.25f);
    const float d = std::clamp(depth, 0.f, 1.f);
    const double margin = static_cast<double>(r) * 1.45;
    const int    x0     = stampCell(cx - margin, width_);
    const int    x1     = stampCell(cx + margin, width_);
    const int    z0     = stampCell(cz - margin, height_);
    const int    z1     = stampCell(cz + margin, height_);

    for (int z = z0; z <= z1; ++z) {
        for (int x = x0; x <= x1; ++x) {
            const double dx       = static_cast<double>(x) - cx;
            const double dz       = static_cast<double>(z) - cz;
            const double distance = std::sqrt(dx * dx + dz * dz) / r;
            if (distance > 1.45f) continue;
            const float n = static_cast<float>(distance);

            const float bowl = d * (1.f - n) * (1.f - n);
            // Random ejecta ring: snow thrown out of the crater piles up in
            // lumpy mounds around the rim (hash-randomized height per cell).
            const float ring = smoothstep(0.85f, 1.f, n) *
                               (1.f - smoothstep(1.f, 1.4f, n));
            const float rnd = 0.3f + 0.7f * cellNoise(x, z);
            const float rim = d * 0.75f * ring * rnd;
            float &cell = data_[size_t(z) * width_ + x];
            cell = clamp01(cell - bowl + rim);
        }
    }
    dirty_ = true;
}

void SnowField::addSnowfall(float amount) {
    if (!std::isfinite(amount) || amount <= 0.f || data_.empty()) return;
    for (float &v : data_) {
        v = std::min(1.f, v + amount);
    }
    dirty_ = true;
}

std::vector<uint8_t> SnowField::toHeightRGBA() const {
    std::vector<uint8_t> rgba(size_t(width_) * size_t(height_) * 4, 0);
    for (int z = 0; z < height_; ++z) {
        for (int x = 0; x < width_; ++x) {
            const float s = data_[size_t(z) * width_ + x];
            const size_t i = (size_t(z) * width_ + x) * 4;
            rgba[i + 0] = uint8_t(std::clamp(s * 255.f, 0.f, 255.f) + 0.5f);
            rgba[i + 1] = 0;
            rgba[i + 2] = 0;
            rgba[i + 3] = 255;
        }
    }
    return rgba;
}

std::vector<uint8_t> SnowField::toAlbedoRGBA() const {
    constexpr float kSnow[3] = {0.93f, 0.96f, 1.00f};    // cool white
    constexpr float kGround[3] = {0.36f, 0.30f, 0.24f};  // dark soil
    std::vector<uint8_t> rgba(size_t(width_) * size_t(height_) * 4, 0);
    for (int z = 0; z < height_; ++z) {
        for (int x = 0; x < width_; ++x) {
            const float s = data_[size_t(z) * width_ + x];
            // Compression changes the snow's shade, not its material. Soil
            // appears only when almost all of the snow layer is removed.
            const float     cover      = smoothstep(0.015f, 0.14f, s);
            const float     powder     = smoothstep(0.18f, 0.85f, s);
            constexpr float kPacked[3] = {0.76f, 0.84f, 0.94f};
            const float     n          = (cellNoise(x, z) - 0.5f) * 0.012f;
            const size_t i = (size_t(z) * width_ + x) * 4;
            for (int c = 0; c < 3; ++c) {
                const float snow = kPacked[c] + (kSnow[c] - kPacked[c]) * powder;
                const float v    = kGround[c] + (snow - kGround[c]) * cover + n;
                rgba[i + c] = uint8_t(std::clamp(v * 255.f, 0.f, 255.f) + 0.5f);
            }
            rgba[i + 3] = 255;
        }
    }
    return rgba;
}

std::vector<uint8_t> SnowField::toNormalRGBA() const {
    constexpr float kStrength = 9.f;
    std::vector<uint8_t> rgba(size_t(width_) * size_t(height_) * 4, 0);
    if (width_ <= 0 || height_ <= 0) return rgba;
    auto sample = [&](int x, int z) -> float {
        x = std::clamp(x, 0, width_ - 1);
        z = std::clamp(z, 0, height_ - 1);
        return data_[size_t(z) * width_ + x];
    };
    for (int z = 0; z < height_; ++z) {
        for (int x = 0; x < width_; ++x) {
            const float dhdu = (sample(x + 1, z) - sample(x - 1, z)) * 0.5f * kStrength;
            const float dhdv = (sample(x, z + 1) - sample(x, z - 1)) * 0.5f * kStrength;
            const float len = std::sqrt(dhdu * dhdu + dhdv * dhdv + 1.f);
            const float nx = -dhdu / len;
            const float ny = -dhdv / len;
            const float nz = 1.f / len;
            const size_t i = (size_t(z) * width_ + x) * 4;
            rgba[i + 0] = uint8_t(std::clamp((nx * 0.5f + 0.5f) * 255.f, 0.f, 255.f) + 0.5f);
            rgba[i + 1] = uint8_t(std::clamp((ny * 0.5f + 0.5f) * 255.f, 0.f, 255.f) + 0.5f);
            rgba[i + 2] = uint8_t(std::clamp((nz * 0.5f + 0.5f) * 255.f, 0.f, 255.f) + 0.5f);
            rgba[i + 3] = 255;
        }
    }
    return rgba;
}

float SnowField::clamp01(float v) {
    return std::clamp(v, 0.f, 1.f);
}

}  // namespace eve::weather
