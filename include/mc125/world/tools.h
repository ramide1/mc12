#pragma once

#include "mc125/world/inventory.h"

#include <cstdint>

namespace mc125::world {

// Returns vanilla MC 1.2.5 max durability for tools/weapons (0 if not durable).
[[nodiscard]] std::int16_t tool_max_durability(std::int16_t item_id) noexcept;

// Returns vanilla MC 1.2.5 mining speed multiplier for a held item against a block.
[[nodiscard]] float tool_mining_speed(std::int16_t held_item_id, std::uint16_t block_id) noexcept;

// Returns vanilla MC 1.2.5 block hardness in seconds base unit (<0 unbreakable, 0 instant).
[[nodiscard]] float block_hardness(std::uint16_t block_id) noexcept;

// Returns true if the held item can harvest drops from the given block ID.
[[nodiscard]] bool can_tool_harvest_block(std::int16_t held_item_id, std::uint16_t block_id) noexcept;

// Returns break duration in seconds (negative value for unbreakable blocks).
[[nodiscard]] float mining_break_seconds(std::uint16_t block_id, std::int16_t held_item_id,
                                         int efficiency_level = 0) noexcept;

// Maps normalized break progress [0,1] to vanilla crack stage 0..9 (-1 if inactive).
[[nodiscard]] int mining_crack_stage(float progress) noexcept;

// Applies durability damage to a tool stack; clears stack and returns true if broken.
bool apply_tool_damage(item_stack& stack, std::int16_t amount = 1) noexcept;

}  // namespace mc125::world
