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

bool is_armor_item_for_slot(std::int16_t item_id, std::size_t armor_slot) noexcept {
    switch (armor_slot) {
        case 0U:  // helmet
            return item_id == 298 || item_id == 302 || item_id == 306 ||
                   item_id == 310 || item_id == 314;
        case 1U:  // chestplate
            return item_id == 299 || item_id == 303 || item_id == 307 ||
                   item_id == 311 || item_id == 315;
        case 2U:  // leggings
            return item_id == 300 || item_id == 304 || item_id == 308 ||
                   item_id == 312 || item_id == 316;
        case 3U:  // boots
            return item_id == 301 || item_id == 305 || item_id == 309 ||
                   item_id == 313 || item_id == 317;
        default:
            return false;
    }
}

int armor_defense_points(std::int16_t item_id) noexcept {
    switch (item_id) {
        case 298: case 301: case 317: return 1;  // leather helm/boots, gold boots
        case 299: case 300: case 302: case 305: case 306: case 309: case 314: return 2;
        case 304: case 310: case 313: case 316: return 3;
        case 303: case 308: case 315: return 5;
        case 307: case 312: return 6;
        case 311: return 8;  // diamond chestplate
        default: return 0;
    }
}

void player_inventory::transfer_range(std::size_t src_slot,
                                      std::size_t dst_begin,
                                      std::size_t dst_end) noexcept {
    auto& src = slots_[src_slot];
    if (src.empty()) return;
    const std::uint8_t max_stack = max_stack_for_item(src.item_id);
    for (std::size_t i = dst_begin; i < dst_end && !src.empty(); ++i) {
        auto& dst = slots_[i];
        if (!dst.empty() && dst.item_id == src.item_id && dst.damage == src.damage &&
            dst.count < max_stack) {
            const auto space = static_cast<std::uint8_t>(max_stack - dst.count);
            const auto move = std::min(space, src.count);
            dst.count = static_cast<std::uint8_t>(dst.count + move);
            src.count = static_cast<std::uint8_t>(src.count - move);
            if (src.count == 0U) src.clear();
        }
    }
    for (std::size_t i = dst_begin; i < dst_end && !src.empty(); ++i) {
        auto& dst = slots_[i];
        if (dst.empty()) {
            const auto move = std::min(max_stack, src.count);
            dst = item_stack{src.item_id, move, src.damage};
            src.count = static_cast<std::uint8_t>(src.count - move);
            if (src.count == 0U) src.clear();
        }
    }
}

void player_inventory::shift_click_slot(std::size_t slot) noexcept {
    if (slot >= total_slot_count) return;
    if (slot < main_slot_count) {
        transfer_range(slot, main_slot_count, total_slot_count);
    } else {
        transfer_range(slot, 0U, main_slot_count);
    }
}

void player_inventory::click_armor_slot(std::size_t armor_slot) noexcept {
    if (armor_slot >= armor_slot_count) return;
    if (cursor_.empty() || is_armor_item_for_slot(cursor_.item_id, armor_slot)) {
        std::swap(armor_[armor_slot], cursor_);
    }
}

int player_inventory::total_armor_points() const noexcept {
    int total = 0;
    for (const auto& s : armor_) {
        if (!s.empty()) total += armor_defense_points(s.item_id);
    }
    return std::min(total, 20);
}

}  // namespace mc125::world
