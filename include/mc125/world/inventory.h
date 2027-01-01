#pragma once

#include <array>
#include <cstdint>

namespace mc125::world {

struct item_stack {
    std::int16_t item_id{-1};  // -1 = empty slot (MC 1.2.5 wire convention)
    std::uint8_t count{0};
    std::int16_t damage{0};

    [[nodiscard]] bool empty() const noexcept { return item_id < 0 || count == 0U; }
    void clear() noexcept {
        item_id = -1;
        count = 0U;
        damage = 0;
    }
};

class hotbar {
public:
    static constexpr std::size_t slot_count = 9U;

    hotbar() noexcept = default;

    void select(std::size_t slot) noexcept {
        selected_ = slot % slot_count;
    }
    void scroll(int delta) noexcept {
        const int n = static_cast<int>(slot_count);
        const int next = (static_cast<int>(selected_) + delta) % n;
        selected_ = static_cast<std::size_t>((next < 0) ? (next + n) : next);
    }

    void set_slot(std::size_t slot, item_stack stack) noexcept {
        if (slot < slot_count) {
            slots_[slot] = stack;
        }
    }

    [[nodiscard]] std::size_t selected_index() const noexcept { return selected_; }
    [[nodiscard]] const item_stack& selected() const noexcept { return slots_[selected_]; }
    [[nodiscard]] const item_stack& at(std::size_t slot) const noexcept {
        return slots_[slot % slot_count];
    }

    // Adds up to stack.count into matching/empty hotbar slots (max 64 per stack).
    // Returns true if at least one item was placed.
    [[nodiscard]] bool add_item(std::int16_t item_id, std::uint8_t count = 1,
                                std::int16_t damage = 0) noexcept;

    // Decrements the selected slot by 1 if non-empty.
    [[nodiscard]] bool consume_selected() noexcept;

private:
    std::array<item_stack, slot_count> slots_{};
    std::size_t selected_{0};
};


// Full vanilla MC 1.2.5 player inventory: 27 main + 9 hotbar + 4 armor + cursor stack.
class player_inventory {
public:
    static constexpr std::size_t main_slot_count = 27U;
    static constexpr std::size_t hotbar_slot_count = 9U;
    static constexpr std::size_t total_slot_count = 36U;
    static constexpr std::size_t armor_slot_count = 4U;

    [[nodiscard]] const item_stack& at(std::size_t slot) const noexcept {
        return slots_[slot % total_slot_count];
    }
    void set_slot(std::size_t slot, item_stack stack) noexcept {
        if (slot < total_slot_count) slots_[slot] = stack;
    }
    [[nodiscard]] const item_stack& armor_at(std::size_t slot) const noexcept {
        return armor_[slot % armor_slot_count];
    }
    void set_armor(std::size_t slot, item_stack stack) noexcept {
        if (slot < armor_slot_count) armor_[slot] = stack;
    }
    [[nodiscard]] const item_stack& cursor() const noexcept { return cursor_; }

    // Left-click (right_click=false) or right-click (right_click=true) slot interaction.
    void click_slot(std::size_t slot, bool right_click = false) noexcept;

    // Shift-click quick move between main inventory (0..26) and hotbar (27..35).
    void shift_click_slot(std::size_t slot) noexcept;

    // Equips or swaps cursor stack into armor slot (0=helmet, 1=chest, 2=legs, 3=boots).
    void click_armor_slot(std::size_t armor_slot) noexcept;

    // Total MC 1.2.5 armor defense points (0..20).
    [[nodiscard]] int total_armor_points() const noexcept;

private:
    void transfer_range(std::size_t src_slot, std::size_t dst_begin, std::size_t dst_end) noexcept;

    std::array<item_stack, total_slot_count> slots_{};
    std::array<item_stack, armor_slot_count> armor_{};
    item_stack cursor_{};
};

[[nodiscard]] bool is_armor_item_for_slot(std::int16_t item_id, std::size_t armor_slot) noexcept;
[[nodiscard]] int armor_defense_points(std::int16_t item_id) noexcept;

}  // namespace mc125::world
