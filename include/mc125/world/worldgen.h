#pragma once

#include "mc125/world/chunk.h"

#include <cstdint>

namespace mc125::world {

// Deterministic clean-room biome sampling returning vanilla MC 1.2.5 biome IDs:
// 0=ocean, 1=plains, 2=desert, 4=forest, 5=taiga, 6=swamp, 7=river.
[[nodiscard]] std::uint8_t sample_biome_id(std::int64_t seed,
                                           std::int32_t wx, std::int32_t wz) noexcept;

// Generates a cobblestone/mossy monster dungeon room with spawner (52) and chest (54).
void generate_dungeon(world_cache& world, std::int64_t seed,
                      std::int32_t ox, std::int32_t oy, std::int32_t oz);

// Generates a simple village house (cobblestone floor, plank walls, log corners, glass, door, torch).
void generate_village_house(world_cache& world,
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

// Generates a biome-appropriate tree (oak, spruce for taiga=5, birch in forest=4).
// Returns false for treeless biomes (e.g. desert=2, ocean=0, river=7).
bool generate_biome_tree(world_cache& world, std::int64_t seed,
                         std::int32_t wx, std::int32_t base_y, std::int32_t wz,
                         std::uint8_t biome_id);

// Generates a deterministic ore vein replacing stone (1) blocks around (ox, oy, oz).
// Returns number of ore blocks placed.
std::size_t generate_ore_vein(world_cache& world, std::int64_t seed,
                              std::int32_t ox, std::int32_t oy, std::int32_t oz,
                              std::uint16_t ore_block_id, int vein_size);

// Carves a spherical cave pocket replacing non-bedrock solid blocks with air (0).
std::size_t carve_cave_sphere(world_cache& world,
                              std::int32_t cx, std::int32_t cy, std::int32_t cz,
                              int radius);

}  // namespace mc125::world
