#include "mc125/world/furnace.h"

#include "mc125/world/crafting.h"

namespace mc125::world {

int furnace_fuel_burn_ticks(std::int16_t item_id) noexcept {
    switch (item_id) {
        case 263: return 1600;   // coal / charcoal
        case 5:   return 300;    // planks
        case 17:  return 300;    // log
        case 280: return 100;    // stick
        case 58:  return 300;    // workbench
        case 54:  return 300;    // chest
        case 85:  return 300;    // fence
        case 327: return 20000;  // lava bucket
        default:  return 0;
    }
}

void furnace_state::tick() noexcept {
    const auto result = input.empty() ? std::nullopt : match_smelting_recipe(input.item_id);
    const bool can_smelt = result.has_value() &&
                           (output.empty() ||
                            (output.item_id == result->item_id &&
                             output.damage == result->damage &&
                             output.count < 64U));

    if (burn_time_remaining == 0 && can_smelt && !fuel.empty()) {
        const int duration = furnace_fuel_burn_ticks(fuel.item_id);
        if (duration > 0) {
            burn_time_remaining = duration;
            current_fuel_duration = duration;
            if (fuel.count > 1U) {
                --fuel.count;
            } else {
                fuel.clear();
            }
        }
    }

    if (burn_time_remaining > 0) {
        --burn_time_remaining;
        if (can_smelt) {
            ++cook_time;
            if (cook_time >= cook_duration_ticks) {
                cook_time = 0;
                if (output.empty()) {
                    output = *result;
                } else {
                    ++output.count;
                }
                if (input.count > 1U) {
                    --input.count;
                } else {
                    input.clear();
                }
            }
        } else {
            cook_time = 0;
        }
    } else {
        cook_time = 0;
    }
}

}  // namespace mc125::world
