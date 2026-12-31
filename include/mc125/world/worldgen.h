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

}  // namespace mc125::world
