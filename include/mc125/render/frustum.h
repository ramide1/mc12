#pragma once

#include "mc125/render/renderer.h"

#include <array>
#include <cmath>

namespace mc125::render {

// Normalized plane in ax + by + cz + d >= 0 half-space form.
struct frustum_plane {
    float a{0.0F};
    float b{0.0F};
    float c{0.0F};
    float d{0.0F};
};

// Six inward-facing clip planes extracted from a column-major view-projection matrix.
struct view_frustum {
    std::array<frustum_plane, 6> planes{};
};

[[nodiscard]] inline frustum_plane normalize_plane(float a, float b, float c, float d) noexcept {
    const float len = std::sqrt(a * a + b * b + c * c);
    if (len <= 1e-6F) {
        return frustum_plane{};
    }
    const float inv = 1.0F / len;
    return frustum_plane{a * inv, b * inv, c * inv, d * inv};
}

// Gribb-Hartmann frustum extraction for OpenGL column-major mat4 (m[col * 4 + row]).
[[nodiscard]] inline view_frustum extract_frustum(const mat4& vp) noexcept {
    auto row = [&vp](std::size_t r) noexcept -> std::array<float, 4> {
        return {vp[r], vp[4U + r], vp[8U + r], vp[12U + r]};
    };
    const auto r0 = row(0U);
    const auto r1 = row(1U);
    const auto r2 = row(2U);
    const auto r3 = row(3U);

    view_frustum f;
    f.planes[0] = normalize_plane(r3[0] + r0[0], r3[1] + r0[1], r3[2] + r0[2], r3[3] + r0[3]); // left
    f.planes[1] = normalize_plane(r3[0] - r0[0], r3[1] - r0[1], r3[2] - r0[2], r3[3] - r0[3]); // right
    f.planes[2] = normalize_plane(r3[0] + r1[0], r3[1] + r1[1], r3[2] + r1[2], r3[3] + r1[3]); // bottom
    f.planes[3] = normalize_plane(r3[0] - r1[0], r3[1] - r1[1], r3[2] - r1[2], r3[3] - r1[3]); // top
    f.planes[4] = normalize_plane(r3[0] + r2[0], r3[1] + r2[1], r3[2] + r2[2], r3[3] + r2[3]); // near
    f.planes[5] = normalize_plane(r3[0] - r2[0], r3[1] - r2[1], r3[2] - r2[2], r3[3] - r2[3]); // far
    return f;
}

// Conservative positive-vertex AABB visibility test against all 6 frustum planes.
[[nodiscard]] inline bool is_aabb_visible(const view_frustum& f,
                                          float min_x, float min_y, float min_z,
                                          float max_x, float max_y, float max_z) noexcept {
    for (const auto& p : f.planes) {
        const float px = (p.a >= 0.0F) ? max_x : min_x;
        const float py = (p.b >= 0.0F) ? max_y : min_y;
        const float pz = (p.c >= 0.0F) ? max_z : min_z;
        if (p.a * px + p.b * py + p.c * pz + p.d < 0.0F) {
            return false;
        }
    }
    return true;
}

}  // namespace mc125::render
