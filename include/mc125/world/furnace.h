#pragma once

#include "mc125/world/inventory.h"

#include <cstdint>

namespace mc125::world {

// Vanilla MC 1.2.5 furnace fuel burn duration in game ticks (20 TPS).
[[nodiscard]] int furnace_fuel_burn_ticks(std::int16_t item_id) noexcept;

// Vanilla MC 1.2.5 furnace state machine (200 ticks per smelted item).
struct furnace_state {
    static constexpr int cook_duration_ticks = 200;

    item_stack input{};
    item_stack fuel{};
    item_stack output{};
    int burn_time_remaining{0};
    int current_fuel_duration{0};
    int cook_time{0};

    void tick() noexcept;
    [[nodiscard]] bool is_burning() const noexcept { return burn_time_remaining > 0; }
};

}  // namespace mc125::world
