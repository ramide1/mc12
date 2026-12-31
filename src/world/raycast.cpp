#include "mc125/world/raycast.h"

#include "mc125/registries/blocks.h"

#include <cmath>
#include <limits>

namespace mc125::world {

std::optional<block_hit> raycast_blocks(
    const world_cache& world,
    double ox, double oy, double oz,
    double dx, double dy, double dz,
    double max_distance) noexcept {
    const double len_sq = dx * dx + dy * dy + dz * dz;
    if (len_sq <= 1e-12 || max_distance <= 0.0) {
        return std::nullopt;
    }
    const double inv_len = 1.0 / std::sqrt(len_sq);
    dx *= inv_len;
    dy *= inv_len;
    dz *= inv_len;

    auto x = static_cast<std::int32_t>(std::floor(ox));
    auto y = static_cast<std::int32_t>(std::floor(oy));
    auto z = static_cast<std::int32_t>(std::floor(oz));

    const double inf = std::numeric_limits<double>::infinity();
    const std::int32_t step_x = (dx > 0.0) ? 1 : ((dx < 0.0) ? -1 : 0);
    const std::int32_t step_y = (dy > 0.0) ? 1 : ((dy < 0.0) ? -1 : 0);
    const std::int32_t step_z = (dz > 0.0) ? 1 : ((dz < 0.0) ? -1 : 0);

    const double t_delta_x = (step_x != 0) ? std::fabs(1.0 / dx) : inf;
    const double t_delta_y = (step_y != 0) ? std::fabs(1.0 / dy) : inf;
    const double t_delta_z = (step_z != 0) ? std::fabs(1.0 / dz) : inf;

    double t_max_x = inf;
    if (step_x > 0) {
        t_max_x = (static_cast<double>(x + 1) - ox) * t_delta_x;
    } else if (step_x < 0) {
        t_max_x = (ox - static_cast<double>(x)) * t_delta_x;
    }

    double t_max_y = inf;
    if (step_y > 0) {
        t_max_y = (static_cast<double>(y + 1) - oy) * t_delta_y;
    } else if (step_y < 0) {
        t_max_y = (oy - static_cast<double>(y)) * t_delta_y;
    }

    double t_max_z = inf;
    if (step_z > 0) {
        t_max_z = (static_cast<double>(z + 1) - oz) * t_delta_z;
    } else if (step_z < 0) {
        t_max_z = (oz - static_cast<double>(z)) * t_delta_z;
    }

    std::int32_t nx = 0;
    std::int32_t ny = 0;
    std::int32_t nz = 0;
    double t = 0.0;

    while (t <= max_distance) {
        if (y >= 0 && y < 256) {
            const std::uint16_t id = world.get_block_id(x, y, z);
            if (id != 0U && registries::get_block_info(id).solid) {
                return block_hit{
                    x, y, z,
                    nx, ny, nz,
                    x + nx, y + ny, z + nz,
                    t};
            }
        }

        if (t_max_x < t_max_y) {
            if (t_max_x < t_max_z) {
                x += step_x;
                t = t_max_x;
                t_max_x += t_delta_x;
                nx = -step_x;
                ny = 0;
                nz = 0;
            } else {
                z += step_z;
                t = t_max_z;
                t_max_z += t_delta_z;
                nx = 0;
                ny = 0;
                nz = -step_z;
            }
        } else {
            if (t_max_y < t_max_z) {
                y += step_y;
                t = t_max_y;
                t_max_y += t_delta_y;
                nx = 0;
                ny = -step_y;
                nz = 0;
            } else {
                z += step_z;
                t = t_max_z;
                t_max_z += t_delta_z;
                nx = 0;
                ny = 0;
                nz = -step_z;
            }
        }
    }

    return std::nullopt;
}

}  // namespace mc125::world
