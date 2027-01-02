#pragma once
namespace eve::graphics::webgpu::detail {
// WebGPU texture row zero is at clip Y +1; AO and present share this layout.
inline constexpr float fullscreenQuadVertices[32] = {
    -1.f, -1.f, 1.f, 1.f, 1.f, 1.f, 0.f, 1.f, 1.f,  -1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f,
    1.f,  1.f,  1.f, 1.f, 1.f, 1.f, 1.f, 0.f, -1.f, 1.f,  1.f, 1.f, 1.f, 1.f, 0.f, 0.f,
};
}  // namespace eve::graphics::webgpu::detail
