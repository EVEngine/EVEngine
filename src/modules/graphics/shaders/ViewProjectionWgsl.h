#pragma once

#include <array>
#include <cstddef>

namespace eve::graphics::shaders {

/** @brief Recover the projection using adjugate rows from the homogeneous matrix columns.
 * The camera supplies an invertible inverse view-projection matrix. */
inline constexpr char kInverseViewProjectionWgsl[] = R"wgsl(
fn view_projection(m: mat4x4f) -> mat4x4f {
    let a = m[0].xyz;
    let b = m[1].xyz;
    let c = m[2].xyz;
    let d = m[3].xyz;
    let x = m[0].w;
    let y = m[1].w;
    let z = m[2].w;
    let w = m[3].w;
    let s = cross(a, b);
    let t = cross(c, d);
    let u = a * y - b * x;
    let v = c * w - d * z;
    let inverseDeterminant = 1.0 / (dot(s, v) + dot(t, u));
    let rows = mat4x4f(
        vec4f(cross(b, v) + t * y, -dot(b, t)),
        vec4f(cross(v, a) - t * x,  dot(a, t)),
        vec4f(cross(d, u) + s * w, -dot(d, s)),
        vec4f(cross(u, c) - s * z,  dot(c, s))
    );
    return transpose(rows) * inverseDeterminant;
}
)wgsl";

/** @brief Compose a common WGSL block at compile time, including its NUL terminator. */
template <std::size_t N>
constexpr auto prependViewProjection(const char (&source)[N]) {
    std::array<char, sizeof(kInverseViewProjectionWgsl) + N - 1> output{};
    constexpr auto                                               prefixSize = sizeof(kInverseViewProjectionWgsl) - 1;
    for (std::size_t i = 0; i < prefixSize; ++i) output[i] = kInverseViewProjectionWgsl[i];
    for (std::size_t i = 0; i < N; ++i) output[prefixSize + i] = source[i];
    return output;
}

}  // namespace eve::graphics::shaders
