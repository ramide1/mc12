#include "mc125/world/physics.h"

#include "mc125/registries/blocks.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mc125::world {

namespace {

// Vanilla MC 1.2.5 constants (20 Hz fixed tick: 0.05 s/tick):
//   gravity = -0.08 blocks/tick^2  = -32.0 m/s^2
//   jump    =  0.42 blocks/tick    =   8.4 m/s
//   v_drag  =  0.9800000190734863 per tick
//   v_term  = -0.08 * 0.98 / (1 - 0.98) = -3.92 blocks/tick = -78.4 m/s
constexpr double gravity_mps2 = -32.0;
constexpr double vertical_drag_per_tick = 0.9800000190734863;
constexpr double terminal_vy = -78.4;
constexpr double jump_vy = 8.4;
constexpr double step_height = 0.5;
constexpr double skin_eps = 1e-4;

bool is_solid_at(const world_cache& world,
                 std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    if (y < 0 || y >= 256) return false;
    const std::uint16_t id = world.get_block_id(x, y, z);
    return id != 0U && registries::get_block_info(id).solid;
}

}  // namespace

bool collides_with_world(const world_cache& world,
                         double x, double y, double z) noexcept {
    const double min_x = x - player_body::half_width + skin_eps;
    const double max_x = x + player_body::half_width - skin_eps;
    const double min_y = y + skin_eps;
    const double max_y = y + player_body::height - skin_eps;
    const double min_z = z - player_body::half_width + skin_eps;
    const double max_z = z + player_body::half_width - skin_eps;

    const auto x0 = static_cast<std::int32_t>(std::floor(min_x));
    const auto x1 = static_cast<std::int32_t>(std::floor(max_x));
    const auto y0 = static_cast<std::int32_t>(std::floor(min_y));
    const auto y1 = static_cast<std::int32_t>(std::floor(max_y));
    const auto z0 = static_cast<std::int32_t>(std::floor(min_z));
    const auto z1 = static_cast<std::int32_t>(std::floor(max_z));

    for (std::int32_t by = y0; by <= y1; ++by) {
        for (std::int32_t bz = z0; bz <= z1; ++bz) {
            for (std::int32_t bx = x0; bx <= x1; ++bx) {
                if (is_solid_at(world, bx, by, bz)) {
                    return true;
                }
            }
        }
    }
    return false;
}

void step_player_physics(player_body& body,
                         const world_cache& world,
                         double wish_dx,
                         double wish_dz,
                         bool jump,
                         double dt) noexcept {
    if (dt <= 0.0) {
        return;
    }

    if (jump && body.on_ground) {
        body.vy = jump_vy;
        body.on_ground = false;
    }

    // Apply gravity then per-tick vertical air drag (vanilla order: move, subtract 0.08, multiply 0.98).
    body.vy += gravity_mps2 * dt;
    body.vy *= std::pow(vertical_drag_per_tick, dt * 20.0);
    if (body.vy < terminal_vy) {
        body.vy = terminal_vy;
    }

    // Axis 1: Vertical (Y)
    const double next_y = body.y + body.vy * dt;
    if (collides_with_world(world, body.x, next_y, body.z)) {
        if (body.vy < 0.0) {
            body.y = std::ceil(next_y);
            body.on_ground = true;
        } else {
            body.on_ground = false;
        }
        body.vy = 0.0;
    } else {
        body.y = next_y;
        body.on_ground = false;
    }

    // Axis 2: Horizontal (X) with optional 0.5-block step-up when grounded
    body.vx = wish_dx / dt;
    const double next_x = body.x + wish_dx;
    if (!collides_with_world(world, next_x, body.y, body.z)) {
        body.x = next_x;
    } else if (body.on_ground &&
               !collides_with_world(world, next_x, body.y + step_height, body.z)) {
        body.x = next_x;
        body.y += step_height;
    } else {
        body.vx = 0.0;
    }

    // Axis 3: Horizontal (Z) with optional 0.5-block step-up when grounded
    body.vz = wish_dz / dt;
    const double next_z = body.z + wish_dz;
    if (!collides_with_world(world, body.x, body.y, next_z)) {
        body.z = next_z;
    } else if (body.on_ground &&
               !collides_with_world(world, body.x, body.y + step_height, next_z)) {
        body.z = next_z;
        body.y += step_height;
    } else {
        body.vz = 0.0;
    }
}

}  // namespace mc125::world
