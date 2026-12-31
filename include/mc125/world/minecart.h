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

}  // namespace mc125::world
