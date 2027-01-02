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
        case world::mob_type::mooshroom:
            build_quadruped(mesh, mob, yaw_rad, swing,
                            {165, 30, 30}, {145, 25, 25}, {120, 20, 20}, 0.9F, 0.65F);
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
        case world::mob_type::giant:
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
        case world::mob_type::cave_spider:
            append_box(mesh, {0.0F, 0.25F, 0.0F, 0.34F, 0.26F, 0.34F, 0.0F, {25, 65, 85}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.3F, -0.38F, 0.48F, 0.36F, 0.48F, 0.0F, {20, 52, 70}}, ox, oy, oz, yaw_rad);
            for (int i = 0; i < 4; ++i) {
                const float zoff = -0.18F + static_cast<float>(i) * 0.12F;
                const float ls = ((i & 1) == 0) ? swing : -swing;
                append_box(mesh, {-0.4F, 0.18F, zoff, 0.4F, 0.09F, 0.09F,  ls, {22, 48, 60}}, ox, oy, oz, yaw_rad);
                append_box(mesh, { 0.4F, 0.18F, zoff, 0.4F, 0.09F, 0.09F, -ls, {22, 48, 60}}, ox, oy, oz, yaw_rad);
            }
            break;
        case world::mob_type::enderman:
            append_box(mesh, {-0.14F, 0.9F, 0.0F, 0.12F, 1.8F, 0.12F,  swing, {22, 22, 26}}, ox, oy, oz, yaw_rad);
            append_box(mesh, { 0.14F, 0.9F, 0.0F, 0.12F, 1.8F, 0.12F, -swing, {22, 22, 26}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 2.15F, 0.0F, 0.5F, 0.75F, 0.25F, 0.0F, {24, 24, 28}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {-0.32F, 1.9F, 0.0F, 0.12F, 1.6F, 0.12F, -swing, {22, 22, 26}}, ox, oy, oz, yaw_rad);
            append_box(mesh, { 0.32F, 1.9F, 0.0F, 0.12F, 1.6F, 0.12F,  swing, {22, 22, 26}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 2.75F, 0.0F, 0.5F, 0.5F, 0.5F, 0.0F, {30, 20, 42}}, ox, oy, oz, yaw_rad);
            break;
        case world::mob_type::blaze:
            append_box(mesh, {0.0F, 1.3F, 0.0F, 0.48F, 0.48F, 0.48F, 0.0F, {245, 200, 45}}, ox, oy, oz, yaw_rad);
            for (int i = 0; i < 4; ++i) {
                const float ang = static_cast<float>(i) * 1.5707963F + walk_phase;
                append_box(mesh, {std::cos(ang) * 0.48F, 0.85F, std::sin(ang) * 0.48F, 0.14F, 0.65F, 0.14F, 0.0F, {235, 165, 25}}, ox, oy, oz, yaw_rad);
            }
            break;
        case world::mob_type::ghast:
            append_box(mesh, {0.0F, 2.8F, 0.0F, 2.8F, 2.8F, 2.8F, 0.0F, {240, 240, 240}}, ox, oy, oz, yaw_rad);
            for (int i = -1; i <= 1; ++i) {
                append_box(mesh, {static_cast<float>(i) * 0.8F, 0.8F, 0.5F, 0.25F, 1.4F, 0.25F, swing, {215, 215, 215}}, ox, oy, oz, yaw_rad);
                append_box(mesh, {static_cast<float>(i) * 0.8F, 0.7F, -0.5F, 0.25F, 1.5F, 0.25F, -swing, {215, 215, 215}}, ox, oy, oz, yaw_rad);
            }
            break;
        case world::mob_type::zombie_pigman:
            build_biped(mesh, mob, yaw_rad, swing, {210, 145, 145}, {120, 85, 70}, {100, 75, 65});
            break;
        case world::mob_type::slime:
            append_box(mesh, {0.0F, 0.5F, 0.0F, 1.0F, 1.0F, 1.0F, 0.0F, {105, 195, 95}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.5F, 0.0F, 0.6F, 0.6F, 0.6F, 0.0F, {80, 160, 70}}, ox, oy, oz, yaw_rad);
            break;
        case world::mob_type::magma_cube:
            append_box(mesh, {0.0F, 0.5F, 0.0F, 1.0F, 1.0F, 1.0F, 0.0F, {55, 25, 20}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.45F, 0.0F, 1.04F, 0.16F, 1.04F, 0.0F, {235, 120, 20}}, ox, oy, oz, yaw_rad);
            break;
        case world::mob_type::silverfish:
            append_box(mesh, {0.0F, 0.12F, 0.22F, 0.24F, 0.2F, 0.22F, 0.0F, {125, 125, 125}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.15F, 0.0F, 0.3F, 0.24F, 0.28F, 0.0F, {110, 110, 110}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.1F, -0.24F, 0.18F, 0.16F, 0.24F, 0.0F, {95, 95, 95}}, ox, oy, oz, yaw_rad);
            break;
        case world::mob_type::ender_dragon:
            append_box(mesh, {0.0F, 2.0F, 0.0F, 1.4F, 1.2F, 3.2F, 0.0F, {28, 28, 32}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 2.1F, 2.2F, 0.9F, 0.8F, 1.2F, 0.0F, {34, 34, 40}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {-2.6F, 2.2F, 0.2F, 3.8F, 0.18F, 1.6F, swing * 0.5F, {45, 45, 52}}, ox, oy, oz, yaw_rad);
            append_box(mesh, { 2.6F, 2.2F, 0.2F, 3.8F, 0.18F, 1.6F, -swing * 0.5F, {45, 45, 52}}, ox, oy, oz, yaw_rad);
            break;
        case world::mob_type::squid:
            append_box(mesh, {0.0F, 0.8F, 0.0F, 0.72F, 0.9F, 0.72F, 0.0F, {55, 78, 125}}, ox, oy, oz, yaw_rad);
            for (int i = 0; i < 4; ++i) {
                const float ang = static_cast<float>(i) * 1.5707963F;
                append_box(mesh, {std::cos(ang) * 0.25F, 0.25F, std::sin(ang) * 0.25F, 0.14F, 0.55F, 0.14F, swing, {45, 65, 110}}, ox, oy, oz, yaw_rad);
            }
            break;
        case world::mob_type::wolf:
            build_quadruped(mesh, mob, yaw_rad, swing,
                            {205, 205, 205}, mob.tamed ? rgb{215, 215, 220} : rgb{195, 195, 195},
                            {180, 180, 180}, 0.55F, 0.4F);
            break;
        case world::mob_type::ocelot:
            build_quadruped(mesh, mob, yaw_rad, swing,
                            {235, 200, 110}, mob.tamed ? rgb{65, 60, 58} : rgb{230, 195, 100},
                            {220, 180, 90}, 0.45F, 0.35F);
            break;
        case world::mob_type::villager:
            build_biped(mesh, mob, yaw_rad, swing * 0.5F, {185, 138, 110}, {108, 72, 48}, {85, 58, 38});
            break;
        case world::mob_type::snow_golem:
            append_box(mesh, {0.0F, 0.35F, 0.0F, 0.72F, 0.65F, 0.72F, 0.0F, {245, 250, 255}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 0.95F, 0.0F, 0.58F, 0.58F, 0.58F, 0.0F, {240, 246, 252}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 1.52F, 0.0F, 0.54F, 0.54F, 0.54F, 0.0F, {225, 125, 30}}, ox, oy, oz, yaw_rad);
            break;
        case world::mob_type::iron_golem:
            append_box(mesh, {-0.28F, 0.5F, 0.0F, 0.35F, 1.0F, 0.35F,  swing, {205, 202, 195}}, ox, oy, oz, yaw_rad);
            append_box(mesh, { 0.28F, 0.5F, 0.0F, 0.35F, 1.0F, 0.35F, -swing, {205, 202, 195}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 1.5F, 0.0F, 1.1F, 1.05F, 0.68F, 0.0F, {220, 218, 212}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {-0.72F, 1.25F, 0.0F, 0.28F, 1.6F, 0.32F, -swing, {212, 208, 202}}, ox, oy, oz, yaw_rad);
            append_box(mesh, { 0.72F, 1.25F, 0.0F, 0.28F, 1.6F, 0.32F,  swing, {212, 208, 202}}, ox, oy, oz, yaw_rad);
            append_box(mesh, {0.0F, 2.35F, 0.0F, 0.52F, 0.62F, 0.52F, 0.0F, {218, 215, 208}}, ox, oy, oz, yaw_rad);
            break;
    }
    // Hurt flash (red tint) when damaged
    if (mob.hurt_ticks > 0) {
        for (auto& v : mesh.vertices) {
            v.r = 255U;
            v.g = static_cast<std::uint8_t>(v.g / 3U);
            v.b = static_cast<std::uint8_t>(v.b / 3U);
        }
    }
    // Death tilt around mob origin
    if (mob.health <= 0 || mob.death_ticks > 0) {
        for (auto& v : mesh.vertices) {
            const float dy = v.y - oy;
            v.y = oy + (v.x - ox) * 0.8F;
            v.x = ox + dy * 0.8F;
        }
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

chunk_mesh build_all_mobs_mesh(const world::mob_manager& mobs,
                               float walk_phase,
                               const view_frustum& frustum) {
    chunk_mesh combined;
    for (const auto& mob : mobs.all()) {
        const bool large = (mob.type == world::mob_type::ghast || mob.type == world::mob_type::ender_dragon);
        const float half_w = large ? 4.0F : 1.0F;
        const float h = large ? 4.5F : ((mob.type == world::mob_type::enderman) ? 3.2F : 2.2F);
        const float mx = static_cast<float>(mob.x);
        const float my = static_cast<float>(mob.y);
        const float mz = static_cast<float>(mob.z);
        if (!is_aabb_visible(frustum, mx - half_w, my, mz - half_w, mx + half_w, my + h, mz + half_w)) {
            continue;
        }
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


chunk_mesh build_non_mob_entity_mesh(non_mob_entity_kind kind,
                                     float x, float y, float z,
                                     float yaw_deg) {
    chunk_mesh mesh;
    constexpr float k_deg_to_rad = 3.14159265358979323846F / 180.0F;
    const float yaw_rad = yaw_deg * k_deg_to_rad;
    switch (kind) {
        case non_mob_entity_kind::minecart:
            append_box(mesh, {0.0F, 0.35F, 0.0F, 1.0F, 0.5F, 1.25F, 0.0F, {135, 138, 145}}, x, y, z, yaw_rad);
            break;
        case non_mob_entity_kind::boat:
            append_box(mesh, {0.0F, 0.28F, 0.0F, 1.25F, 0.42F, 1.75F, 0.0F, {145, 108, 65}}, x, y, z, yaw_rad);
            break;
        case non_mob_entity_kind::exp_orb:
            append_box(mesh, {0.0F, 0.2F, 0.0F, 0.22F, 0.22F, 0.22F, 0.0F, {165, 255, 70}}, x, y, z, yaw_rad);
            break;
        case non_mob_entity_kind::painting:
            append_box(mesh, {0.0F, 0.5F, 0.0F, 1.0F, 1.0F, 0.06F, 0.0F, {165, 118, 68}}, x, y, z, yaw_rad);
            break;
        case non_mob_entity_kind::primed_tnt:
            append_box(mesh, {0.0F, 0.5F, 0.0F, 0.98F, 0.98F, 0.98F, 0.0F, {220, 55, 40}}, x, y, z, yaw_rad);
            break;
        case non_mob_entity_kind::falling_block:
            append_box(mesh, {0.0F, 0.5F, 0.0F, 0.98F, 0.98F, 0.98F, 0.0F, {218, 202, 145}}, x, y, z, yaw_rad);
            break;
    }
    return mesh;
}

chunk_mesh build_first_person_hand_mesh(float swing_phase,
                                        float walk_phase,
                                        std::int16_t held_item_id) {
    chunk_mesh mesh;
    const float bob_x = std::cos(walk_phase) * 0.04F;
    const float bob_y = std::abs(std::sin(walk_phase)) * 0.04F;
    const float swing_pitch = -std::sin(swing_phase * 3.14159265F) * 0.7F;
    const rgb col = (held_item_id > 0) ? rgb{185, 148, 95} : rgb{215, 170, 138};
    append_box(mesh, {0.42F + bob_x, -0.35F + bob_y, -0.65F, 0.22F, 0.22F, 0.62F, swing_pitch, col},
               0.0F, 0.0F, 0.0F, 0.0F);
    return mesh;
}

}  // namespace mc125::render
