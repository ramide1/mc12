#include "mc125/render/mob_models.h"

#include <array>
#include <cmath>
#include <cstdint>

namespace mc125::render {
namespace {

struct rgb {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;
};

struct box_part {
    float cx;
    float cy;
    float cz;
    float sx;
    float sy;
    float sz;
    float pitch_rad;
    rgb color;
};

void append_box(chunk_mesh& mesh, const box_part& part,
                float ox, float oy, float oz, float yaw_rad) {
    const float hx = part.sx * 0.5F;
    const float hy = part.sy * 0.5F;
    const float hz = part.sz * 0.5F;

    const float cy = std::cos(yaw_rad);
    const float sy = std::sin(yaw_rad);
    const float cp = std::cos(part.pitch_rad);
    const float sp = std::sin(part.pitch_rad);

    auto transform = [&](float lx, float ly, float lz) -> std::array<float, 3> {
        // Rotate around local X (limb swing / head pitch)
        const float px = lx;
        const float py = ly * cp - lz * sp;
        const float pz = ly * sp + lz * cp;
        // Translate to part center
        const float tx = px + part.cx;
        const float ty = py + part.cy;
        const float tz = pz + part.cz;
        // Rotate around mob Y (yaw) and translate to world pos
        const float rx = tx * cy - tz * sy;
        const float rz = tx * sy + tz * cy;
        return {ox + rx, oy + ty, oz + rz};
    };

    constexpr std::array<std::array<std::array<float, 3>, 4>, 6> unit_faces{{
        {{{-1, -1, -1}, {-1, -1,  1}, {-1,  1,  1}, {-1,  1, -1}}},  // -X
        {{{ 1, -1,  1}, { 1, -1, -1}, { 1,  1, -1}, { 1,  1,  1}}},  // +X
        {{{-1, -1, -1}, { 1, -1, -1}, { 1, -1,  1}, {-1, -1,  1}}},  // -Y
        {{{-1,  1,  1}, { 1,  1,  1}, { 1,  1, -1}, {-1,  1, -1}}},  // +Y
        {{{ 1, -1, -1}, {-1, -1, -1}, {-1,  1, -1}, { 1,  1, -1}}},  // -Z
        {{{-1, -1,  1}, { 1, -1,  1}, { 1,  1,  1}, {-1,  1,  1}}},  // +Z
    }};
    constexpr std::array<std::uint8_t, 6> face_shades{{153U, 153U, 128U, 255U, 204U, 204U}};

    for (std::size_t fi = 0; fi < 6U; ++fi) {
        const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
        for (std::size_t vi = 0; vi < 4U; ++vi) {
            const auto& c = unit_faces[fi][vi];
            const auto p = transform(c[0] * hx, c[1] * hy, c[2] * hz);
            const float u = (vi == 1U || vi == 2U) ? 1.0F : 0.0F;
            const float v = (vi == 2U || vi == 3U) ? 0.0F : 1.0F;
            mesh.vertices.push_back(chunk_vertex{
                p[0], p[1], p[2], u, v, 0U, 15U, face_shades[fi],
                part.color.r, part.color.g, part.color.b, 255U});
        }
        mesh.indices.push_back(base + 0U);
        mesh.indices.push_back(base + 1U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 0U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 3U);
    }
}

void build_biped(chunk_mesh& mesh, const world::passive_mob& mob, float yaw_rad, float swing,
                 rgb head_col, rgb body_col, rgb leg_col) {
    const float ox = static_cast<float>(mob.x);
    const float oy = static_cast<float>(mob.y);
    const float oz = static_cast<float>(mob.z);
    // Legs (2)
    append_box(mesh, {-0.125F, 0.375F, 0.0F, 0.25F, 0.75F, 0.25F,  swing, leg_col}, ox, oy, oz, yaw_rad);
    append_box(mesh, { 0.125F, 0.375F, 0.0F, 0.25F, 0.75F, 0.25F, -swing, leg_col}, ox, oy, oz, yaw_rad);
    // Torso (1)
    append_box(mesh, {0.0F, 1.125F, 0.0F, 0.5F, 0.75F, 0.25F, 0.0F, body_col}, ox, oy, oz, yaw_rad);
    // Arms (2)
    append_box(mesh, {-0.375F, 1.125F, 0.0F, 0.25F, 0.75F, 0.25F, -swing, body_col}, ox, oy, oz, yaw_rad);
    append_box(mesh, { 0.375F, 1.125F, 0.0F, 0.25F, 0.75F, 0.25F,  swing, body_col}, ox, oy, oz, yaw_rad);
    // Head (1)
    append_box(mesh, {0.0F, 1.75F, 0.0F, 0.5F, 0.5F, 0.5F, 0.0F, head_col}, ox, oy, oz, yaw_rad);
}

void build_quadruped(chunk_mesh& mesh, const world::passive_mob& mob, float yaw_rad, float swing,
                     rgb head_col, rgb body_col, rgb leg_col, float body_y, float leg_h) {
    const float ox = static_cast<float>(mob.x);
    const float oy = static_cast<float>(mob.y);
    const float oz = static_cast<float>(mob.z);
    // 4 legs
    append_box(mesh, {-0.2F, leg_h * 0.5F, -0.35F, 0.22F, leg_h, 0.22F,  swing, leg_col}, ox, oy, oz, yaw_rad);
    append_box(mesh, { 0.2F, leg_h * 0.5F, -0.35F, 0.22F, leg_h, 0.22F, -swing, leg_col}, ox, oy, oz, yaw_rad);
    append_box(mesh, {-0.2F, leg_h * 0.5F,  0.35F, 0.22F, leg_h, 0.22F, -swing, leg_col}, ox, oy, oz, yaw_rad);
    append_box(mesh, { 0.2F, leg_h * 0.5F,  0.35F, 0.22F, leg_h, 0.22F,  swing, leg_col}, ox, oy, oz, yaw_rad);
    // Body
    append_box(mesh, {0.0F, body_y, 0.0F, 0.6F, 0.5F, 0.95F, 0.0F, body_col}, ox, oy, oz, yaw_rad);
    // Head
    append_box(mesh, {0.0F, body_y + 0.15F, 0.65F, 0.45F, 0.45F, 0.45F, 0.0F, head_col}, ox, oy, oz, yaw_rad);
}

}  // namespace

chunk_mesh build_mob_mesh(const world::passive_mob& mob, float walk_phase) {
    chunk_mesh mesh;
    constexpr float k_deg_to_rad = 3.14159265358979323846F / 180.0F;
    const float yaw_rad = mob.yaw_deg * k_deg_to_rad;
    const float moving = (std::hypot(mob.vx, mob.vz) > 0.005) ? 1.0F : 0.0F;
    const float swing = std::sin(walk_phase) * 0.45F * moving;

    const float ox = static_cast<float>(mob.x);
    const float oy = static_cast<float>(mob.y);
    const float oz = static_cast<float>(mob.z);

    switch (mob.type) {
        case world::mob_type::pig:
            build_quadruped(mesh, mob, yaw_rad, swing,
                            {240, 165, 165}, {235, 155, 155}, {225, 145, 145}, 0.55F, 0.35F);
            break;
        case world::mob_type::sheep:
            build_quadruped(mesh, mob, yaw_rad, swing,
                            {220, 210, 200}, {245, 245, 245}, {210, 195, 180}, 0.85F, 0.6F);
            break;
        case world::mob_type::cow:
            build_quadruped(mesh, mob, yaw_rad, swing,
                            {95, 70, 50}, {85, 62, 42}, {75, 55, 38}, 0.9F, 0.65F);
            break;
        case world::mob_type::chicken:
            // Legs, body, head
            append_box(mesh, {-0.1F, 0.15F, 0.0F, 0.06F, 0.3F, 0.06F,  swing, {220, 180, 60}}, ox, oy, oz, yaw_rad);
            append_box(mesh, { 0.1F, 0.15F, 0.0F, 0.06F, 0.3F, 0.06F, -swing, {220, 180, 60}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.45F, 0.0F, 0.38F, 0.32F, 0.46F, 0.0F, {245, 245, 245}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.72F, 0.22F, 0.24F, 0.28F, 0.24F, 0.0F, {245, 245, 245}}, ox, oy, oz, yaw_rad);
            break;
        case world::mob_type::creeper:
            // 4 short legs, tall torso, head
            append_box(mesh, {-0.14F, 0.2F, -0.18F, 0.25F, 0.4F, 0.25F,  swing, {60, 165, 60}}, ox, oy, oz, yaw_rad);
            append_box(mesh, { 0.14F, 0.2F, -0.18F, 0.25F, 0.4F, 0.25F, -swing, {60, 165, 60}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {-0.14F, 0.2F,  0.18F, 0.25F, 0.4F, 0.25F, -swing, {60, 165, 60}}, ox, oy, oz, yaw_rad);
            append_box(mesh, { 0.14F, 0.2F,  0.18F, 0.25F, 0.4F, 0.25F,  swing, {60, 165, 60}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.85F, 0.0F, 0.5F, 0.9F, 0.28F, 0.0F, {70, 185, 70}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 1.55F, 0.0F, 0.5F, 0.5F, 0.5F, 0.0F, {80, 200, 80}}, ox, oy, oz, yaw_rad);
            break;
        case world::mob_type::skeleton:
            build_biped(mesh, mob, yaw_rad, swing, {220, 220, 215}, {200, 200, 195}, {190, 190, 185});
            break;
        case world::mob_type::zombie:
            build_biped(mesh, mob, yaw_rad, swing, {90, 150, 85}, {55, 130, 145}, {60, 75, 130});
            break;
        case world::mob_type::spider:
            // Head, thorax, abdomen + 8 legs
            append_box(mesh, {0.0F, 0.35F, 0.0F, 0.45F, 0.35F, 0.45F, 0.0F, {45, 40, 40}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.42F, -0.55F, 0.65F, 0.5F, 0.65F, 0.0F, {38, 35, 35}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.38F, 0.45F, 0.48F, 0.42F, 0.48F, 0.0F, {65, 30, 30}}, ox, oy, oz, yaw_rad);
            for (int i = 0; i < 4; ++i) {
                const float zoff = -0.25F + static_cast<float>(i) * 0.16F;
                const float ls = ((i & 1) == 0) ? swing : -swing;
                append_box(mesh, {-0.55F, 0.25F, zoff, 0.55F, 0.12F, 0.12F,  ls, {35, 32, 32}}, ox, oy, oz, yaw_rad);
                append_box(mesh, { 0.55F, 0.25F, zoff, 0.55F, 0.12F, 0.12F, -ls, {35, 32, 32}}, ox, oy, oz, yaw_rad);
            }
            break;
    }
    return mesh;
}

chunk_mesh build_all_mobs_mesh(const world::mob_manager& mobs, float walk_phase) {
    chunk_mesh combined;
    for (const auto& mob : mobs.all()) {
        const auto m = build_mob_mesh(mob, walk_phase);
        const auto base = static_cast<std::uint32_t>(combined.vertices.size());
        combined.vertices.insert(combined.vertices.end(), m.vertices.begin(), m.vertices.end());
        combined.indices.reserve(combined.indices.size() + m.indices.size());
        for (const std::uint32_t idx : m.indices) {
            combined.indices.push_back(base + idx);
        }
    }
    return combined;
}

}  // namespace mc125::render
