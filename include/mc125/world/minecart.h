#pragma once

#include "mc125/world/chunk.h"

#include <cstdint>

namespace mc125::world {

constexpr std::uint16_t block_powered_rail = 27;
constexpr std::uint16_t block_detector_rail = 28;
constexpr std::uint16_t block_rail = 66;

[[nodiscard]] bool is_rail_block(std::uint16_t block_id) noexcept;

struct minecart_entity {
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double vx{0.0};
    double vy{0.0};
    double vz{0.0};
    bool on_rail{false};
};

// Advances a minecart by 1 vanilla-like tick on rails (normal 66, powered 27, detector 28)
// or free-falling with gravity and floor damping.
void tick_minecart(minecart_entity& cart, const world_cache& world) noexcept;

constexpr std::int16_t item_boat = 333;

struct boat_entity {
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double vx{0.0};
    double vy{0.0};
    double vz{0.0};
    bool in_water{false};
};

// Advances a boat by 1 tick: buoyant on water (8/9), gravity on air/land, water drag.
void tick_boat(boat_entity& boat, const world_cache& world,
               double thrust_x = 0.0, double thrust_z = 0.0) noexcept;

}  // namespace mc125::world
