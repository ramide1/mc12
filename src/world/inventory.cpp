#include "mc125/world/inventory.h"
#include "mc125/registries/items.h"

#include <algorithm>

namespace mc125::world {

namespace {

[[nodiscard]] std::uint8_t max_stack_for_item(std::int16_t item_id) noexcept {
    if (registries::is_valid_vanilla_item_id(item_id)) {
        return registries::get_item_info(item_id).max_stack_size;
    }
    return 64U;
}

}  // namespace

bool hotbar::add_item(std::int16_t item_id, std::uint8_t count, std::int16_t damage) noexcept {
    if (item_id < 0 || count == 0U) {
        return false;
    }
    std::uint8_t remaining = count;
    bool added_any = false;
    const std::uint8_t max_stack = max_stack_for_item(item_id);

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


void player_inventory::click_slot(std::size_t slot, bool right_click) noexcept {
    if (slot >= total_slot_count) return;
    auto& target = slots_[slot];

    if (!right_click) {
        if (!cursor_.empty() && !target.empty() &&
            cursor_.item_id == target.item_id && cursor_.damage == target.damage) {
            const std::uint8_t max_stack = max_stack_for_item(target.item_id);
            const std::uint8_t space = static_cast<std::uint8_t>(target.count >= max_stack ? 0U : max_stack - target.count);
            const std::uint8_t move = std::min(space, cursor_.count);
            target.count = static_cast<std::uint8_t>(target.count + move);
            cursor_.count = static_cast<std::uint8_t>(cursor_.count - move);
            if (cursor_.count == 0U) cursor_.clear();
        } else {
            std::swap(target, cursor_);
        }
        return;
    }

    // Right-click: pick up half if cursor empty, or place 1 item into empty/matching slot.
    if (cursor_.empty()) {
        if (!target.empty()) {
            const std::uint8_t take = static_cast<std::uint8_t>((target.count + 1U) / 2U);
            cursor_ = item_stack{target.item_id, take, target.damage};
            target.count = static_cast<std::uint8_t>(target.count - take);
            if (target.count == 0U) target.clear();
        }
    } else if (target.empty()) {
        target = item_stack{cursor_.item_id, 1U, cursor_.damage};
        cursor_.count = static_cast<std::uint8_t>(cursor_.count - 1U);
        if (cursor_.count == 0U) cursor_.clear();
    } else if (target.item_id == cursor_.item_id && target.damage == cursor_.damage && target.count < max_stack_for_item(target.item_id)) {
        target.count = static_cast<std::uint8_t>(target.count + 1U);
        cursor_.count = static_cast<std::uint8_t>(cursor_.count - 1U);
        if (cursor_.count == 0U) cursor_.clear();
    }
}

}  // namespace mc125::world
