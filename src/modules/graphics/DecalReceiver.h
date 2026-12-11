#pragma once

#include "common/Exception.h"

#include <cstdint>
#include <glm/gtc/packing.hpp>

namespace eve::graphics {

class Mesh;

/** @brief Receiver ID, selected LOD and borrowed pose mesh for the current view. */
struct DecalReceiverSample {
    uint16_t index = 0;
    int lod = 0;
    Mesh* poseMesh = nullptr;
};

/** @brief Exact G-buffer receivers for the meshes submitted for one object in this view. */
struct DecalReceiverView {
    DecalReceiverSample primary;
    DecalReceiverSample secondary;

    DecalReceiverView() = default;
    DecalReceiverView(uint16_t index, int lod = 0, Mesh* poseMesh = nullptr)
        : primary{index, lod, poseMesh} {}
    operator uint16_t() const { return primary.index; }
};

inline constexpr uint16_t kMaxDecalReceiverIndex = 2048;
inline constexpr uint8_t kDecalReceiverLayerCount = 8;
inline constexpr uint8_t kDisabledDecalReceiverLayer = kDecalReceiverLayerCount;
inline constexpr uint8_t kAllDecalReceiverLayers = 0xff;

/** @brief Encodes a view-local receiver and layer in the emissive attachment's half-float alpha.
 * Zero represents an unregistered receiver on layer zero. Other values use positive normal
 * half-float encodings, preserving all bits through an RGBA16F store and point sample.
 */
[[nodiscard]] inline float encodeDecalReceiver(uint16_t receiver, uint8_t layer) {
    if (receiver > kMaxDecalReceiverIndex || layer > kDisabledDecalReceiverLayer)
        throw Exception("G-buffer decal receiver or layer is out of range");
    const auto payload = uint16_t(receiver * 9u + layer);
    return payload == 0 ? 0.f : glm::unpackHalf1x16(uint16_t(0x400u + payload));
}

/** @brief Packs the projection's blend bit, exact target and layer mask into a numeric float. */
[[nodiscard]] inline uint32_t packDecalSelection(uint16_t receiver, uint8_t layerMask, int blendMode) {
    return (uint32_t(layerMask) << 13u) | (uint32_t(receiver) << 1u) | uint32_t(blendMode == 1);
}

}  // namespace eve::graphics
