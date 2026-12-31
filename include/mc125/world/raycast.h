#pragma once

#include "mc125/world/chunk.h"

#include <cstdint>
#include <optional>

namespace mc125::world {

struct block_hit {
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::int32_t nx{0};
    std::int32_t ny{0};
    std::int32_t nz{0};
    std::int32_t place_x{0};
    std::int32_t place_y{0};
    std::int32_t place_z{0};
    double distance{0.0};
};

// Fast 3D voxel DDA raycast against solid blocks in world_cache.
[[nodiscard]] std::optional<block_hit> raycast_blocks(
    const world_cache& world,
    double ox, double oy, double oz,
    double dx, double dy, double dz,
    double max_distance = 5.0) noexcept;

}  // namespace mc125::world
