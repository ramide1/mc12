#include "mc125/world/physics.h"

#include "mc125/registries/blocks.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mc125::world {

namespace {

// Vanilla MC 1.2.5 constants (20 Hz fixed tick: 0.05 s/tick):
//   gravity      = -0.08 blocks/tick^2  = -32.0 m/s^2
//   jump         =  0.42 blocks/tick    =   8.4 m/s
//   v_drag       =  0.9800000190734863 per tick
//   v_term       = -0.08 * 0.98 / (1 - 0.98) = -3.92 blocks/tick = -78.4 m/s
//   ground_fric  =  0.6 * 0.91 = 0.546 per tick
//   air_drag     =  0.91 per tick
//   water_grav   = -0.02 blocks/tick^2  =  -8.0 m/s^2
//   water_drag   =  0.80 per tick
//   water_swim   = +0.04 blocks/tick    =  +0.8 m/s per tick (capped)
//   ladder_fall  = -0.15 blocks/tick    =  -3.0 m/s
//   ladder_climb = +0.20 blocks/tick    =  +4.0 m/s
constexpr double gravity_mps2 = -32.0;
constexpr double vertical_drag_per_tick = 0.9800000190734863;
constexpr double terminal_vy = -78.4;
constexpr double jump_vy = 8.4;
constexpr double ground_friction_per_tick = 0.6 * 0.91;
constexpr double air_drag_per_tick = 0.91;
constexpr double water_gravity_mps2 = -8.0;
constexpr double water_drag_per_tick = 0.8;
constexpr double water_swim_accel_mps2 = 16.0;
constexpr double water_swim_max_vy = 2.8;
constexpr double ladder_max_fall_vy = -3.0;
constexpr double ladder_climb_vy = 4.0;
constexpr double sprint_multiplier = 1.3;
constexpr double sneak_multiplier = 0.3;
constexpr double step_height = 0.5;
constexpr double skin_eps = 1e-4;

bool is_solid_at(const world_cache& world,
                 std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    if (y < 0 || y >= 256) return false;
    const std::uint16_t id = world.get_block_id(x, y, z);
    return id != 0U && registries::get_block_info(id).solid;
}

bool is_water_at(const world_cache& world,
                 std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    if (y < 0 || y >= 256) return false;
    const std::uint16_t id = world.get_block_id(x, y, z);
    return id == 8U || id == 9U;
}

bool is_ladder_at(const world_cache& world,
                  std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    if (y < 0 || y >= 256) return false;
    const std::uint16_t id = world.get_block_id(x, y, z);
    return id == 65U || id == 106U;  // ladder or vine
}

bool has_ground_below(const world_cache& world,
                      double x, double y, double z) noexcept {
    return collides_with_world(world, x, y - 0.1, z);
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
                         double dt,
                         const movement_modifiers& mods) noexcept {
    if (dt <= 0.0) {
        return;
    }

    const double ticks = dt * 20.0;
    const auto bx = static_cast<std::int32_t>(std::floor(body.x));
    const auto by_feet = static_cast<std::int32_t>(std::floor(body.y + 0.1));
    const auto by_mid = static_cast<std::int32_t>(std::floor(body.y + 0.9));
    const auto bz = static_cast<std::int32_t>(std::floor(body.z));

    body.in_water = is_water_at(world, bx, by_feet, bz) || is_water_at(world, bx, by_mid, bz);
    body.on_ladder = is_ladder_at(world, bx, by_feet, bz) || is_ladder_at(world, bx, by_mid, bz);

    // Apply sprint/sneak speed modifiers (sneak takes precedence over sprint, matching vanilla).
    const double speed_mul = mods.sneak ? sneak_multiplier : (mods.sprint ? sprint_multiplier : 1.0);
    const double eff_dx = wish_dx * speed_mul;
    const double eff_dz = wish_dz * speed_mul;

    // Vertical velocity update: ladder > water > air/ground.
    if (body.on_ladder) {
        if (jump) {
            body.vy = ladder_climb_vy;
        } else if (mods.sneak) {
            body.vy = 0.0;
        } else {
            body.vy = std::max(body.vy + gravity_mps2 * dt, ladder_max_fall_vy);
        }
    } else if (body.in_water) {
        if (jump) {
            body.vy = std::min(body.vy + water_swim_accel_mps2 * dt, water_swim_max_vy);
        } else {
            body.vy += water_gravity_mps2 * dt;
        }
        body.vy *= std::pow(water_drag_per_tick, ticks);
    } else {
        if (jump && body.on_ground) {
            body.vy = jump_vy;
            body.on_ground = false;
        }
        body.vy += gravity_mps2 * dt;
        body.vy *= std::pow(vertical_drag_per_tick, ticks);
        if (body.vy < terminal_vy) {
            body.vy = terminal_vy;
        }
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

    // Horizontal inertia & vanilla per-tick drag (0.6*0.91 ground, 0.91 air, 0.80 water).
    const double drag_base = body.in_water
                                 ? water_drag_per_tick
                                 : (body.on_ground ? ground_friction_per_tick : air_drag_per_tick);
    const double drag = std::pow(drag_base, ticks);

    const bool has_wish_x = std::abs(eff_dx) > 1e-12;
    const bool has_wish_z = std::abs(eff_dz) > 1e-12;
    const double wish_vx = eff_dx / dt;
    const double wish_vz = eff_dz / dt;

    body.vx = has_wish_x ? (body.vx * drag + wish_vx * (1.0 - drag)) : (body.vx * drag);
    body.vz = has_wish_z ? (body.vz * drag + wish_vz * (1.0 - drag)) : (body.vz * drag);
    if (std::abs(body.vx) < 0.005) body.vx = 0.0;
    if (std::abs(body.vz) < 0.005) body.vz = 0.0;

    // Axis 2: Horizontal (X) with sneak edge-guard and 0.5-block step-up when grounded
    const double step_x = body.vx * dt;
    const double next_x = body.x + step_x;
    const bool block_edge_x =
        mods.sneak && body.on_ground && !has_ground_below(world, next_x, body.y, body.z);
    if (block_edge_x) {
        body.vx = 0.0;
    } else if (!collides_with_world(world, next_x, body.y, body.z)) {
        body.x = next_x;
    } else if (body.on_ground &&
               !collides_with_world(world, next_x, body.y + step_height, body.z)) {
        body.x = next_x;
        body.y += step_height;
    } else {
        body.vx = 0.0;
    }

    // Axis 3: Horizontal (Z) with sneak edge-guard and 0.5-block step-up when grounded
    const double step_z = body.vz * dt;
    const double next_z = body.z + step_z;
    const bool block_edge_z =
        mods.sneak && body.on_ground && !has_ground_below(world, body.x, body.y, next_z);
    if (block_edge_z) {
        body.vz = 0.0;
    } else if (!collides_with_world(world, body.x, body.y, next_z)) {
        body.z = next_z;
    } else if (body.on_ground &&
               !collides_with_world(world, body.x, body.y + step_height, next_z)) {
        body.z = next_z;
        body.y += step_height;
    } else {
        body.vz = 0.0;
    }
}

void step_player_physics(player_body& body,
                         const world_cache& world,
                         double wish_dx,
                         double wish_dz,
                         bool jump,
                         double dt) noexcept {
    step_player_physics(body, world, wish_dx, wish_dz, jump, dt, movement_modifiers{});
}

}  // namespace mc125::world
