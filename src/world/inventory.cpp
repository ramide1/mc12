#include "mc125/world/inventory.h"

#include <algorithm>

namespace mc125::world {

bool hotbar::add_item(std::int16_t item_id, std::uint8_t count, std::int16_t damage) noexcept {
    if (item_id < 0 || count == 0U) {
        return false;
    }
    std::uint8_t remaining = count;
    bool added_any = false;
    constexpr std::uint8_t max_stack = 64U;

    // First pass: merge with existing stacks of the same item/damage
    for (auto& s : slots_) {
        if (remaining == 0U) break;
        if (!s.empty() && s.item_id == item_id && s.damage == damage && s.count < max_stack) {
            const auto space = static_cast<std::uint8_t>(max_stack - s.count);
            const auto move = std::min(remaining, space);
            s.count = static_cast<std::uint8_t>(s.count + move);
            remaining = static_cast<std::uint8_t>(remaining - move);
            added_any = true;
        }
    }

    // Second pass: fill empty slots
    for (auto& s : slots_) {
        if (remaining == 0U) break;
        if (s.empty()) {
            const auto move = std::min(remaining, max_stack);
            s.item_id = item_id;
            s.count = move;
            s.damage = damage;
            remaining = static_cast<std::uint8_t>(remaining - move);
            added_any = true;
        }
    }

    return added_any;
}

bool hotbar::consume_selected() noexcept {
    auto& s = slots_[selected_];
    if (s.empty()) {
        return false;
    }
    --s.count;
    if (s.count == 0U) {
        s.clear();
    }
    return true;
}

}  // namespace mc125::world
