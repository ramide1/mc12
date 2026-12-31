#include "mc125/world/worldgen.h"

#include "mc125/rng/java_random.h"

#include <cmath>

namespace mc125::world {
namespace {

[[nodiscard]] double hash_noise_2d(std::int64_t seed, std::int32_t x, std::int32_t z) noexcept {
    std::uint64_t h = static_cast<std::uint64_t>(seed) ^
                      (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) * 0x9E3779B97F4A7C15ULL) ^
                      (static_cast<std::uint64_t>(static_cast<std::uint32_t>(z)) * 0xBF58476D1CE4E5B9ULL);
    h = (h ^ (h >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    h = (h ^ (h >> 27U)) * 0x94D049BB133111EBULL;
    h = h ^ (h >> 31U);
    return static_cast<double>(h & 0xFFFFFFULL) / static_cast<double>(0x1000000ULL);
}

[[nodiscard]] double smooth_value_noise(std::int64_t seed, double x, double z) noexcept {
    const auto ix = static_cast<std::int32_t>(std::floor(x));
    const auto iz = static_cast<std::int32_t>(std::floor(z));
    const double fx = x - static_cast<double>(ix);
    const double fz = z - static_cast<double>(iz);
    const double ux = fx * fx * (3.0 - 2.0 * fx);
    const double uz = fz * fz * (3.0 - 2.0 * fz);

    const double v00 = hash_noise_2d(seed, ix, iz);
    const double v10 = hash_noise_2d(seed, ix + 1, iz);
    const double v01 = hash_noise_2d(seed, ix, iz + 1);
    const double v11 = hash_noise_2d(seed, ix + 1, iz + 1);

    const double a = v00 + (v10 - v00) * ux;
    const double b = v01 + (v11 - v01) * ux;
    return a + (b - a) * uz;
}

bool try_fill_portal(world_cache& world,
                     std::int32_t bx, std::int32_t by, std::int32_t bz,
                     bool align_x) {
    const std::int32_t dx = align_x ? 1 : 0;
    const std::int32_t dz = align_x ? 0 : 1;

    // Verify 4x5 obsidian frame around interior (2 wide x 3 tall).
    for (int i = 0; i < 4; ++i) {
        if (world.get_block_id(bx + dx * i, by, bz + dz * i) != 49U) return false;
        if (world.get_block_id(bx + dx * i, by + 4, bz + dz * i) != 49U) return false;
    }
    for (int j = 1; j <= 3; ++j) {
        if (world.get_block_id(bx, by + j, bz) != 49U) return false;
        if (world.get_block_id(bx + dx * 3, by + j, bz + dz * 3) != 49U) return false;
    }
    for (int i = 1; i <= 2; ++i) {
        for (int j = 1; j <= 3; ++j) {
            const auto id = world.get_block_id(bx + dx * i, by + j, bz + dz * i);
            if (id != 0U && id != 51U && id != 90U) return false;
        }
    }
    for (int i = 1; i <= 2; ++i) {
        for (int j = 1; j <= 3; ++j) {
            world.set_block(bx + dx * i, by + j, bz + dz * i, 90U, 0U);
        }
    }
    return true;
}

}  // namespace

std::uint8_t sample_biome_id(std::int64_t seed,
                             std::int32_t wx, std::int32_t wz) noexcept {
    const double continent = smooth_value_noise(seed, static_cast<double>(wx) / 128.0,
                                                static_cast<double>(wz) / 128.0);
    if (continent < 0.24) {
        return 0U;  // ocean
    }
    const double river = std::abs(smooth_value_noise(seed ^ 0x55AA1234LL,
                                                     static_cast<double>(wx) / 96.0,
                                                     static_cast<double>(wz) / 96.0) - 0.5);
    if (river < 0.025) {
        return 7U;  // river
    }
    const double temp = smooth_value_noise(seed ^ 0x11112222LL,
                                           static_cast<double>(wx) / 96.0,
                                           static_cast<double>(wz) / 96.0);
    const double rain = smooth_value_noise(seed ^ 0x33334444LL,
                                           static_cast<double>(wx) / 96.0,
                                           static_cast<double>(wz) / 96.0);
    if (temp > 0.72 && rain < 0.45) return 2U;  // desert
    if (temp < 0.30) return 5U;                 // taiga
    if (rain > 0.70) return 6U;                 // swamp
    if (rain > 0.48) return 4U;                 // forest
    return 1U;                                  // plains
}

void generate_dungeon(world_cache& world, std::int64_t seed,
                      std::int32_t ox, std::int32_t oy, std::int32_t oz) {
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(ox) * 341873128712LL) ^
                         (static_cast<std::int64_t>(oz) * 132897987541LL));
    for (std::int32_t x = -3; x <= 3; ++x) {
        for (std::int32_t y = 0; y <= 4; ++y) {
            for (std::int32_t z = -3; z <= 3; ++z) {
                const bool wall = (x == -3 || x == 3 || z == -3 || z == 3 || y == 0 || y == 4);
                if (wall) {
                    const std::uint16_t bid = (y == 0 && rng.next_int(3) == 0) ? 48U : 4U;
                    world.set_block(ox + x, oy + y, oz + z, bid, 0U);
                } else {
                    world.set_block(ox + x, oy + y, oz + z, 0U, 0U);
                }
            }
        }
    }
    world.set_block(ox, oy + 1, oz, 52U, 0U);       // mob spawner
    world.set_block(ox + 2, oy + 1, oz + 2, 54U, 0U);  // treasure chest
}

void generate_village_house(world_cache& world,
                            std::int32_t ox, std::int32_t oy, std::int32_t oz) {
    for (std::int32_t x = 0; x <= 4; ++x) {
        for (std::int32_t z = 0; z <= 4; ++z) {
            world.set_block(ox + x, oy, oz + z, 4U, 0U);  // cobblestone floor
            for (std::int32_t y = 1; y <= 3; ++y) {
                const bool edge_x = (x == 0 || x == 4);
                const bool edge_z = (z == 0 || z == 4);
                if (edge_x && edge_z) {
                    world.set_block(ox + x, oy + y, oz + z, 17U, 0U);  // log pillar
                } else if (edge_x || edge_z) {
                    world.set_block(ox + x, oy + y, oz + z, 5U, 0U);   // plank wall
                } else {
                    world.set_block(ox + x, oy + y, oz + z, 0U, 0U);
                }
            }
            world.set_block(ox + x, oy + 4, oz + z, 5U, 0U);  // roof
        }
    }
    // Glass windows + doorway + torch
    world.set_block(ox + 2, oy + 2, oz, 20U, 0U);
    world.set_block(ox + 2, oy + 1, oz + 4, 64U, 0U);
    world.set_block(ox + 2, oy + 2, oz + 4, 0U, 0U);
    world.set_block(ox + 2, oy + 2, oz + 2, 50U, 5U);
}

void build_nether_portal_frame(world_cache& world,
                               std::int32_t ox, std::int32_t oy, std::int32_t oz,
                               bool align_x) {
    const std::int32_t dx = align_x ? 1 : 0;
    const std::int32_t dz = align_x ? 0 : 1;
    for (int i = 0; i < 4; ++i) {
        world.set_block(ox + dx * i, oy, oz + dz * i, 49U, 0U);
        world.set_block(ox + dx * i, oy + 4, oz + dz * i, 49U, 0U);
    }
    for (int j = 1; j <= 3; ++j) {
        world.set_block(ox, oy + j, oz, 49U, 0U);
        world.set_block(ox + dx * 3, oy + j, oz + dz * 3, 49U, 0U);
    }
    for (int i = 1; i <= 2; ++i) {
        for (int j = 1; j <= 3; ++j) {
            world.set_block(ox + dx * i, oy + j, oz + dz * i, 90U, 0U);
        }
    }
}

bool detect_and_activate_nether_portal(world_cache& world,
                                       std::int32_t x, std::int32_t y, std::int32_t z) {
    // Search candidate frame bottom-left origins around the ignition coordinate.
    for (int off_h = -2; off_h <= 0; ++off_h) {
        for (int off_y = -3; off_y <= 0; ++off_y) {
            if (try_fill_portal(world, x + off_h, y + off_y, z, true)) return true;
            if (try_fill_portal(world, x, y + off_y, z + off_h, false)) return true;
        }
    }
    return false;
}

void generate_end_portal_room(world_cache& world,
                              std::int32_t ox, std::int32_t oy, std::int32_t oz) {
    for (int i = -1; i <= 1; ++i) {
        world.set_block(ox + i, oy, oz - 2, 120U, 0U);
        world.set_block(ox + i, oy, oz + 2, 120U, 2U);
        world.set_block(ox - 2, oy, oz + i, 120U, 3U);
        world.set_block(ox + 2, oy, oz + i, 120U, 1U);
    }
    for (int x = -1; x <= 1; ++x) {
        for (int z = -1; z <= 1; ++z) {
            world.set_block(ox + x, oy, oz + z, 0U, 0U);
        }
    }
}

bool generate_biome_tree(world_cache& world, std::int64_t seed,
                         std::int32_t wx, std::int32_t base_y, std::int32_t wz,
                         std::uint8_t biome_id) {
    if (biome_id == 0U || biome_id == 2U || biome_id == 7U) {
        return false;  // ocean, desert, river
    }
    if (base_y < 1 || base_y > 240) {
        return false;
    }
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(wx) * 341873128712LL) ^
                         (static_cast<std::int64_t>(wz) * 132897987541LL));
    std::uint8_t meta = 0U;  // oak
    if (biome_id == 5U) {
        meta = 1U;  // spruce
    } else if (biome_id == 4U && rng.next_int(3) == 0) {
        meta = 2U;  // birch
    }
    const int trunk_h = (meta == 1U) ? (6 + rng.next_int(2)) : (4 + rng.next_int(2));
    for (int y = 0; y < trunk_h; ++y) {
        world.set_block(wx, base_y + y, wz, 17U, meta);
    }
    if (meta == 1U) {
        // Conical spruce canopy
        for (int dy = -2; dy <= 1; ++dy) {
            const int r = (dy == 1) ? 0 : (dy == 0 ? 1 : 2);
            for (int dx = -r; dx <= r; ++dx) {
                for (int dz = -r; dz <= r; ++dz) {
                    if (dx == 0 && dz == 0 && dy < 0) continue;
                    if (std::abs(dx) == r && std::abs(dz) == r && r > 1) continue;
                    world.set_block(wx + dx, base_y + trunk_h + dy, wz + dz, 18U, meta);
                }
            }
        }
    } else {
        // Rounded oak/birch canopy
        for (int dy = -2; dy <= 1; ++dy) {
            const int r = (dy <= -1) ? 2 : 1;
            for (int dx = -r; dx <= r; ++dx) {
                for (int dz = -r; dz <= r; ++dz) {
                    if (dx == 0 && dz == 0 && dy < 0) continue;
                    if (dy == 1 && std::abs(dx) == 1 && std::abs(dz) == 1) continue;
                    world.set_block(wx + dx, base_y + trunk_h + dy, wz + dz, 18U, meta);
                }
            }
        }
    }
    return true;
}

std::size_t generate_ore_vein(world_cache& world, std::int64_t seed,
                              std::int32_t ox, std::int32_t oy, std::int32_t oz,
                              std::uint16_t ore_block_id, int vein_size) {
    if (vein_size <= 0) {
        return 0U;
    }
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(ox) * 73856093LL) ^
                         (static_cast<std::int64_t>(oy) * 19349663LL) ^
                         (static_cast<std::int64_t>(oz) * 83492791LL));
    std::int32_t x = ox;
    std::int32_t y = oy;
    std::int32_t z = oz;
    std::size_t placed = 0U;
    for (int i = 0; i < vein_size; ++i) {
        if (y >= 1 && y < 255 && world.get_block_id(x, y, z) == 1U) {
            world.set_block(x, y, z, ore_block_id, 0U);
            ++placed;
        }
        const int dir = rng.next_int(6);
        if (dir == 0) ++x;
        else if (dir == 1) --x;
        else if (dir == 2) ++y;
        else if (dir == 3) --y;
        else if (dir == 4) ++z;
        else --z;
    }
    return placed;
}

std::size_t carve_cave_sphere(world_cache& world,
                              std::int32_t cx, std::int32_t cy, std::int32_t cz,
                              int radius) {
    if (radius <= 0) {
        return 0U;
    }
    const int r2 = radius * radius;
    std::size_t carved = 0U;
    for (int dx = -radius; dx <= radius; ++dx) {
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dz = -radius; dz <= radius; ++dz) {
                if (dx * dx + dy * dy + dz * dz > r2) continue;
                const std::int32_t bx = cx + dx;
                const std::int32_t by = cy + dy;
                const std::int32_t bz = cz + dz;
                if (by < 1 || by >= 255) continue;
                const std::uint16_t bid = world.get_block_id(bx, by, bz);
                if (bid != 0U && bid != 7U) {
                    world.set_block(bx, by, bz, 0U, 0U);
                    ++carved;
                }
            }
        }
    }
    return carved;
}

}  // namespace mc125::world
