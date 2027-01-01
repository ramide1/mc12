#pragma once

#include "mc125/world/chunk.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace mc125::world {

struct biome_surface_rule {
    std::uint16_t top_block = 2U;      // grass
    std::uint16_t filler_block = 3U;   // dirt
    bool snow_cover = false;           // snow layer (78) on top
    bool freeze_water = false;         // ice (79) surface
    std::uint8_t tree_meta = 0U;       // 0=oak, 1=spruce, 2=birch, 3=jungle
};

// Deterministic clean-room biome sampling returning vanilla MC 1.2.5 biome IDs:
// 0=ocean, 1=plains, 2=desert, 3=extreme_hills, 4=forest, 5=taiga, 6=swamp, 7=river,
// 10=frozen_ocean, 11=frozen_river, 12=ice_plains, 13=ice_mountains, 14=mushroom_island,
// 15=mushroom_island_shore, 16=beach, 17=desert_hills, 18=forest_hills, 19=taiga_hills,
// 21=jungle, 22=jungle_hills.
[[nodiscard]] std::uint8_t sample_biome_id(std::int64_t seed,
                                           std::int32_t wx, std::int32_t wz) noexcept;
// Applies MC 1.2.5-style GenLayer edge transitions (beaches, frozen rivers, biome hills).
[[nodiscard]] std::uint8_t sample_genlayer_biome(std::int64_t seed,
                                                 std::int32_t wx, std::int32_t wz) noexcept;

// Returns surface block / cover / tree metadata rules for a vanilla biome ID.
struct biome_info {
    std::uint8_t id{0};
    std::string_view name;
    float temperature{0.5F};
    float rainfall{0.5F};
    float min_height{0.1F};
    float max_height{0.3F};
    bool has_rain{true};
    bool has_snow{false};
};

[[nodiscard]] const biome_info& get_biome_info(std::uint8_t biome_id) noexcept;
[[nodiscard]] bool is_valid_vanilla_biome_id(std::uint8_t biome_id) noexcept;
[[nodiscard]] std::size_t vanilla_biome_count() noexcept;

[[nodiscard]] biome_surface_rule get_biome_surface_rule(std::uint8_t biome_id) noexcept;

// Smooth 3D value noise in [0, 1] for cave/terrain carving.
[[nodiscard]] double sample_noise_3d(std::int64_t seed, double x, double y, double z) noexcept;

// Generates a cobblestone/mossy monster dungeon room with spawner (52) and chest (54).
void generate_dungeon(world_cache& world, std::int64_t seed,
                      std::int32_t ox, std::int32_t oy, std::int32_t oz);

// Generates a simple village house (cobblestone floor, plank walls, log corners, glass, door, torch).
void generate_village_house(world_cache& world,
                            std::int32_t ox, std::int32_t oy, std::int32_t oz);

// Generates a multi-building village with gravel roads, central well, houses, and farm plots.
void generate_village(world_cache& world, std::int64_t seed,
                      std::int32_t ox, std::int32_t oy, std::int32_t oz);

// Generates an abandoned mineshaft segment with plank floors/supports, fences, rails, torches, and chest.
void generate_mineshaft(world_cache& world, std::int64_t seed,
                        std::int32_t ox, std::int32_t oy, std::int32_t oz,
                        int length = 18);

// Generates a stronghold complex with stone brick corridors, library (bookshelves), and End portal room.
void generate_stronghold(world_cache& world, std::int64_t seed,
                         std::int32_t ox, std::int32_t oy, std::int32_t oz);

// Builds a 4x5 obsidian Nether portal frame with portal (90) interior blocks.
void build_nether_portal_frame(world_cache& world,
                               std::int32_t ox, std::int32_t oy, std::int32_t oz,
                               bool align_x = true);

// Checks for a valid 4x5 obsidian frame around (x, y, z) and fills the interior with portal (90).
// Returns true if a portal was activated.
bool detect_and_activate_nether_portal(world_cache& world,
                                       std::int32_t x, std::int32_t y, std::int32_t z);

// Generates an End portal ring (12 end portal frame 120 blocks) around (ox, oy, oz).
void generate_end_portal_room(world_cache& world,
                              std::int32_t ox, std::int32_t oy, std::int32_t oz);

// Generates a biome-appropriate tree (oak, spruce for taiga=5/19, birch in forest=4/18,
// jungle 1x1 or 2x2 for jungle=21/22).
// Returns false for treeless biomes (e.g. desert=2/17, ocean=0/10, river=7/11, beach=16, mushroom=14/15).
bool generate_biome_tree(world_cache& world, std::int64_t seed,
                         std::int32_t wx, std::int32_t base_y, std::int32_t wz,
                         std::uint8_t biome_id);

// Generates a deterministic ore vein replacing stone (1) blocks around (ox, oy, oz).
// Returns number of ore blocks placed.
std::size_t generate_ore_vein(world_cache& world, std::int64_t seed,
                              std::int32_t ox, std::int32_t oy, std::int32_t oz,
                              std::uint16_t ore_block_id, int vein_size);

// Populates vanilla MC 1.2.5 Y-level ore bands in a 16x16 chunk (coal, iron, gold, redstone, lapis, diamond).
// Returns total ore blocks placed.
std::size_t generate_chunk_ores(world_cache& world, std::int64_t seed,
                                std::int32_t chunk_x, std::int32_t chunk_z);

// Carves a spherical cave pocket replacing non-bedrock solid blocks with air (0).
std::size_t carve_cave_sphere(world_cache& world,
                              std::int32_t cx, std::int32_t cy, std::int32_t cz,
                              int radius);

// Carves a winding 3D cave worm guided by deterministic RNG and 3D noise.
std::size_t carve_cave_worm(world_cache& world, std::int64_t seed,
                            std::int32_t sx, std::int32_t sy, std::int32_t sz,
                            int steps = 24, int base_radius = 2);

// Carves a deep narrow ravine replacing non-bedrock solid blocks with air (0).
std::size_t carve_ravine(world_cache& world, std::int64_t seed,
                         std::int32_t sx, std::int32_t sy, std::int32_t sz,
                         int length = 24, int depth = 12, int half_width = 2);

}  // namespace mc125::world
