#include "mc125/world/worldgen.h"
#include <array>

#include "mc125/rng/java_random.h"

#include <algorithm>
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

[[nodiscard]] double hash_noise_3d(std::int64_t seed, std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    std::uint64_t h = static_cast<std::uint64_t>(seed) ^
                      (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) * 0x9E3779B97F4A7C15ULL) ^
                      (static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) * 0x94D049BB133111EBULL) ^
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

double sample_noise_3d(std::int64_t seed, double x, double y, double z) noexcept {
    const auto ix = static_cast<std::int32_t>(std::floor(x));
    const auto iy = static_cast<std::int32_t>(std::floor(y));
    const auto iz = static_cast<std::int32_t>(std::floor(z));
    const double fx = x - static_cast<double>(ix);
    const double fy = y - static_cast<double>(iy);
    const double fz = z - static_cast<double>(iz);
    const double ux = fx * fx * (3.0 - 2.0 * fx);
    const double uy = fy * fy * (3.0 - 2.0 * fy);
    const double uz = fz * fz * (3.0 - 2.0 * fz);

    const double c000 = hash_noise_3d(seed, ix, iy, iz);
    const double c100 = hash_noise_3d(seed, ix + 1, iy, iz);
    const double c010 = hash_noise_3d(seed, ix, iy + 1, iz);
    const double c110 = hash_noise_3d(seed, ix + 1, iy + 1, iz);
    const double c001 = hash_noise_3d(seed, ix, iy, iz + 1);
    const double c101 = hash_noise_3d(seed, ix + 1, iy, iz + 1);
    const double c011 = hash_noise_3d(seed, ix, iy + 1, iz + 1);
    const double c111 = hash_noise_3d(seed, ix + 1, iy + 1, iz + 1);

    const double x00 = c000 + (c100 - c000) * ux;
    const double x10 = c010 + (c110 - c010) * ux;
    const double x01 = c001 + (c101 - c001) * ux;
    const double x11 = c011 + (c111 - c011) * ux;

    const double y0 = x00 + (x10 - x00) * uy;
    const double y1 = x01 + (x11 - x01) * uy;
    return y0 + (y1 - y0) * uz;
}

std::uint8_t sample_biome_id(std::int64_t seed,
                             std::int32_t wx, std::int32_t wz) noexcept {
    const double continent = smooth_value_noise(seed, static_cast<double>(wx) / 128.0,
                                                static_cast<double>(wz) / 128.0);
    const double temp = smooth_value_noise(seed ^ 0x11112222LL,
                                           static_cast<double>(wx) / 96.0,
                                           static_cast<double>(wz) / 96.0);
    const double rain = smooth_value_noise(seed ^ 0x33334444LL,
                                           static_cast<double>(wx) / 96.0,
                                           static_cast<double>(wz) / 96.0);
    const double detail = smooth_value_noise(seed ^ 0x77778888LL,
                                             static_cast<double>(wx) / 64.0,
                                             static_cast<double>(wz) / 64.0);
    const bool hills = detail > 0.68;

    // Rare mushroom islands in deep ocean
    if (continent < 0.10) {
        return (continent > 0.085) ? 15U : 14U;  // mushroom_island_shore / mushroom_island
    }
    if (continent < 0.24) {
        return (temp < 0.22) ? 10U : 0U;  // frozen_ocean / ocean
    }
    if (continent < 0.27) {
        return 16U;  // beach
    }

    const double river = std::abs(smooth_value_noise(seed ^ 0x55AA1234LL,
                                                     static_cast<double>(wx) / 96.0,
                                                     static_cast<double>(wz) / 96.0) - 0.5);
    if (river < 0.025) {
        return (temp < 0.22) ? 11U : 7U;  // frozen_river / river
    }

    if (temp < 0.18) {
        return hills ? 13U : 12U;  // ice_mountains / ice_plains
    }
    if (temp > 0.72 && rain < 0.45) {
        return hills ? 17U : 2U;   // desert_hills / desert
    }
    if (temp < 0.32) {
        return hills ? 19U : 5U;   // taiga_hills / taiga
    }
    if (temp > 0.60 && rain > 0.62) {
        return hills ? 22U : 21U;  // jungle_hills / jungle
    }
    if (rain > 0.70) {
        return 6U;                 // swamp
    }
    if (rain > 0.48) {
        return hills ? 18U : 4U;   // forest_hills / forest
    }
    if (hills) {
        return 3U;                 // extreme_hills
    }
    return 1U;                     // plains
}

namespace {

constexpr std::array<biome_info, 23> k_vanilla_biomes{{
    { 0, "ocean",                 0.5F,  0.5F, -1.0F, 0.4F, true,  false},
    { 1, "plains",                0.8F,  0.4F,  0.1F, 0.3F, true,  false},
    { 2, "desert",                2.0F,  0.0F,  0.1F, 0.2F, false, false},
    { 3, "extreme_hills",         0.2F,  0.3F,  0.2F, 1.3F, true,  false},
    { 4, "forest",                0.7F,  0.8F,  0.1F, 0.3F, true,  false},
    { 5, "taiga",                 0.05F, 0.8F,  0.1F, 0.4F, true,  true},
    { 6, "swampland",             0.8F,  0.9F, -0.2F, 0.1F, true,  false},
    { 7, "river",                 0.5F,  0.5F, -0.5F, 0.0F, true,  false},
    { 8, "hell",                  2.0F,  0.0F,  0.1F, 0.3F, false, false},
    { 9, "sky",                   0.5F,  0.5F,  0.1F, 0.3F, false, false},
    {10, "frozen_ocean",          0.0F,  0.5F, -1.0F, 0.5F, true,  true},
    {11, "frozen_river",          0.0F,  0.5F, -0.5F, 0.0F, true,  true},
    {12, "ice_plains",            0.0F,  0.5F,  0.1F, 0.3F, true,  true},
    {13, "ice_mountains",         0.0F,  0.5F,  0.2F, 1.2F, true,  true},
    {14, "mushroom_island",       0.9F,  1.0F,  0.2F, 1.0F, true,  false},
    {15, "mushroom_island_shore", 0.9F,  1.0F, -1.0F, 0.1F, true,  false},
    {16, "beach",                 0.8F,  0.4F,  0.0F, 0.1F, true,  false},
    {17, "desert_hills",          2.0F,  0.0F,  0.2F, 0.7F, false, false},
    {18, "forest_hills",          0.7F,  0.8F,  0.2F, 0.6F, true,  false},
    {19, "taiga_hills",           0.05F, 0.8F,  0.2F, 0.7F, true,  true},
    {20, "extreme_hills_edge",    0.2F,  0.3F,  0.2F, 0.8F, true,  false},
    {21, "jungle",                1.2F,  0.9F,  0.2F, 0.4F, true,  false},
    {22, "jungle_hills",          1.2F,  0.9F,  1.8F, 0.2F, true,  false},
}};

}  // namespace

std::uint8_t sample_genlayer_biome(std::int64_t seed,
                                   std::int32_t wx, std::int32_t wz) noexcept {
    const std::uint8_t c = sample_biome_id(seed, wx, wz);
    if (c == 7U || c == 11U) return c;
    const std::uint8_t n = sample_biome_id(seed, wx, wz - 8);
    const std::uint8_t s = sample_biome_id(seed, wx, wz + 8);
    const std::uint8_t w = sample_biome_id(seed, wx - 8, wz);
    const std::uint8_t e = sample_biome_id(seed, wx + 8, wz);
    const bool touches_ocean = (n == 0U || s == 0U || w == 0U || e == 0U ||
                                n == 10U || s == 10U || w == 10U || e == 10U);
    if (c != 0U && c != 10U && touches_ocean) {
        if (c == 14U) return 15U;  // mushroom island shore
        if (c != 6U && c != 3U) return 16U;  // beach
    }
    if (n == c && s == c && w == c && e == c) {
        const double h = smooth_value_noise(seed ^ 0x55AA1122LL,
                                            static_cast<double>(wx) * 0.015,
                                            static_cast<double>(wz) * 0.015);
        if (h > 0.72) {
            if (c == 2U) return 17U;   // desert hills
            if (c == 4U) return 18U;   // forest hills
            if (c == 5U) return 19U;   // taiga hills
            if (c == 12U) return 13U;  // ice mountains
            if (c == 21U) return 22U;  // jungle hills
        }
    }
    return c;
}

const biome_info& get_biome_info(std::uint8_t biome_id) noexcept {
    if (biome_id < k_vanilla_biomes.size()) {
        return k_vanilla_biomes[biome_id];
    }
    return k_vanilla_biomes[0];
}

bool is_valid_vanilla_biome_id(std::uint8_t biome_id) noexcept {
    return biome_id < k_vanilla_biomes.size();
}

std::size_t vanilla_biome_count() noexcept {
    return k_vanilla_biomes.size();
}

biome_surface_rule get_biome_surface_rule(std::uint8_t biome_id) noexcept {
    biome_surface_rule r;
    switch (biome_id) {
        case 0U:   // ocean
        case 7U:   // river
        case 16U:  // beach
            r.top_block = 12U;     // sand
            r.filler_block = 12U;
            break;
        case 10U:  // frozen_ocean
        case 11U:  // frozen_river
            r.top_block = 12U;
            r.filler_block = 12U;
            r.freeze_water = true;
            r.snow_cover = true;
            break;
        case 2U:   // desert
        case 17U:  // desert_hills
            r.top_block = 12U;
            r.filler_block = 24U;  // sandstone
            break;
        case 5U:   // taiga
        case 19U:  // taiga_hills
            r.top_block = 2U;
            r.filler_block = 3U;
            r.snow_cover = true;
            r.freeze_water = true;
            r.tree_meta = 1U;      // spruce
            break;
        case 12U:  // ice_plains
        case 13U:  // ice_mountains
            r.top_block = 2U;
            r.filler_block = 3U;
            r.snow_cover = true;
            r.freeze_water = true;
            break;
        case 14U:  // mushroom_island
        case 15U:  // mushroom_island_shore
            r.top_block = 110U;    // mycelium
            r.filler_block = 3U;
            break;
        case 8U:   // hell (nether)
            r.top_block = 87U;     // netherrack
            r.filler_block = 87U;
            break;
        case 9U:   // sky (end)
            r.top_block = 121U;    // end stone
            r.filler_block = 121U;
            break;
        case 20U:  // extreme_hills_edge
            r.top_block = 2U;
            r.filler_block = 3U;
            break;
        case 21U:  // jungle
        case 22U:  // jungle_hills
            r.top_block = 2U;
            r.filler_block = 3U;
            r.tree_meta = 3U;      // jungle
            break;
        default:
            r.top_block = 2U;
            r.filler_block = 3U;
            r.tree_meta = 0U;
            break;
    }
    return r;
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
    world.set_block(ox, oy + 1, oz, 52U, 0U);           // mob spawner
    world.set_block(ox + 2, oy + 1, oz + 2, 54U, 0U);   // treasure chest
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
    world.set_block(ox + 2, oy + 2, oz, 20U, 0U);
    world.set_block(ox + 2, oy + 1, oz + 4, 64U, 0U);
    world.set_block(ox + 2, oy + 2, oz + 4, 0U, 0U);
    world.set_block(ox + 2, oy + 2, oz + 2, 50U, 5U);
}

void generate_village(world_cache& world, std::int64_t seed,
                      std::int32_t ox, std::int32_t oy, std::int32_t oz) {
    (void)seed;
    // Gravel cross-roads
    for (std::int32_t i = -8; i <= 8; ++i) {
        for (std::int32_t w = -1; w <= 1; ++w) {
            world.set_block(ox + i, oy, oz + w, 13U, 0U);
            world.set_block(ox + w, oy, oz + i, 13U, 0U);
        }
    }
    // Central cobblestone well (3x3 outer, water inside)
    for (std::int32_t x = -1; x <= 1; ++x) {
        for (std::int32_t z = -1; z <= 1; ++z) {
            world.set_block(ox + x, oy, oz + z, (x == 0 && z == 0) ? 9U : 4U, 0U);
            if (x == 0 && z == 0) {
                world.set_block(ox + x, oy - 1, oz + z, 9U, 0U);
                world.set_block(ox + x, oy - 2, oz + z, 4U, 0U);
            }
        }
    }
    // Fence posts + well roof
    world.set_block(ox - 1, oy + 1, oz - 1, 85U, 0U);
    world.set_block(ox + 1, oy + 1, oz - 1, 85U, 0U);
    world.set_block(ox - 1, oy + 1, oz + 1, 85U, 0U);
    world.set_block(ox + 1, oy + 1, oz + 1, 85U, 0U);
    for (std::int32_t x = -1; x <= 1; ++x) {
        for (std::int32_t z = -1; z <= 1; ++z) {
            world.set_block(ox + x, oy + 2, oz + z, 4U, 0U);
        }
    }
    // Two houses along the road
    generate_village_house(world, ox - 7, oy, oz - 7);
    generate_village_house(world, ox + 3, oy, oz - 7);
    // Farm plot (log border, farmland 60, wheat 59, water channel 9)
    for (std::int32_t x = 0; x <= 4; ++x) {
        for (std::int32_t z = 0; z <= 4; ++z) {
            const std::int32_t wx = ox + 3 + x;
            const std::int32_t wz = oz + 3 + z;
            if (x == 0 || x == 4 || z == 0 || z == 4) {
                world.set_block(wx, oy, wz, 17U, 0U);
            } else if (x == 2) {
                world.set_block(wx, oy, wz, 9U, 0U);
            } else {
                world.set_block(wx, oy, wz, 60U, 7U);
                world.set_block(wx, oy + 1, wz, 59U, 7U);
            }
        }
    }
}

void generate_mineshaft(world_cache& world, std::int64_t seed,
                        std::int32_t ox, std::int32_t oy, std::int32_t oz,
                        int length) {
    if (length <= 0) return;
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(ox) * 3129871LL) ^
                         (static_cast<std::int64_t>(oz) * 116129781LL));
    for (int i = 0; i < length; ++i) {
        const std::int32_t x = ox + i;
        // 3x3 corridor
        for (std::int32_t dz = -1; dz <= 1; ++dz) {
            for (std::int32_t dy = 0; dy <= 2; ++dy) {
                world.set_block(x, oy + dy, oz + dz, 0U, 0U);
            }
            world.set_block(x, oy - 1, oz + dz, 5U, 0U);  // plank floor
        }
        // Track down the center
        if (rng.next_int(10) < 8) {
            world.set_block(x, oy, oz, 66U, 0U);  // rail
        }
        // Wooden support arches every 4 blocks
        if (i % 4 == 0) {
            world.set_block(x, oy, oz - 1, 85U, 0U);
            world.set_block(x, oy + 1, oz - 1, 85U, 0U);
            world.set_block(x, oy, oz + 1, 85U, 0U);
            world.set_block(x, oy + 1, oz + 1, 85U, 0U);
            world.set_block(x, oy + 2, oz - 1, 5U, 0U);
            world.set_block(x, oy + 2, oz, 5U, 0U);
            world.set_block(x, oy + 2, oz + 1, 5U, 0U);
            world.set_block(x, oy + 1, oz, 50U, 5U);  // torch
        }
    }
    // Loot chest at the end of the corridor
    world.set_block(ox + length - 1, oy, oz + 1, 54U, 0U);
}

void generate_stronghold(world_cache& world, std::int64_t seed,
                         std::int32_t ox, std::int32_t oy, std::int32_t oz) {
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(ox) * 987654321LL) ^
                         (static_cast<std::int64_t>(oz) * 123456789LL));
    // Stone brick (98) corridor leading into library and End portal room
    for (std::int32_t x = -6; x <= 6; ++x) {
        for (std::int32_t y = 0; y <= 4; ++y) {
            for (std::int32_t z = -2; z <= 2; ++z) {
                const bool shell = (y == 0 || y == 4 || z == -2 || z == 2);
                if (shell) {
                    const auto meta = static_cast<std::uint8_t>(rng.next_int(5) == 0 ? 1 : 0);
                    world.set_block(ox + x, oy + y, oz + z, 98U, meta);
                } else {
                    world.set_block(ox + x, oy + y, oz + z, 0U, 0U);
                }
            }
        }
    }
    // Library alcove with bookshelves (47) and chest (54)
    for (std::int32_t x = -5; x <= -3; ++x) {
        world.set_block(ox + x, oy + 1, oz - 1, 47U, 0U);
        world.set_block(ox + x, oy + 2, oz - 1, 47U, 0U);
    }
    world.set_block(ox - 4, oy + 1, oz + 1, 54U, 0U);
    // Iron bars (101) doorway frame toward portal room
    world.set_block(ox + 6, oy + 1, oz - 1, 101U, 0U);
    world.set_block(ox + 6, oy + 1, oz + 1, 101U, 0U);
    // End portal room shell + portal frame ring
    for (std::int32_t x = 7; x <= 15; ++x) {
        for (std::int32_t y = 0; y <= 5; ++y) {
            for (std::int32_t z = -4; z <= 4; ++z) {
                const bool shell = (x == 15 || y == 0 || y == 5 || z == -4 || z == 4);
                if (shell) {
                    world.set_block(ox + x, oy + y, oz + z, 98U, 0U);
                } else {
                    world.set_block(ox + x, oy + y, oz + z, 0U, 0U);
                }
            }
        }
    }
    generate_end_portal_room(world, ox + 11, oy + 1, oz);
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
    if (biome_id == 0U || biome_id == 2U || biome_id == 7U ||
        biome_id == 10U || biome_id == 11U || biome_id == 14U ||
        biome_id == 15U || biome_id == 16U || biome_id == 17U) {
        return false;
    }
    if (base_y < 1 || base_y > 230) {
        return false;
    }
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(wx) * 341873128712LL) ^
                         (static_cast<std::int64_t>(wz) * 132897987541LL));
    std::uint8_t meta = 0U;  // oak
    if (biome_id == 5U || biome_id == 19U) {
        meta = 1U;  // spruce
    } else if (biome_id == 21U || biome_id == 22U) {
        meta = 3U;  // jungle
    } else if ((biome_id == 4U || biome_id == 18U) && rng.next_int(3) == 0) {
        meta = 2U;  // birch
    }

    if (meta == 3U) {
        // Jungle tree: 2x2 mega-tree or 1x1 tall jungle tree
        const bool mega = (rng.next_int(3) == 0);
        const int trunk_h = mega ? (12 + rng.next_int(6)) : (7 + rng.next_int(4));
        const int span = mega ? 1 : 0;
        for (int y = 0; y < trunk_h; ++y) {
            for (int dx = 0; dx <= span; ++dx) {
                for (int dz = 0; dz <= span; ++dz) {
                    world.set_block(wx + dx, base_y + y, wz + dz, 17U, 3U);
                }
            }
        }
        const int canopy_r = mega ? 3 : 2;
        for (int dy = -2; dy <= 1; ++dy) {
            const int r = (dy == 1) ? (canopy_r - 1) : canopy_r;
            for (int dx = -r; dx <= r + span; ++dx) {
                for (int dz = -r; dz <= r + span; ++dz) {
                    if (dx >= 0 && dx <= span && dz >= 0 && dz <= span && dy < 0) continue;
                    world.set_block(wx + dx, base_y + trunk_h + dy, wz + dz, 18U, 3U);
                }
            }
        }
        return true;
    }

    const int trunk_h = (meta == 1U) ? (6 + rng.next_int(2)) : (4 + rng.next_int(2));
    for (int y = 0; y < trunk_h; ++y) {
        world.set_block(wx, base_y + y, wz, 17U, meta);
    }
    if (meta == 1U) {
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

std::size_t generate_chunk_ores(world_cache& world, std::int64_t seed,
                                std::int32_t chunk_x, std::int32_t chunk_z) {
    struct ore_band {
        std::uint16_t block_id;
        int veins;
        int vein_size;
        int max_y;
    };
    constexpr ore_band kBands[] = {
        {3U,  20, 32, 128},  // underground dirt pockets
        {13U, 10, 32, 128},  // underground gravel pockets
        {16U, 20, 16, 128},  // coal ore
        {15U, 20, 8,  64},   // iron ore
        {14U, 2,  8,  32},   // gold ore
        {73U, 8,  7,  16},   // redstone ore
        {21U, 1,  6,  32},   // lapis ore
        {56U, 1,  7,  16},   // diamond ore
    };
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(chunk_x) * 341873128712LL) ^
                         (static_cast<std::int64_t>(chunk_z) * 132897987541LL));
    const std::int32_t base_x = chunk_x * 16;
    const std::int32_t base_z = chunk_z * 16;
    std::size_t total = 0U;
    for (const auto& b : kBands) {
        for (int v = 0; v < b.veins; ++v) {
            const std::int32_t ox = base_x + rng.next_int(16);
            const std::int32_t oy = 1 + rng.next_int(std::max(1, b.max_y - 1));
            const std::int32_t oz = base_z + rng.next_int(16);
            total += generate_ore_vein(world, seed + static_cast<std::int64_t>(v), ox, oy, oz,
                                       b.block_id, b.vein_size);
        }
    }
    return total;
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

std::size_t carve_cave_worm(world_cache& world, std::int64_t seed,
                            std::int32_t sx, std::int32_t sy, std::int32_t sz,
                            int steps, int base_radius) {
    if (steps <= 0 || base_radius <= 0) return 0U;
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(sx) * 73856093LL) ^
                         (static_cast<std::int64_t>(sy) * 19349663LL) ^
                         (static_cast<std::int64_t>(sz) * 83492791LL));
    double x = static_cast<double>(sx);
    double y = static_cast<double>(sy);
    double z = static_cast<double>(sz);
    double yaw = rng.next_double() * 6.283185307179586;
    double pitch = (rng.next_double() - 0.5) * 0.5;
    std::size_t carved = 0U;
    for (int i = 0; i < steps; ++i) {
        const double n = sample_noise_3d(seed ^ 0xCAFEBABELL, x / 16.0, y / 16.0, z / 16.0);
        const int r = std::max(1, base_radius + ((n > 0.65) ? 1 : 0));
        carved += carve_cave_sphere(world,
                                    static_cast<std::int32_t>(std::llround(x)),
                                    static_cast<std::int32_t>(std::llround(y)),
                                    static_cast<std::int32_t>(std::llround(z)), r);
        yaw += (n - 0.5) * 0.9;
        pitch = std::clamp(pitch + (rng.next_double() - 0.5) * 0.3, -0.6, 0.6);
        x += std::cos(yaw) * std::cos(pitch);
        y += std::sin(pitch);
        z += std::sin(yaw) * std::cos(pitch);
    }
    return carved;
}

std::size_t carve_ravine(world_cache& world, std::int64_t seed,
                         std::int32_t sx, std::int32_t sy, std::int32_t sz,
                         int length, int depth, int half_width) {
    if (length <= 0 || depth <= 0 || half_width <= 0) return 0U;
    rng::java_random rng(seed ^ (static_cast<std::int64_t>(sx) * 19349663LL) ^
                         (static_cast<std::int64_t>(sz) * 83492791LL));
    double x = static_cast<double>(sx);
    double z = static_cast<double>(sz);
    double yaw = rng.next_double() * 6.283185307179586;
    std::size_t carved = 0U;
    for (int i = 0; i < length; ++i) {
        const auto cx = static_cast<std::int32_t>(std::llround(x));
        const auto cz = static_cast<std::int32_t>(std::llround(z));
        for (int dy = 0; dy < depth; ++dy) {
            const std::int32_t by = sy - dy;
            if (by < 1 || by >= 255) continue;
            for (int dx = -half_width; dx <= half_width; ++dx) {
                for (int dz = -half_width; dz <= half_width; ++dz) {
                    if (dx * dx + dz * dz > half_width * half_width) continue;
                    const std::uint16_t bid = world.get_block_id(cx + dx, by, cz + dz);
                    if (bid != 0U && bid != 7U) {
                        world.set_block(cx + dx, by, cz + dz, 0U, 0U);
                        ++carved;
                    }
                }
            }
        }
        yaw += (sample_noise_3d(seed ^ 0x517CC1B7LL, x / 12.0, 0.0, z / 12.0) - 0.5) * 0.4;
        x += std::cos(yaw);
        z += std::sin(yaw);
    }
    return carved;
}

}  // namespace mc125::world
